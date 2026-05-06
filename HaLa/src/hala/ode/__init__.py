"""Compatibility ODE, BVP, DAE and PDE facade.

The canonical implementations now live under ``hala.numeric``.
This package keeps the historical ``hala.ode`` import path stable while
preferring the shared numeric backends.
"""

from __future__ import annotations

from dataclasses import dataclass
import inspect
import math
import time
from typing import Any, Callable, Mapping, Sequence

try:
    import numpy as np
except ModuleNotFoundError as exc:
    _NUMPY_IMPORT_ERROR: ModuleNotFoundError | None = exc

    class _MissingNumpyProxy:
        inf = math.inf

        def __getattr__(self, _name: str) -> Any:
            raise ModuleNotFoundError(
                "numpy is required for hala.ode runtime solvers; "
                "foundation assets and frozen object contracts remain available."
            ) from _NUMPY_IMPORT_ERROR

    np = _MissingNumpyProxy()
else:
    _NUMPY_IMPORT_ERROR = None

from hala.ode.assets import (
    OdeArchivedFormalResult,
    OdeArchiveValidationReport,
    ODE_ACCEPTANCE_REPORT,
    ODE_WORKSPACE_BUNDLE,
    ODE_BVP_SHOOTING_METHOD_REPRODUCTION,
    ODE_FOUNDATION_BACKFLOW_CONTRACT,
    ODE_FOUNDATION_FROZEN_CPU_BASELINE,
    ODE_FOUNDATION_PACKET,
    ODE_HARDWARE_PROMOTION_EVALUATION,
    ODE_INDUSTRIAL_OPERATING_CONDITION_REGRESSION_PACK,
    ODE_IVP_TEACHING_SAMPLE,
    ODE_WORKSPACE_ENTRY,
    hala_ode_archive_assets,
    hala_ode_archive_formal_result,
    hala_ode_archive_runtime_workspace_bundle,
    hala_ode_archive_workspace_package,
    hala_ode_archive_workspace_records,
    hala_ode_load_archived_formal_result,
    hala_ode_load_archived_runtime_workspace_bundle,
    hala_ode_asset,
    hala_ode_asset_digest,
    hala_ode_asset_names,
    hala_ode_asset_path,
    hala_ode_asset_text,
    hala_ode_assets,
    hala_ode_compare_assets,
    hala_ode_validate_archived_workspace_package,
)
from hala.ode._foundation import (
    HALA_ODE_BACKFLOW_CONTRACT_PACKET,
    HALA_ODE_CPU_BASELINE_PACKET,
    HALA_ODE_FOUNDATION_PACKET,
    HALA_ODE_HARDWARE_EVALUATION_PACKET,
    HALA_ODE_OBJECT_SCHEMA_VERSION,
    HALA_ODE_OBJECT_VERSION_TAG,
    HALA_ODE_PROJECT_ENTRY,
    HALA_ODE_SCHEDULER_ENTRY,
    HALA_ODE_WORKSPACE_ENTRY,
    HALA_ODE_WORKSPACE_PACKET,
    DiagnosticRecord,
    DiagnosticSeverity,
    OdeAcceptanceEvaluationResult,
    OdeAcceptanceGate,
    OdeAcceptanceSamplePack,
    OdeBuiltinAcceptanceReport,
    OdeBuiltinWorkspaceBundle,
    OdeCapabilityContract,
    OdeCommitmentLevel,
    OdeDynamicsResultObjectPack,
    OdeErrorControlProfile,
    OdeEventAuditReport,
    OdeEventObject,
    OdeEventRuleContract,
    OdeExternalBridge,
    OdeFoundationBackflowContract,
    OdeFoundationFrozenCpuBaseline,
    OdeFormalAssetPack,
    OdeFoundationPacket,
    OdeFormalObject,
    OdeGateDimension,
    OdeHardwarePromotionEvaluation,
    OdeInitialValueSpecification,
    OdeJumpStatePack,
    OdePerformanceMetric,
    OdeParameterBinding,
    OdePromotionCandidate,
    OdeResultArchive,
    OdeRootLocationRecord,
    OdeRuntimeWorkspaceBundle,
    OdeSharedFoundationAlignment,
    OdeSharedFoundationReusePoint,
    OdeStage,
    OdeStageDeliverable,
    OdeStepTraceRecord,
    OdeSystemDefinition,
    OdeTemplateAsset,
    OdeTimeAdvanceEventCachePack,
    OdeWorkflowContract,
    OdeWorkflowServiceBinding,
    OdeWorkspaceEntry,
    hala_ode_acceptance_gate_find,
    hala_ode_acceptance_gates,
    hala_ode_acceptance_sample_pack_find,
    hala_ode_acceptance_sample_packs,
    hala_ode_builtin_acceptance_report,
    hala_ode_builtin_workspace_bundle,
    hala_ode_builtin_workspace_records,
    hala_ode_build_event_audit_report,
    hala_ode_build_result_archive,
    hala_ode_capability_contract_find,
    hala_ode_capability_contracts,
    hala_ode_compare_generated_to_shipped_assets,
    hala_ode_dynamics_result_object_pack,
    hala_ode_dynamics_result_object_pack_from_formal_result,
    hala_ode_dynamics_result_object_pack_from_solution,
    hala_ode_error_control_profile,
    hala_ode_generated_assets,
    hala_ode_event_object,
    hala_ode_event_rule_contract,
    hala_ode_external_bridge_find,
    hala_ode_foundation_backflow_contract,
    hala_ode_foundation_backflow_targets,
    hala_ode_foundation_frozen_cpu_baseline,
    hala_ode_formal_asset_pack_find,
    hala_ode_initial_value_specification,
    hala_ode_jump_state_pack,
    hala_ode_parameter_binding,
    hala_ode_external_bridges,
    hala_ode_formal_asset_packs,
    hala_ode_formal_object_find,
    hala_ode_formal_objects,
    hala_ode_foundation_packet,
    hala_ode_hardware_promotion_evaluation,
    hala_ode_internal_validation_capability_contracts,
    hala_ode_internal_validation_capabilities,
    hala_ode_public_capabilities,
    hala_ode_public_capability_contracts,
    hala_ode_result_archive_from_solution,
    hala_ode_root_location_record,
    hala_ode_shared_foundation_alignment,
    hala_ode_shared_foundation_reuse_points,
    hala_ode_stage_deliverable_find,
    hala_ode_stage_deliverables,
    hala_ode_step_trace_record,
    hala_ode_system_definition,
    hala_ode_template_asset_find,
    hala_ode_template_assets,
    hala_ode_time_advance_event_cache_pack,
    hala_ode_time_advance_event_cache_pack_from_formal_result,
    hala_ode_time_advance_event_cache_pack_from_solution,
    hala_ode_validate_acceptance_sample_pack,
    hala_ode_validate_builtin_acceptance,
    hala_ode_validate_builtin_acceptance_report,
    hala_ode_validate_builtin_workspace_bundle,
    hala_ode_validate_dynamics_result_object_pack,
    hala_ode_validate_error_control_profile,
    hala_ode_validate_event_audit_report,
    hala_ode_validate_event_object,
    hala_ode_validate_event_rule_contract,
    hala_ode_validate_foundation_backflow_contract,
    hala_ode_validate_foundation_frozen_cpu_baseline,
    hala_ode_validate_foundation_packet,
    hala_ode_validate_hardware_promotion_evaluation,
    hala_ode_validate_initial_value_specification,
    hala_ode_validate_jump_state_pack,
    hala_ode_validate_parameter_binding,
    hala_ode_validate_performance_metric,
    hala_ode_validate_promotion_candidate,
    hala_ode_validate_result_archive,
    hala_ode_validate_root_location_record,
    hala_ode_validate_runtime_workspace_bundle,
    hala_ode_validate_step_trace_record,
    hala_ode_validate_system_definition,
    hala_ode_validate_time_advance_event_cache_pack,
    hala_ode_validate_workspace_entry,
    hala_ode_workflow_contract_find,
    hala_ode_workflow_contracts,
    hala_ode_workflow_service_binding_find,
    hala_ode_workflow_service_bindings,
    hala_ode_workspace_bundle_from_formal_result,
    hala_ode_workspace_bundle_from_solution,
    hala_ode_workspace_records_from_formal_result,
    hala_ode_workspace_records_from_solution,
    hala_ode_workspace_entry,
)


def _raise_numeric_runtime_unavailable() -> None:
    message = (
        "hala.ode runtime solvers require optional numeric dependencies; "
        "foundation assets and frozen object contracts remain available."
    )
    if _NUMERIC_RUNTIME_IMPORT_ERROR is not None:
        raise ModuleNotFoundError(message) from _NUMERIC_RUNTIME_IMPORT_ERROR
    if _NUMPY_IMPORT_ERROR is not None:
        raise ModuleNotFoundError(message) from _NUMPY_IMPORT_ERROR
    raise ModuleNotFoundError(message)


def _missing_numeric_runtime(*_args: Any, **_kwargs: Any) -> Any:
    _raise_numeric_runtime_unavailable()


def _missing_numeric_type(name: str) -> type:
    def __init__(self, *_args: Any, **_kwargs: Any) -> None:
        _raise_numeric_runtime_unavailable()

    placeholder = type(name, (), {"__init__": __init__})
    placeholder.__module__ = __name__
    return placeholder


def _missing_c_library() -> None:
    return None


_NUMERIC_RUNTIME_IMPORT_ERROR: BaseException | None = None

try:
    from hala.numeric._surface import (
        PythonSurfaceBackendPacket,
        get_c_library as _get_c_lib,
        python_surface_backend_packet,
    )
    from hala.numeric.bvp import BVPResult, solve_bvp, solve_bvp_linear, solve_sturm_liouville
    from hala.numeric.dae import (
        DAEResult,
        consistent_initial_conditions,
        solve_dae,
        solve_semi_explicit_dae,
    )
    from hala.numeric.algorithms.ode_core import solve_ivp_hala as _solve_ivp_hala
    from hala.numeric.integrate import odeint as _numeric_odeint
    from hala.numeric.integrate import solve_ivp as _solve_ivp
    from hala.numeric.pde.pde_core import (
        DDEResult,
        PDEResult,
        bvp_solve,
        chebyshev_differentiation_matrix,
        dde_solve,
        fem_1d_elasticity,
        fem_1d_poisson,
        heat_equation_1d,
        laplace_equation_2d,
        shooting_method,
        spectral_ode_solve,
        spectral_poisson_2d,
        wave_equation_1d,
    )
    from hala.numeric.pde_fem import FEMSolver, FEMesh, solve_poisson_1d, solve_poisson_2d
except ModuleNotFoundError as exc:
    _NUMERIC_RUNTIME_IMPORT_ERROR = exc

    for _type_name in (
        "PythonSurfaceBackendPacket",
        "BVPResult",
        "DAEResult",
        "DDEResult",
        "PDEResult",
        "FEMSolver",
        "FEMesh",
    ):
        globals()[_type_name] = _missing_numeric_type(_type_name)

    _get_c_lib = _missing_c_library

    for _func_name in (
        "python_surface_backend_packet",
        "solve_bvp",
        "solve_bvp_linear",
        "solve_sturm_liouville",
        "consistent_initial_conditions",
        "solve_dae",
        "solve_semi_explicit_dae",
        "_solve_ivp_hala",
        "_numeric_odeint",
        "_solve_ivp",
        "bvp_solve",
        "chebyshev_differentiation_matrix",
        "dde_solve",
        "fem_1d_elasticity",
        "fem_1d_poisson",
        "heat_equation_1d",
        "laplace_equation_2d",
        "shooting_method",
        "spectral_ode_solve",
        "spectral_poisson_2d",
        "wave_equation_1d",
        "solve_poisson_1d",
        "solve_poisson_2d",
    ):
        globals()[_func_name] = _missing_numeric_runtime


def _runtime_diagnostic(
    code: str,
    severity: DiagnosticSeverity,
    message: str,
    **context: Any,
) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=code,
        severity=severity,
        message=message,
        context=dict(context),
    )


@dataclass(frozen=True)
class OdeRuntimeEventRecord:
    rule_name: str
    event_index: int
    t_event: float
    state_snapshot: tuple[float, ...]
    direction: str
    terminal: bool
    source_tag: str = ""
    bracket_start_time: float | None = None
    bracket_end_time: float | None = None
    location_method: str = ""

    def to_dict(self) -> dict[str, Any]:
        return {
            "rule_name": self.rule_name,
            "event_index": self.event_index,
            "t_event": self.t_event,
            "state_snapshot": list(self.state_snapshot),
            "direction": self.direction,
            "terminal": self.terminal,
            "source_tag": self.source_tag,
            "bracket_start_time": self.bracket_start_time,
            "bracket_end_time": self.bracket_end_time,
            "location_method": self.location_method,
        }


@dataclass(frozen=True)
class OdeRuntimeStats:
    n_rhs_eval: int
    n_jac_eval: int
    n_lu_decomp: int
    n_accepted: int
    n_rejected: int
    n_event_detect: int
    n_newton_iter: int
    wall_time_ms: float
    peak_memory_bytes: int

    @property
    def accepted_steps(self) -> int:
        return self.n_accepted

    @property
    def rejected_steps(self) -> int:
        return self.n_rejected

    def to_dict(self) -> dict[str, Any]:
        return {
            "n_rhs_eval": self.n_rhs_eval,
            "n_jac_eval": self.n_jac_eval,
            "n_lu_decomp": self.n_lu_decomp,
            "n_accepted": self.n_accepted,
            "n_rejected": self.n_rejected,
            "n_event_detect": self.n_event_detect,
            "n_newton_iter": self.n_newton_iter,
            "wall_time_ms": self.wall_time_ms,
            "peak_memory_bytes": self.peak_memory_bytes,
        }


@dataclass(frozen=True)
class OdeFormalSolveResult:
    system_definition: OdeSystemDefinition
    initial_values: OdeInitialValueSpecification
    solver_name: str
    backend: str
    native_backend_used: bool
    t: tuple[float, ...]
    y: tuple[tuple[float, ...], ...]
    status: str
    message: str
    success: bool
    stats: OdeRuntimeStats
    events: tuple[OdeRuntimeEventRecord, ...]
    event_audit_report: OdeEventAuditReport
    n_events_found: int
    step_trace: OdeStepTraceRecord
    result_archive: OdeResultArchive
    diagnostics: tuple[DiagnosticRecord, ...]

    @property
    def t_array(self) -> np.ndarray:
        return np.asarray(self.t, dtype=float)

    @property
    def y_array(self) -> np.ndarray:
        return np.asarray(self.y, dtype=float)

    @property
    def dynamics_result_object_pack(self) -> OdeDynamicsResultObjectPack:
        return hala_ode_dynamics_result_object_pack_from_formal_result(self)

    @property
    def time_advance_event_cache_pack(self) -> OdeTimeAdvanceEventCachePack:
        return hala_ode_time_advance_event_cache_pack_from_formal_result(self)

    @property
    def workspace_bundle(self) -> OdeRuntimeWorkspaceBundle:
        return hala_ode_workspace_bundle_from_formal_result(self)

    @property
    def workspace_records(self) -> tuple[dict[str, Any], ...]:
        return hala_ode_workspace_records_from_formal_result(self)

    def to_dict(self) -> dict[str, Any]:
        return {
            "system_definition": self.system_definition.to_dict(),
            "initial_values": self.initial_values.to_dict(),
            "solver_name": self.solver_name,
            "backend": self.backend,
            "native_backend_used": self.native_backend_used,
            "t": list(self.t),
            "y": [list(row) for row in self.y],
            "status": self.status,
            "message": self.message,
            "success": self.success,
            "stats": self.stats.to_dict(),
            "events": [item.to_dict() for item in self.events],
            "event_audit_report": self.event_audit_report.to_dict(),
            "n_events_found": self.n_events_found,
            "step_trace": self.step_trace.to_dict(),
            "result_archive": self.result_archive.to_dict(),
            "dynamics_result_object_pack": self.dynamics_result_object_pack.to_dict(),
            "time_advance_event_cache_pack": self.time_advance_event_cache_pack.to_dict(),
            "workspace_bundle": self.workspace_bundle.to_dict(),
            "workspace_records": [dict(item) for item in self.workspace_records],
            "diagnostics": [item.to_dict() for item in self.diagnostics],
        }


def _canonical_solver_name(solver_name: str) -> str:
    key = str(solver_name).strip().lower()
    alias_map = {
        "rk45": "dopri5",
        "dopri54": "dopri5",
        "dop853": "dopri853",
        "dopr853": "dopri853",
    }
    return alias_map.get(key, key)


def _solver_profile_semantics(
    solver_name: str,
) -> tuple[str, str, bool, bool]:
    solver_key = _canonical_solver_name(solver_name)
    return {
        "rk4": ("explicit_runge_kutta", "fixed_step", False, False),
        "dopri5": ("explicit_runge_kutta", "pid", True, True),
        "dopri853": ("explicit_runge_kutta", "pid", True, True),
        "verner65": ("explicit_runge_kutta", "pid", True, True),
        "bdf": ("multistep_implicit", "gustafsson", True, False),
        "radau": ("implicit_runge_kutta", "newton_embedded", True, True),
        "sdirk": ("implicit_runge_kutta", "gustafsson", True, True),
        "rosenbrock": ("linearly_implicit", "gustafsson", True, True),
        "adams": ("multistep_explicit", "predictor_corrector", True, True),
        "auto": ("general_purpose", "standard", True, False),
    }.get(solver_key, ("general_purpose", "standard", True, False))


def _runtime_solver_profile(
    solver_name: str,
    t0: float,
    t_end: float,
) -> OdeErrorControlProfile:
    solver_key = _canonical_solver_name(solver_name)
    span = max(float(t_end) - float(t0), 1.0)
    method_family, step_controller, adaptive, dense_output = _solver_profile_semantics(solver_key)
    initial_step = span / 100.0 if not adaptive else 0.0
    return hala_ode_error_control_profile(
        solver_key,
        method_family=method_family,
        step_controller=step_controller,
        tolerance_mode="scalar",
        error_norm_kind="weighted_rms",
        rtol=1.0e-6,
        atol=1.0e-9,
        max_steps=8192,
        initial_step=initial_step,
        min_step=0.0,
        max_step=span,
        adaptive=adaptive,
        dense_output=dense_output,
    )


def _realize_runtime_profile(
    profile: OdeErrorControlProfile,
    solver_name: str,
) -> OdeErrorControlProfile:
    actual_solver_name = _canonical_solver_name(solver_name)
    if _canonical_solver_name(profile.solver_name) == actual_solver_name:
        return profile
    method_family, step_controller, adaptive, _ = _solver_profile_semantics(actual_solver_name)
    return hala_ode_error_control_profile(
        actual_solver_name,
        method_family=method_family,
        step_controller=step_controller,
        tolerance_mode=profile.tolerance_mode,
        error_norm_kind=profile.error_norm_kind,
        rtol=profile.rtol,
        atol=profile.atol,
        max_steps=profile.max_steps,
        initial_step=profile.initial_step,
        min_step=profile.min_step,
        max_step=profile.max_step,
        adaptive=adaptive,
        dense_output=profile.dense_output,
    )


def _system_requires_implicit_runtime(
    system_definition: OdeSystemDefinition,
    *,
    mass_matrix_present: bool,
) -> bool:
    return _system_type_code(system_definition, has_mass=mass_matrix_present) in {1, 2, 3, 4}


def _system_requires_mass_preserving_runtime(
    system_definition: OdeSystemDefinition,
    *,
    mass_matrix_present: bool,
) -> bool:
    return mass_matrix_present or _system_type_code(system_definition, has_mass=mass_matrix_present) in {2, 3, 4}


def _default_formal_solver_name(
    system_definition: OdeSystemDefinition,
    *,
    jacobian_present: bool,
    mass_matrix_present: bool,
) -> str:
    del jacobian_present
    if _system_requires_implicit_runtime(system_definition, mass_matrix_present=mass_matrix_present):
        return "sdirk"
    return "dopri5"


def _native_runtime_solver_name(
    requested_solver_name: str,
    *,
    system_definition: OdeSystemDefinition,
    jacobian_present: bool,
    mass_matrix_present: bool,
) -> str:
    solver_name = _canonical_solver_name(requested_solver_name)
    system_type = _system_type_code(system_definition, has_mass=mass_matrix_present)
    requires_implicit_runtime = _system_requires_implicit_runtime(
        system_definition,
        mass_matrix_present=mass_matrix_present,
    )
    requires_mass_preserving_runtime = _system_requires_mass_preserving_runtime(
        system_definition,
        mass_matrix_present=mass_matrix_present,
    )
    explicit_system = system_type == 0 and not requires_mass_preserving_runtime

    if solver_name == "auto":
        if requires_implicit_runtime:
            solver_name = "sdirk"
        elif jacobian_present and int(system_definition.n_vars) > 50:
            solver_name = "bdf"
        else:
            solver_name = "dopri5"
    elif solver_name in {"rk4", "dopri5", "adams"} and requires_implicit_runtime:
        solver_name = "sdirk"
    elif solver_name in {"bdf", "radau", "rosenbrock"} and requires_mass_preserving_runtime:
        solver_name = "sdirk"

    if solver_name == "radau" and explicit_system and not jacobian_present:
        return "dopri5"
    return solver_name


def _native_execution_solver_candidates(
    profile: OdeErrorControlProfile,
    *,
    system_definition: OdeSystemDefinition,
    jacobian_present: bool,
    mass_matrix_present: bool,
) -> tuple[str, ...]:
    requested = _canonical_solver_name(profile.solver_name)
    candidates: list[str] = []
    requires_implicit_runtime = _system_requires_implicit_runtime(
        system_definition,
        mass_matrix_present=mass_matrix_present,
    )
    requires_mass_preserving_runtime = _system_requires_mass_preserving_runtime(
        system_definition,
        mass_matrix_present=mass_matrix_present,
    )

    def _append(candidate: str) -> None:
        normalized = _native_runtime_solver_name(
            candidate,
            system_definition=system_definition,
            jacobian_present=jacobian_present,
            mass_matrix_present=mass_matrix_present,
        )
        if normalized not in candidates:
            candidates.append(normalized)

    if requires_mass_preserving_runtime:
        # The live native runtime only preserves mass-matrix semantics through
        # the SDIRK path. Legacy BDF/Radau adapters ignore the bound mass
        # operator, so do not route mass-aware workflows through them.
        _append("sdirk")
        return tuple(candidates)

    if requested in {"auto", "rk4", "dopri5", "dopri853", "verner65", "adams"} and requires_implicit_runtime:
        _append("sdirk")
        return tuple(candidates)

    _append(requested)

    if profile.dense_output and candidates and candidates[0] == "bdf":
        _append("radau")

    if requested == "rosenbrock":
        _append("sdirk")
        _append("radau")
    elif requested == "sdirk":
        _append("radau")

    return tuple(candidates)


def _is_retryable_native_runtime_error(exc: BaseException) -> bool:
    message = str(exc).lower()
    return any(
        marker in message
        for marker in (
            "native ode system object validation failed",
            "null hala_array_t pointer",
            "native ode solve returned a null solution handle",
        )
    )


def _call_with_bound_parameters(
    func: Callable[..., Any],
    *args: Any,
    parameters: Mapping[str, float],
) -> Any:
    try:
        signature = inspect.signature(func)
    except (TypeError, ValueError):
        return func(*args, parameters)

    positional_count = 0
    accepts_varargs = False
    for parameter in signature.parameters.values():
        if parameter.kind == inspect.Parameter.VAR_POSITIONAL:
            accepts_varargs = True
            break
        if parameter.kind in (
            inspect.Parameter.POSITIONAL_ONLY,
            inspect.Parameter.POSITIONAL_OR_KEYWORD,
        ):
            positional_count += 1

    if accepts_varargs or positional_count >= len(args) + 1:
        return func(*args, parameters)
    return func(*args)


class _FormalParameterScope(Mapping[str, float]):
    __slots__ = ("_declared_names", "_system_id", "_values")

    def __init__(
        self,
        *,
        system_id: str,
        declared_names: Sequence[str],
        values: Mapping[str, float],
    ) -> None:
        self._system_id = str(system_id)
        self._declared_names = tuple(str(name) for name in declared_names)
        self._values = {
            str(name): float(value)
            for name, value in values.items()
        }

    def __getitem__(self, key: str) -> float:
        normalized_key = str(key)
        if normalized_key in self._values:
            return self._values[normalized_key]
        if self._declared_names:
            declared = ", ".join(repr(name) for name in self._declared_names)
            raise ValueError(
                "python callback requested undeclared formal parameter "
                f"{normalized_key!r} on system_definition {self._system_id!r}; "
                f"declared formal parameters: {declared}"
            )
        raise ValueError(
            "python callback requested formal parameter "
            f"{normalized_key!r} on system_definition {self._system_id!r} "
            "without frozen parameter_bindings"
        )

    def __iter__(self):
        return iter(self._values)

    def __len__(self) -> int:
        return len(self._values)


def _ensure_runtime_vector(
    value: Any,
    n_vars: int,
    field_name: str,
) -> np.ndarray:
    array_value = np.asarray(value, dtype=float)
    if array_value.ndim == 0:
        array_value = array_value.reshape(1)
    else:
        array_value = array_value.reshape(-1)
    if array_value.size != n_vars:
        raise ValueError(f"{field_name} must return {n_vars} values, got {array_value.size}")
    return array_value


def _ensure_runtime_matrix(
    value: Any,
    n_vars: int,
    field_name: str,
) -> np.ndarray:
    array_value = np.asarray(value, dtype=float)
    if array_value.shape != (n_vars, n_vars):
        raise ValueError(
            f"{field_name} must return a ({n_vars}, {n_vars}) dense matrix, got {array_value.shape}"
        )
    return np.ascontiguousarray(array_value, dtype=np.float64)


def _formal_parameters(
    system_definition: OdeSystemDefinition,
) -> Mapping[str, float]:
    if system_definition.parameter_names and not system_definition.parameter_bindings:
        raise ValueError(
            "formal system definitions with parameter_names must freeze parameter_bindings "
            "before they can run through hala_ode_solve_formal_ivp"
        )
    return _FormalParameterScope(
        system_id=system_definition.system_id,
        declared_names=system_definition.parameter_names,
        values={
            item.parameter_name: float(item.parameter_value)
            for item in system_definition.parameter_bindings
        },
    )


def _formal_event_rule_contracts(
    system_definition: OdeSystemDefinition,
) -> tuple[OdeEventRuleContract, ...]:
    contracts = tuple(system_definition.event_rule_contracts)
    if system_definition.event_rule_names and not contracts:
        raise ValueError(
            "formal system definitions with event_rule_names must freeze event_rule_contracts "
            "before they can run through hala_ode_solve_formal_ivp"
        )
    return contracts


def _resolve_formal_event_functions(
    system_definition: OdeSystemDefinition,
    event_functions: Mapping[str, Callable[..., Any]] | Sequence[Callable[..., Any] | None] | None,
) -> tuple[Callable[..., Any] | None, ...]:
    contracts = _formal_event_rule_contracts(system_definition)
    if not contracts:
        if event_functions is not None:
            raise ValueError(
                "event_functions require formal event_rule_contracts on system_definition"
            )
        return ()

    if event_functions is None:
        if any(item.enabled for item in contracts):
            raise ValueError(
                "event_functions must be provided for enabled formal event_rule_contracts"
            )
        return tuple(None for _ in contracts)

    if isinstance(event_functions, Mapping):
        provided = {
            str(rule_name): callback
            for rule_name, callback in event_functions.items()
        }
        undeclared_rules = tuple(
            sorted(set(provided) - {contract.rule_name for contract in contracts})
        )
        if undeclared_rules:
            raise ValueError(
                "event_functions mapping must not declare undeclared formal event rules: "
                + ", ".join(repr(rule_name) for rule_name in undeclared_rules)
            )
        resolved = []
        for contract in contracts:
            callback = provided.get(contract.rule_name)
            if callback is None:
                if not contract.enabled:
                    resolved.append(None)
                    continue
                raise ValueError(
                    f"missing event function for enabled rule {contract.rule_name!r}"
                )
            if not callable(callback):
                raise ValueError(
                    f"event function for rule {contract.rule_name!r} must be callable"
                )
            if not contract.enabled:
                raise ValueError(
                    f"disabled event rule {contract.rule_name!r} must not receive an event function"
                )
            resolved.append(callback)
        return tuple(resolved)

    resolved = tuple(event_functions)
    if len(resolved) != len(contracts):
        raise ValueError(
            "event_functions sequence must align one-to-one with formal event_rule_contracts"
        )
    for contract, callback in zip(contracts, resolved):
        if callback is None:
            if contract.enabled:
                raise ValueError(
                    f"enabled event rule {contract.rule_name!r} requires a callable event function"
                )
            continue
        if not callable(callback):
            raise ValueError(
                f"event function for rule {contract.rule_name!r} must be callable"
            )
        if not contract.enabled:
            raise ValueError(
                f"disabled event rule {contract.rule_name!r} must not receive an event function"
            )
    return resolved


def _system_type_code(
    system_definition: OdeSystemDefinition,
    *,
    has_mass: bool,
) -> int:
    key = str(system_definition.system_type).strip().lower()
    if "hamilton" in key:
        return 7
    if "stochastic" in key or key.startswith("sde"):
        return 6
    if "delay" in key or key.startswith("dde"):
        return 5
    if "dae" in key or has_mass:
        return 2
    if "hybrid" in key:
        return 8
    if "implicit" in key:
        return 1
    return 0


def odeint(func, y0, t, args=(), method="RK45", **kwargs):
    """Compatibility wrapper returning a NumPy array."""
    result = _numeric_odeint(func, y0, t, args=args, method=method, **kwargs)
    if hasattr(result, "data"):
        return np.asarray(result.data)
    return np.asarray(result)


def solve_ivp(*args, **kwargs):
    """Forward to the canonical IVP solver."""
    return _solve_ivp(*args, **kwargs)


def ode_bdf(func, y0, t, jac=None, args=()):
    """Compatibility wrapper for the old fixed-grid BDF entrypoint."""
    del jac

    t = np.asarray(t, dtype=float)
    if t.ndim != 1 or len(t) < 2:
        raise ValueError("t must be a one-dimensional grid with at least two points")

    if args:
        def wrapped(time, y):
            return np.asarray(func(y, time, *args))
    else:
        def wrapped(time, y):
            return np.asarray(func(y, time))

    result = _solve_ivp(
        wrapped,
        (float(t[0]), float(t[-1])),
        y0,
        method="BDF",
        t_eval=t,
    )
    return np.asarray(result.y).T


def dae_solve(func, y0, yp0, t, mass_matrix=None):
    """Compatibility wrapper for mass-matrix DAEs."""
    t = np.asarray(t, dtype=float)
    y0 = np.asarray(y0, dtype=float)
    yp0 = np.asarray(yp0, dtype=float)
    matrix = np.eye(len(y0)) if mass_matrix is None else np.asarray(mass_matrix, dtype=float)

    def residual(time, y, yp):
        return matrix @ np.asarray(yp, dtype=float) - np.asarray(func(time, y), dtype=float)

    return solve_dae(residual, (float(t[0]), float(t[-1])), y0, yp0, t_eval=t)


def dde23(func, delays, history, t_span, options=None):
    """Compatibility wrapper for the old DDE API."""
    options = options or {}
    return dde_solve(
        func,
        history,
        delays,
        t_span,
        t_eval=options.get("t_eval"),
        max_step=options.get("max_step", 0.01),
    )


def ode_surface_packet() -> PythonSurfaceBackendPacket:
    """返回 ODE facade 的 backend/fallback 编排视图。"""
    return python_surface_backend_packet(
        "ode",
        (
            "ivp",
            "formal_ivp_workflow",
            "bdf",
            "dae",
            "bvp",
            "dde",
            "pde",
            "fem",
        ),
    )


try:
    import ctypes as _ctypes

    _c_double_p = _ctypes.POINTER(_ctypes.c_double)
    _HalaOdeFunc = _ctypes.CFUNCTYPE(
        None,
        _ctypes.c_double,
        _c_double_p,
        _c_double_p,
        _ctypes.c_int64,
        _ctypes.c_void_p,
    )

    def _wrap_ode_func(func, n_vars):
        @_HalaOdeFunc
        def _cb(time, y_ptr, dydt_ptr, n, _ctx):
            y = np.ctypeslib.as_array(y_ptr, shape=(n,)).copy()
            values = np.asarray(func(y, time))
            dst = np.ctypeslib.as_array(dydt_ptr, shape=(n,))
            dst[:] = values

        return _cb

    _py_odeint = odeint

    def _c_odeint(func, y0, t, args=(), method="RK45", rtol=1e-6, atol=1e-9, max_step=np.inf):
        lib = _get_c_lib()
        if lib is not None and len(args) == 0:
            try:
                y0_arr = np.atleast_1d(np.asarray(y0, dtype=float))
                t_arr = np.asarray(t, dtype=float)
                n_vars = len(y0_arr)
                t0 = float(t_arr[0])
                t1 = float(t_arr[-1])
                cb = _wrap_ode_func(func, n_vars)
                y0_c = np.ascontiguousarray(y0_arr, dtype=np.float64)

                if method.lower() == "rk4":
                    dt = float(t_arr[1] - t_arr[0]) if len(t_arr) > 1 else 0.01
                    result = lib.hala_ode_rk4(
                        cb,
                        y0_c.ctypes.data_as(_c_double_p),
                        _ctypes.c_int64(n_vars),
                        _ctypes.c_double(t0),
                        _ctypes.c_double(t1),
                        _ctypes.c_double(dt),
                        None,
                    )
                    if result.status == 0:
                        from hala._c_bridge import _hala_to_array

                        t_out = _hala_to_array(result.t)
                        y_out = _hala_to_array(result.y).reshape(-1, n_vars)
                        lib.hala_ode_result_free(_ctypes.byref(result))
                        y_interp = np.zeros((len(t_arr), n_vars))
                        for index in range(n_vars):
                            y_interp[:, index] = np.interp(t_arr, t_out, y_out[:, index])
                        return y_interp

                if method.lower() in ("rk45", "dopri5"):
                    result = lib.hala_ode_dopri5(
                        cb,
                        y0_c.ctypes.data_as(_c_double_p),
                        _ctypes.c_int64(n_vars),
                        _ctypes.c_double(t0),
                        _ctypes.c_double(t1),
                        _ctypes.c_double(rtol),
                        _ctypes.c_double(atol),
                        None,
                    )
                    if result.status == 0:
                        from hala._c_bridge import _hala_to_array

                        t_out = _hala_to_array(result.t)
                        y_out = _hala_to_array(result.y).reshape(-1, n_vars)
                        lib.hala_ode_result_free(_ctypes.byref(result))
                        y_interp = np.zeros((len(t_arr), n_vars))
                        for index in range(n_vars):
                            y_interp[:, index] = np.interp(t_arr, t_out, y_out[:, index])
                        return y_interp
            except Exception:
                pass
        return _py_odeint(func, y0, t, args=args, method=method, rtol=rtol, atol=atol, max_step=max_step)

    odeint = _c_odeint

    _py_ode_bdf = ode_bdf

    def _c_ode_bdf(func, y0, t, jac=None, args=()):
        lib = _get_c_lib()
        if lib is not None and len(args) == 0 and jac is None:
            try:
                y0_arr = np.atleast_1d(np.asarray(y0, dtype=float))
                t_arr = np.asarray(t, dtype=float)
                n_vars = len(y0_arr)
                t0 = float(t_arr[0])
                t1 = float(t_arr[-1])
                cb = _wrap_ode_func(func, n_vars)
                y0_c = np.ascontiguousarray(y0_arr, dtype=np.float64)
                result = lib.hala_ode_bdf(
                    cb,
                    y0_c.ctypes.data_as(_c_double_p),
                    _ctypes.c_int64(n_vars),
                    _ctypes.c_double(t0),
                    _ctypes.c_double(t1),
                    _ctypes.c_double(1e-3),
                    _ctypes.c_double(1e-6),
                    None,
                )
                if result.status == 0:
                    from hala._c_bridge import _hala_to_array

                    t_out = _hala_to_array(result.t)
                    y_out = _hala_to_array(result.y).reshape(-1, n_vars)
                    lib.hala_ode_result_free(_ctypes.byref(result))
                    y_interp = np.zeros((len(t_arr), n_vars))
                    for index in range(n_vars):
                        y_interp[:, index] = np.interp(t_arr, t_out, y_out[:, index])
                    return y_interp
            except Exception:
                pass
        return _py_ode_bdf(func, y0, t, jac=jac, args=args)

    ode_bdf = _c_ode_bdf

except Exception:
    pass


try:
    import ctypes as _ctypes

    _HALA_MAX_NDIM = 32
    _HALA_MAX_EVENTS = 64
    _HALA_MAX_NAME = 128
    _HALA_MAX_TAG = 64
    _HALA_MAX_MSG = 256
    _HALA_F32 = 0
    _HALA_F64 = 1
    _HALA_I32 = 4
    _HALA_I64 = 5
    _HALA_BOOL = 7

    class _HalaArray(_ctypes.Structure):
        _fields_ = [
            ("data", _ctypes.c_void_p),
            ("shape", _ctypes.c_int64 * _HALA_MAX_NDIM),
            ("strides", _ctypes.c_int64 * _HALA_MAX_NDIM),
            ("ndim", _ctypes.c_int32),
            ("size", _ctypes.c_int64),
            ("dtype", _ctypes.c_int32),
            ("refcount", _ctypes.c_int32),
            ("flags", _ctypes.c_uint32),
            ("base", _ctypes.c_void_p),
        ]


    _HalaArrayPtr = _ctypes.POINTER(_HalaArray)
    _c_bool_array = _ctypes.c_bool * _HALA_MAX_EVENTS
    _c_i32_array = _ctypes.c_int32 * _HALA_MAX_EVENTS


    _HalaOdeRhsFunc = _ctypes.CFUNCTYPE(
        None,
        _ctypes.c_double,
        _c_double_p,
        _c_double_p,
        _ctypes.c_int64,
        _ctypes.c_void_p,
    )
    _HalaOdeJacFunc = _HalaOdeRhsFunc
    _HalaOdeMassFunc = _ctypes.CFUNCTYPE(
        None,
        _ctypes.c_double,
        _c_double_p,
        _ctypes.c_int64,
        _ctypes.c_void_p,
    )
    _HalaOdeEventFunc = _ctypes.CFUNCTYPE(
        _ctypes.c_double,
        _ctypes.c_double,
        _c_double_p,
        _ctypes.c_int64,
        _ctypes.c_void_p,
    )


    class _HalaOdeSparsity(_ctypes.Structure):
        _fields_ = [
            ("nnz", _ctypes.c_int64),
            ("row_idx", _ctypes.POINTER(_ctypes.c_int64)),
            ("col_idx", _ctypes.POINTER(_ctypes.c_int64)),
        ]


    class _HalaOdeSystem(_ctypes.Structure):
        _fields_ = [
            ("n_vars", _ctypes.c_int64),
            ("rhs", _HalaOdeRhsFunc),
            ("jacobian", _HalaOdeJacFunc),
            ("mass", _HalaOdeMassFunc),
            ("events", _ctypes.POINTER(_HalaOdeEventFunc)),
            ("n_events", _ctypes.c_int32),
            ("user_ctx", _ctypes.c_void_p),
            ("name", _ctypes.c_char * _HALA_MAX_NAME),
            ("type", _ctypes.c_int32),
            ("params", _ctypes.POINTER(_ctypes.c_double)),
            ("n_params", _ctypes.c_int32),
            ("is_autonomous", _ctypes.c_bool),
            ("sparsity_pattern", _ctypes.POINTER(_HalaOdeSparsity)),
        ]


    class _HalaOdeIC(_ctypes.Structure):
        _fields_ = [
            ("t0", _ctypes.c_double),
            ("y0", _ctypes.POINTER(_ctypes.c_double)),
            ("yp0", _ctypes.POINTER(_ctypes.c_double)),
            ("algebraic_mask", _ctypes.POINTER(_ctypes.c_bool)),
            ("is_consistent", _ctypes.c_bool),
            ("source_tag", _ctypes.c_char * _HALA_MAX_TAG),
            ("n_vars", _ctypes.c_int64),
        ]


    class _HalaOdeConfig(_ctypes.Structure):
        _fields_ = [
            ("solver", _ctypes.c_int32),
            ("rtol", _ctypes.c_double),
            ("atol", _ctypes.c_double),
            ("atol_vec", _ctypes.POINTER(_ctypes.c_double)),
            ("rtol_vec", _ctypes.POINTER(_ctypes.c_double)),
            ("max_steps", _ctypes.c_int64),
            ("h0", _ctypes.c_double),
            ("h_min", _ctypes.c_double),
            ("h_max", _ctypes.c_double),
            ("t_eval", _ctypes.POINTER(_ctypes.c_double)),
            ("n_t_eval", _ctypes.c_int64),
            ("dense_output", _ctypes.c_bool),
            ("event_terminal", _c_bool_array),
            ("event_direction", _c_i32_array),
            ("jac_lower_bw", _ctypes.c_int32),
            ("jac_upper_bw", _ctypes.c_int32),
            ("max_newton_iter", _ctypes.c_int32),
            ("newton_tol", _ctypes.c_double),
            ("use_fd_jacobian", _ctypes.c_bool),
            ("checkpoint_interval", _ctypes.c_int64),
        ]


    class _HalaOdeSystemObject(_ctypes.Structure):
        _fields_ = [
            ("schema_version", _ctypes.c_int32),
            ("system_type", _ctypes.c_int32),
            ("solver", _ctypes.c_int32),
            ("n_vars", _ctypes.c_int64),
            ("n_events", _ctypes.c_int32),
            ("n_params", _ctypes.c_int32),
            ("stepper_order", _ctypes.c_int32),
            ("stepper_embedded_order", _ctypes.c_int32),
            ("max_steps", _ctypes.c_int64),
            ("rtol", _ctypes.c_double),
            ("atol", _ctypes.c_double),
            ("h0", _ctypes.c_double),
            ("h_min", _ctypes.c_double),
            ("h_max", _ctypes.c_double),
            ("has_rhs", _ctypes.c_bool),
            ("has_jacobian", _ctypes.c_bool),
            ("has_mass", _ctypes.c_bool),
            ("has_sparsity", _ctypes.c_bool),
            ("is_autonomous", _ctypes.c_bool),
            ("dense_output", _ctypes.c_bool),
            ("stepper_adaptive", _ctypes.c_bool),
            ("stepper_implicit", _ctypes.c_bool),
            ("stepper_supports_events", _ctypes.c_bool),
            ("stepper_supports_dense_output", _ctypes.c_bool),
            ("stepper_supports_stiff", _ctypes.c_bool),
            ("stepper_supports_dae", _ctypes.c_bool),
            ("system_name", _ctypes.c_char * _HALA_MAX_NAME),
            ("stepper_name", _ctypes.c_char * _HALA_MAX_NAME),
            ("version_tag", _ctypes.c_char * _HALA_MAX_TAG),
        ]


    class _HalaOdeStats(_ctypes.Structure):
        _fields_ = [
            ("n_rhs_eval", _ctypes.c_int64),
            ("n_jac_eval", _ctypes.c_int64),
            ("n_lu_decomp", _ctypes.c_int64),
            ("n_accepted", _ctypes.c_int64),
            ("n_rejected", _ctypes.c_int64),
            ("n_event_detect", _ctypes.c_int64),
            ("n_newton_iter", _ctypes.c_int64),
            ("wall_time_ms", _ctypes.c_double),
            ("peak_memory_bytes", _ctypes.c_int64),
        ]


    class _HalaOdeTrajectory(_ctypes.Structure):
        _fields_ = [
            ("t_data", _HalaArrayPtr),
            ("y_data", _HalaArrayPtr),
            ("dydt_data", _HalaArrayPtr),
            ("h_data", _HalaArrayPtr),
            ("err_data", _HalaArrayPtr),
            ("n_steps", _ctypes.c_int64),
            ("capacity", _ctypes.c_int64),
            ("dense_coeffs", _HalaArrayPtr),
        ]


    class _HalaOdeEventRecord(_ctypes.Structure):
        _fields_ = [
            ("t_event", _ctypes.c_double),
            ("y_event", _ctypes.c_double * 64),
            ("captured_n_vars", _ctypes.c_int64),
            ("bracket_t_left", _ctypes.c_double),
            ("bracket_t_right", _ctypes.c_double),
            ("bracket_g_left", _ctypes.c_double),
            ("bracket_g_right", _ctypes.c_double),
            ("g_event", _ctypes.c_double),
            ("locate_iterations", _ctypes.c_int32),
            ("locate_tolerance", _ctypes.c_double),
            ("locate_method", _ctypes.c_int32),
            ("locate_converged", _ctypes.c_bool),
            ("event_idx", _ctypes.c_int32),
            ("direction", _ctypes.c_int32),
            ("is_terminal", _ctypes.c_bool),
        ]


    class _HalaOdeSolution(_ctypes.Structure):
        _fields_ = [
            ("status", _ctypes.c_int32),
            ("trajectory", _HalaOdeTrajectory),
            ("events", _ctypes.POINTER(_HalaOdeEventRecord)),
            ("n_events_found", _ctypes.c_int32),
            ("stats", _HalaOdeStats),
            ("message", _ctypes.c_char * _HALA_MAX_MSG),
            ("system", _ctypes.POINTER(_HalaOdeSystem)),
            ("config", _ctypes.POINTER(_HalaOdeConfig)),
        ]


    _NATIVE_ODE_SOLVER_CODES = {
        "rk4": 0,
        "dopri5": 1,
        "dopri853": 2,
        "verner65": 3,
        "bdf": 4,
        "radau": 5,
        "sdirk": 6,
        "rosenbrock": 7,
        "adams": 8,
        "auto": 9,
    }

    _HALA_DTYPE_FROM_CODE = {
        _HALA_F32: np.dtype(np.float32),
        _HALA_F64: np.dtype(np.float64),
        _HALA_I32: np.dtype(np.int32),
        _HALA_I64: np.dtype(np.int64),
        _HALA_BOOL: np.dtype(np.bool_),
    }


    def _decode_c_buffer(buffer: Any) -> str:
        return bytes(buffer).split(b"\0", 1)[0].decode("utf-8", errors="ignore")


    def _hala_array_to_numpy(handle: _HalaArrayPtr) -> np.ndarray:
        if not handle:
            raise ValueError("null hala_array_t pointer")

        view = handle.contents
        dtype = _HALA_DTYPE_FROM_CODE.get(int(view.dtype))
        if dtype is None:
            raise TypeError(f"unsupported hala_array_t dtype code: {view.dtype}")

        size = int(view.size)
        if size == 0:
            dense = np.empty((0,), dtype=dtype)
        else:
            dense = np.frombuffer(
                _ctypes.string_at(view.data, size * dtype.itemsize),
                dtype=dtype,
                count=size,
            ).copy()

        shape = tuple(int(view.shape[index]) for index in range(int(view.ndim)))
        if not shape:
            return dense.reshape(())
        return dense.reshape(shape)


    def _configure_native_ode_formal_runtime(lib: Any) -> Any | None:
        if getattr(lib, "_hala_ode_formal_runtime_configured", False):
            return lib

        required = (
            "hala_ode_system_create",
            "hala_ode_system_destroy",
            "hala_ode_system_set_jacobian",
            "hala_ode_system_set_mass",
            "hala_ode_system_set_events",
            "hala_ode_system_set_params",
            "hala_ode_system_object_init",
            "hala_ode_ic_create",
            "hala_ode_ic_destroy",
            "hala_ode_config_default",
            "hala_ode_config_destroy",
            "hala_ode_config_set_tolerances",
            "hala_ode_config_set_step_limits",
            "hala_ode_config_set_output_times",
            "hala_ode_solution_destroy",
            "hala_ode_solution_interpolate",
            "hala_ode_solve",
        )
        if any(not hasattr(lib, name) for name in required):
            return None

        lib.hala_ode_system_create.argtypes = [
            _ctypes.c_int64,
            _HalaOdeRhsFunc,
            _ctypes.c_void_p,
        ]
        lib.hala_ode_system_create.restype = _ctypes.POINTER(_HalaOdeSystem)
        lib.hala_ode_system_destroy.argtypes = [_ctypes.POINTER(_HalaOdeSystem)]
        lib.hala_ode_system_destroy.restype = None
        lib.hala_ode_system_set_jacobian.argtypes = [
            _ctypes.POINTER(_HalaOdeSystem),
            _HalaOdeJacFunc,
        ]
        lib.hala_ode_system_set_jacobian.restype = _ctypes.c_int32
        lib.hala_ode_system_set_mass.argtypes = [
            _ctypes.POINTER(_HalaOdeSystem),
            _HalaOdeMassFunc,
        ]
        lib.hala_ode_system_set_mass.restype = _ctypes.c_int32
        lib.hala_ode_system_set_events.argtypes = [
            _ctypes.POINTER(_HalaOdeSystem),
            _ctypes.POINTER(_HalaOdeEventFunc),
            _ctypes.c_int32,
        ]
        lib.hala_ode_system_set_events.restype = _ctypes.c_int32
        lib.hala_ode_system_set_params.argtypes = [
            _ctypes.POINTER(_HalaOdeSystem),
            _ctypes.POINTER(_ctypes.c_double),
            _ctypes.c_int32,
        ]
        lib.hala_ode_system_set_params.restype = _ctypes.c_int32
        lib.hala_ode_system_object_init.argtypes = [
            _ctypes.POINTER(_HalaOdeSystemObject),
            _ctypes.POINTER(_HalaOdeSystem),
            _ctypes.POINTER(_HalaOdeConfig),
        ]
        lib.hala_ode_system_object_init.restype = _ctypes.c_int32
        lib.hala_ode_ic_create.argtypes = [
            _ctypes.c_int64,
            _ctypes.c_double,
            _ctypes.POINTER(_ctypes.c_double),
        ]
        lib.hala_ode_ic_create.restype = _ctypes.POINTER(_HalaOdeIC)
        lib.hala_ode_ic_destroy.argtypes = [_ctypes.POINTER(_HalaOdeIC)]
        lib.hala_ode_ic_destroy.restype = None
        lib.hala_ode_config_default.argtypes = [_ctypes.c_int32]
        lib.hala_ode_config_default.restype = _ctypes.POINTER(_HalaOdeConfig)
        lib.hala_ode_config_destroy.argtypes = [_ctypes.POINTER(_HalaOdeConfig)]
        lib.hala_ode_config_destroy.restype = None
        lib.hala_ode_config_set_tolerances.argtypes = [
            _ctypes.POINTER(_HalaOdeConfig),
            _ctypes.c_double,
            _ctypes.c_double,
        ]
        lib.hala_ode_config_set_tolerances.restype = _ctypes.c_int32
        lib.hala_ode_config_set_step_limits.argtypes = [
            _ctypes.POINTER(_HalaOdeConfig),
            _ctypes.c_double,
            _ctypes.c_double,
            _ctypes.c_double,
        ]
        lib.hala_ode_config_set_step_limits.restype = _ctypes.c_int32
        lib.hala_ode_config_set_output_times.argtypes = [
            _ctypes.POINTER(_HalaOdeConfig),
            _ctypes.POINTER(_ctypes.c_double),
            _ctypes.c_int64,
        ]
        lib.hala_ode_config_set_output_times.restype = _ctypes.c_int32
        lib.hala_ode_solution_destroy.argtypes = [_ctypes.POINTER(_HalaOdeSolution)]
        lib.hala_ode_solution_destroy.restype = None
        lib.hala_ode_solution_interpolate.argtypes = [
            _ctypes.POINTER(_HalaOdeSolution),
            _ctypes.c_double,
            _ctypes.POINTER(_ctypes.c_double),
            _ctypes.c_int64,
        ]
        lib.hala_ode_solution_interpolate.restype = _ctypes.c_int32
        lib.hala_ode_solve.argtypes = [
            _ctypes.POINTER(_HalaOdeSystem),
            _ctypes.POINTER(_HalaOdeIC),
            _ctypes.POINTER(_HalaOdeConfig),
            _ctypes.c_double,
        ]
        lib.hala_ode_solve.restype = _ctypes.POINTER(_HalaOdeSolution)

        lib._hala_ode_formal_runtime_configured = True
        return lib


    def _get_native_ode_formal_runtime_lib() -> Any | None:
        base = _get_c_lib()
        if base is None:
            return None
        return _configure_native_ode_formal_runtime(base)

except Exception:
    def _get_native_ode_formal_runtime_lib() -> Any | None:
        return None


def _native_status_ok(status_code: int) -> bool:
    return int(status_code) in (0, -4)


def _event_direction_code(direction: str) -> int:
    key = str(direction).strip().lower()
    if key in {"rising", "positive", "positive_crossing", "increasing"}:
        return 1
    if key in {"falling", "negative", "negative_crossing", "decreasing"}:
        return -1
    return 0


def _event_crossing_label(direction: int) -> str:
    if int(direction) > 0:
        return "rising"
    if int(direction) < 0:
        return "falling"
    return "any"


def _native_event_locate_method_label(method_code: int) -> str:
    return {
        0: "sample_hit",
        1: "brent_root",
        2: "midpoint_fallback",
    }.get(int(method_code), f"native_locate_method_{int(method_code)}")


def _runtime_solution_rows(
    value: Any,
    n_vars: int,
) -> np.ndarray:
    array_value = np.asarray(value, dtype=float)
    if array_value.ndim == 0:
        array_value = array_value.reshape(1, 1)
    elif array_value.ndim == 1:
        if n_vars != 1:
            raise ValueError(
                f"solution state data must expose {n_vars} variables, got a flat vector"
            )
        array_value = array_value.reshape(-1, 1)
    elif array_value.ndim != 2:
        raise ValueError("solution state data must be one- or two-dimensional")

    if array_value.shape[1] == n_vars:
        return np.ascontiguousarray(array_value, dtype=np.float64)
    if array_value.shape[0] == n_vars:
        return np.ascontiguousarray(array_value.T, dtype=np.float64)
    raise ValueError(
        f"solution state data shape {array_value.shape} is incompatible with {n_vars} variables"
    )


def _runtime_archive_diagnostics(
    *,
    system_definition: OdeSystemDefinition,
    backend: str,
    native_backend_used: bool,
    profile: OdeErrorControlProfile,
    requested_solver_name: str,
    stats: OdeRuntimeStats,
    event_count: int,
    status: Any,
) -> tuple[DiagnosticRecord, ...]:
    diagnostics = [
        _runtime_diagnostic(
            "HALA_ODE_RUNTIME_BACKEND_SELECTED",
            DiagnosticSeverity.INFO if native_backend_used else DiagnosticSeverity.WARNING,
            (
                "formal ODE workflow is running through the native system solver runtime"
                if native_backend_used
                else "formal ODE workflow is using the constrained Python fallback because the native system solver runtime is unavailable"
            ),
            backend=backend,
            native_backend_used=native_backend_used,
            requested_solver_name=requested_solver_name,
            solver_name=profile.solver_name,
        ),
        _runtime_diagnostic(
            "HALA_ODE_RESULT_ARCHIVE_READY",
            DiagnosticSeverity.INFO,
            "live ODE solve output has been normalized into the frozen result-archive path",
            status=status,
            workspace_targets=list(system_definition.integration_targets),
            backend=backend,
        ),
        _runtime_diagnostic(
            "HALA_ODE_ERROR_CONTROL_PROFILE_FROZEN",
            DiagnosticSeverity.INFO,
            "solver-selection and error-control configuration has been attached to the frozen step-trace record",
            solver_name=profile.solver_name,
            step_controller=profile.step_controller,
            tolerance_mode=profile.tolerance_mode,
            error_norm_kind=profile.error_norm_kind,
        ),
    ]

    if event_count > 0:
        diagnostics.append(
            _runtime_diagnostic(
                "HALA_ODE_EVENT_TRACE_RECORDED",
                DiagnosticSeverity.INFO,
                "evented solve output preserves event-hit semantics inside the frozen step-trace record",
                event_hits=event_count,
                solver_name=profile.solver_name,
            )
        )

    if stats.n_rejected > 0:
        diagnostics.append(
            _runtime_diagnostic(
                "HALA_ODE_ERROR_CONTROL_RECORDED",
                DiagnosticSeverity.INFO,
                "adaptive error-control activity has been summarized for the frozen step-trace record",
                accepted_steps=stats.n_accepted,
                rejected_steps=stats.n_rejected,
            )
        )

    if _canonical_solver_name(requested_solver_name) != _canonical_solver_name(profile.solver_name):
        diagnostics.append(
            _runtime_diagnostic(
                "HALA_ODE_SOLVER_PROFILE_COMPATIBILITY_ALIAS",
                DiagnosticSeverity.WARNING,
                "requested formal solver profile was executed through a compatible runtime solver kernel",
                backend=backend,
                requested_solver_name=requested_solver_name,
                executed_solver_name=profile.solver_name,
            )
        )

    if any(
        value not in (0, 0.0, None)
        for value in (
            stats.wall_time_ms,
            stats.peak_memory_bytes,
            stats.n_rhs_eval,
            stats.n_jac_eval,
            stats.n_newton_iter,
        )
    ):
        diagnostics.append(
            _runtime_diagnostic(
                "HALA_ODE_RUNTIME_SUMMARY_RECORDED",
                DiagnosticSeverity.INFO,
                "runtime performance and solver-iteration summary has been attached to the frozen result archive",
                wall_time_ms=stats.wall_time_ms,
                peak_memory_bytes=stats.peak_memory_bytes,
                n_rhs_eval=stats.n_rhs_eval,
                n_jac_eval=stats.n_jac_eval,
                n_newton_iter=stats.n_newton_iter,
            )
        )

    return tuple(diagnostics)


def _build_formal_solve_result(
    *,
    system_definition: OdeSystemDefinition,
    initial_values: OdeInitialValueSpecification,
    profile: OdeErrorControlProfile,
    solver_name: str,
    backend: str,
    native_backend_used: bool,
    t_values: np.ndarray,
    y_rows: np.ndarray,
    raw_status: Any,
    message: str,
    stats: OdeRuntimeStats,
    events: tuple[OdeRuntimeEventRecord, ...],
) -> OdeFormalSolveResult:
    requested_solver_name = _canonical_solver_name(profile.solver_name)
    effective_profile = _realize_runtime_profile(profile, solver_name)
    diagnostics = _runtime_archive_diagnostics(
        system_definition=system_definition,
        backend=backend,
        native_backend_used=native_backend_used,
        profile=effective_profile,
        requested_solver_name=requested_solver_name,
        stats=stats,
        event_count=len(events),
        status=raw_status,
    )
    solution_view = {
        "t": tuple(float(item) for item in np.asarray(t_values, dtype=float).reshape(-1)),
        "y": tuple(
            tuple(float(component) for component in row)
            for row in np.asarray(y_rows, dtype=float)
        ),
        "status": raw_status,
        "message": str(message) if message is not None else "",
        "success": _native_status_ok(int(raw_status)) if isinstance(raw_status, int) else bool(raw_status == "success"),
        "stats": stats,
        "events": events,
        "n_events_found": len(events),
    }
    step_trace = hala_ode_step_trace_record(
        system_definition.system_id,
        effective_profile.solver_name,
        solution_view,
        accepted_steps=stats.n_accepted,
        rejected_steps=stats.n_rejected,
        event_hits=len(events),
        error_control_profile=effective_profile,
        n_vars=system_definition.n_vars,
        initial_state=initial_values.y0,
    )
    event_audit_report = hala_ode_build_event_audit_report(
        system_definition,
        step_trace,
        events,
    )
    archive = hala_ode_build_result_archive(
        system_definition,
        initial_values,
        step_trace,
        status=raw_status,
        message=message,
        diagnostics=diagnostics + event_audit_report.diagnostics,
    )
    return OdeFormalSolveResult(
        system_definition=system_definition,
        initial_values=initial_values,
        solver_name=effective_profile.solver_name,
        backend=backend,
        native_backend_used=native_backend_used,
        t=solution_view["t"],
        y=solution_view["y"],
        status=archive.status,
        message=archive.message,
        success=archive.status in {"success", "event_terminal"},
        stats=stats,
        events=events,
        event_audit_report=event_audit_report,
        n_events_found=len(events),
        step_trace=step_trace,
        result_archive=archive,
        diagnostics=archive.diagnostics,
    )


def _fallback_method_name(profile: OdeErrorControlProfile) -> str:
    solver_key = _canonical_solver_name(profile.solver_name)
    method = {
        "rk4": "RK4",
        "dopri5": "RK45",
        "dopri853": "DOP853",
        "verner65": "DOP853",
        "bdf": "BDF",
        "adams": "Adams",
        "auto": "RK45",
    }.get(solver_key)
    if method is None:
        raise RuntimeError(
            f"python fallback does not support formal solver profile {profile.solver_name!r}; "
            "use backend='native' or install the native ODE runtime"
        )
    return method


def _weighted_explicit_error_norm(
    y_curr: np.ndarray,
    y_next: np.ndarray,
    err_est: np.ndarray,
    *,
    rtol: float,
    atol: float,
) -> float:
    scale = float(atol) + float(rtol) * np.maximum(np.abs(y_curr), np.abs(y_next))
    scale = np.where(scale > 0.0, scale, 1.0)
    ratio = np.abs(err_est) / scale
    if not np.all(np.isfinite(ratio)):
        return math.inf
    return float(np.sqrt(np.mean(ratio * ratio)))


def _suggest_explicit_step(
    profile: OdeErrorControlProfile,
    *,
    h_current: float,
    err_norm: float,
    order: int,
    accepted: bool,
    remaining: float,
) -> float:
    if h_current <= 0.0 or order <= 0:
        return 0.0
    if not math.isfinite(err_norm) or err_norm <= 0.0:
        factor = 5.0
    else:
        factor = 0.9 * (float(err_norm) ** (-1.0 / float(order)))
    factor = max(0.2, min(factor, 5.0))
    if not accepted and factor > 1.0:
        factor = 1.0

    h_new = float(h_current) * factor
    if not math.isfinite(h_new) or h_new <= 0.0:
        h_new = float(h_current) * 0.2

    min_step = max(float(profile.min_step), 0.0)
    max_step = float(profile.max_step)
    if min_step > 0.0:
        h_new = max(h_new, min_step)
    if math.isfinite(max_step) and max_step > 0.0:
        h_new = min(h_new, max_step)
    if remaining > 0.0:
        h_new = min(h_new, float(remaining))
    return h_new


def _dopri5_fixed_step(
    rhs: Callable[[float, np.ndarray], np.ndarray],
    time_value: float,
    state: np.ndarray,
    step_size: float,
) -> tuple[np.ndarray, int]:
    y_curr = np.asarray(state, dtype=np.float64)
    h = float(step_size)

    k1 = np.asarray(rhs(float(time_value), y_curr), dtype=np.float64)
    k2 = np.asarray(rhs(float(time_value) + h / 5.0, y_curr + h * (1.0 / 5.0) * k1), dtype=np.float64)
    k3 = np.asarray(
        rhs(
            float(time_value) + 3.0 * h / 10.0,
            y_curr + h * ((3.0 / 40.0) * k1 + (9.0 / 40.0) * k2),
        ),
        dtype=np.float64,
    )
    k4 = np.asarray(
        rhs(
            float(time_value) + 4.0 * h / 5.0,
            y_curr + h * ((44.0 / 45.0) * k1 + (-56.0 / 15.0) * k2 + (32.0 / 9.0) * k3),
        ),
        dtype=np.float64,
    )
    k5 = np.asarray(
        rhs(
            float(time_value) + 8.0 * h / 9.0,
            y_curr
            + h
            * (
                (19372.0 / 6561.0) * k1
                + (-25360.0 / 2187.0) * k2
                + (64448.0 / 6561.0) * k3
                + (-212.0 / 729.0) * k4
            ),
        ),
        dtype=np.float64,
    )
    k6 = np.asarray(
        rhs(
            float(time_value) + h,
            y_curr
            + h
            * (
                (9017.0 / 3168.0) * k1
                + (-355.0 / 33.0) * k2
                + (46732.0 / 5247.0) * k3
                + (49.0 / 176.0) * k4
                + (-5103.0 / 18656.0) * k5
            ),
        ),
        dtype=np.float64,
    )

    y_next = y_curr + h * (
        (35.0 / 384.0) * k1
        + (500.0 / 1113.0) * k3
        + (125.0 / 192.0) * k4
        + (-2187.0 / 6784.0) * k5
        + (11.0 / 84.0) * k6
    )
    return np.ascontiguousarray(y_next, dtype=np.float64), 6


def _dopri5_integrate_substeps(
    rhs: Callable[[float, np.ndarray], np.ndarray],
    *,
    time_value: float,
    state: np.ndarray,
    step_size: float,
    n_substeps: int,
) -> tuple[np.ndarray, int]:
    state_curr = np.asarray(state, dtype=np.float64).copy()
    sub_h = float(step_size) / float(n_substeps)
    n_rhs_eval = 0

    for step_index in range(int(n_substeps)):
        state_curr, step_eval = _dopri5_fixed_step(
            rhs,
            float(time_value) + float(step_index) * sub_h,
            state_curr,
            sub_h,
        )
        n_rhs_eval += step_eval
    return state_curr, n_rhs_eval


def _extrapolated_explicit_step(
    rhs: Callable[[float, np.ndarray], np.ndarray],
    *,
    time_value: float,
    state: np.ndarray,
    step_size: float,
    levels: int,
) -> tuple[np.ndarray, np.ndarray, int]:
    table: list[list[np.ndarray]] = []
    n_rhs_eval = 0

    for level in range(int(levels)):
        raw_state, step_eval = _dopri5_integrate_substeps(
            rhs,
            time_value=float(time_value),
            state=state,
            step_size=float(step_size),
            n_substeps=1 << level,
        )
        n_rhs_eval += step_eval
        row = [raw_state]
        for col in range(1, level + 1):
            denominator = (2.0 ** (5 + col - 1)) - 1.0
            row.append(row[col - 1] + (row[col - 1] - table[level - 1][col - 1]) / denominator)
        table.append(row)

    candidate = np.asarray(table[-1][-1], dtype=np.float64)
    embedded = np.asarray(table[-1][-2] if levels > 1 else table[-1][0], dtype=np.float64)
    return candidate, candidate - embedded, n_rhs_eval


def _fallback_high_order_explicit_formal_solve(
    *,
    system_definition: OdeSystemDefinition,
    initial_values: OdeInitialValueSpecification,
    rhs: Callable[..., Any],
    t_end: float,
    profile: OdeErrorControlProfile,
    t_eval: Sequence[float] | None,
    event_functions: Mapping[str, Callable[..., Any]] | Sequence[Callable[..., Any] | None] | None,
    solver_name: str,
    levels: int,
    order: int,
) -> OdeFormalSolveResult:
    parameters = _formal_parameters(system_definition)
    n_vars = system_definition.n_vars
    start_time = time.perf_counter()
    t0 = float(initial_values.t0)
    span = float(t_end) - t0
    y_curr = np.asarray(initial_values.y0, dtype=np.float64).copy()
    t_curr = t0
    final_tol = 1.0e-12 * max(1.0, abs(float(t_end)))
    max_steps = max(int(profile.max_steps), 1)
    raw_status = "success"
    message = "Integration successful"
    n_rhs_eval = 0
    n_accepted = 0
    n_rejected = 0

    def _wrapped_rhs(time_value: float, state_value: np.ndarray) -> np.ndarray:
        values = _call_with_bound_parameters(
            rhs,
            float(time_value),
            np.asarray(state_value, dtype=float),
            parameters=parameters,
        )
        return _ensure_runtime_vector(values, n_vars, "rhs")

    if float(profile.initial_step) > 0.0:
        h = float(profile.initial_step)
    else:
        h = min(span / 32.0, 1.0e-2) if span > 0.0 else 1.0e-6
    if not math.isfinite(h) or h <= 0.0:
        raise RuntimeError("python explicit fallback could not determine a valid initial step")

    min_step = max(float(profile.min_step), 0.0)
    max_step = float(profile.max_step)
    if min_step > 0.0:
        h = max(h, min_step)
    if math.isfinite(max_step) and max_step > 0.0:
        h = min(h, max_step)
    h = min(h, span)
    if not math.isfinite(h) or h <= 0.0:
        raise RuntimeError("python explicit fallback could not determine a valid initial step")

    t_values = [t_curr]
    y_values = [y_curr.copy()]

    while t_curr < float(t_end) - final_tol:
        if n_accepted + n_rejected >= max_steps:
            raw_status = "max_steps"
            message = "python explicit fallback reached the configured step limit"
            break

        remaining = float(t_end) - t_curr
        if remaining <= final_tol:
            break
        if h > remaining:
            h = remaining
        if min_step > 0.0 and h < min_step:
            h = min_step
        if math.isfinite(max_step) and max_step > 0.0 and h > max_step:
            h = max_step
        if h > remaining:
            h = remaining
        if not math.isfinite(h) or h <= 0.0:
            raw_status = "diverged"
            message = "python explicit fallback produced an invalid step size"
            break

        y_next, err_est, step_eval = _extrapolated_explicit_step(
            _wrapped_rhs,
            time_value=t_curr,
            state=y_curr,
            step_size=h,
            levels=levels,
        )
        n_rhs_eval += step_eval

        err_norm = _weighted_explicit_error_norm(
            y_curr,
            y_next,
            err_est,
            rtol=profile.rtol,
            atol=profile.atol,
        )

        if err_norm <= 1.0:
            t_curr += h
            if abs(float(t_end) - t_curr) <= final_tol:
                t_curr = float(t_end)
            y_curr = y_next
            t_values.append(t_curr)
            y_values.append(y_curr.copy())
            n_accepted += 1
            h = _suggest_explicit_step(
                profile,
                h_current=h,
                err_norm=err_norm,
                order=order,
                accepted=True,
                remaining=float(t_end) - t_curr,
            )
        else:
            n_rejected += 1
            h = _suggest_explicit_step(
                profile,
                h_current=h,
                err_norm=err_norm,
                order=order,
                accepted=False,
                remaining=remaining,
            )
            if min_step > 0.0 and h <= min_step * (1.0 + 1.0e-12):
                raw_status = "diverged"
                message = "python explicit fallback reached the minimum step size"
                break

    t_values_array = np.asarray(t_values, dtype=float).reshape(-1)
    y_rows = _runtime_solution_rows(np.asarray(y_values, dtype=float), n_vars)
    stats = OdeRuntimeStats(
        n_rhs_eval=n_rhs_eval,
        n_jac_eval=0,
        n_lu_decomp=0,
        n_accepted=n_accepted,
        n_rejected=n_rejected,
        n_event_detect=0,
        n_newton_iter=0,
        wall_time_ms=(time.perf_counter() - start_time) * 1000.0,
        peak_memory_bytes=int(t_values_array.size * 8 + y_rows.size * 8),
    )
    return _finalize_fallback_formal_result(
        system_definition=system_definition,
        initial_values=initial_values,
        profile=profile,
        solver_name=solver_name,
        t_values=t_values_array,
        y_rows=y_rows,
        raw_status=raw_status,
        message=message,
        stats=stats,
        event_functions=event_functions,
        t_eval=t_eval,
    )


def _runtime_event_is_zero(value: float) -> bool:
    return abs(float(value)) <= 1.0e-12


def _runtime_event_cross_direction(g_prev: float, g_curr: float) -> int:
    if float(g_curr) > float(g_prev):
        return 1
    if float(g_curr) < float(g_prev):
        return -1
    return 0


def _runtime_interpolate_state(
    t_prev: float,
    y_prev: np.ndarray,
    t_curr: float,
    y_curr: np.ndarray,
    t_value: float,
) -> np.ndarray:
    if math.isclose(float(t_prev), float(t_curr), rel_tol=0.0, abs_tol=0.0):
        return np.asarray(y_curr, dtype=np.float64).copy()
    alpha = (float(t_value) - float(t_prev)) / (float(t_curr) - float(t_prev))
    return np.asarray(y_prev, dtype=np.float64) + alpha * (
        np.asarray(y_curr, dtype=np.float64) - np.asarray(y_prev, dtype=np.float64)
    )


def _evaluate_runtime_event_scalar(
    event_fn: Callable[..., Any],
    time_value: float,
    state: np.ndarray,
    *,
    parameters: Mapping[str, float],
    rule_name: str,
) -> float:
    value = _call_with_bound_parameters(
        event_fn,
        float(time_value),
        np.asarray(state, dtype=float),
        parameters=parameters,
    )
    array_value = np.asarray(value, dtype=float)
    if array_value.ndim == 0:
        scalar = float(array_value)
    else:
        flat = array_value.reshape(-1)
        if flat.size != 1:
            raise ValueError(
                f"event function {rule_name!r} must return a scalar value, got shape {array_value.shape}"
            )
        scalar = float(flat[0])
    if not np.isfinite(scalar):
        raise ValueError(f"event function {rule_name!r} returned a non-finite value")
    return scalar


def _locate_runtime_event_root(
    event_fn: Callable[..., Any],
    *,
    t_prev: float,
    y_prev: np.ndarray,
    g_prev: float,
    t_curr: float,
    y_curr: np.ndarray,
    g_curr: float,
    parameters: Mapping[str, float],
    rule_name: str,
) -> tuple[float, np.ndarray]:
    left_time = float(t_prev)
    right_time = float(t_curr)
    left_state = np.asarray(y_prev, dtype=np.float64).copy()
    right_state = np.asarray(y_curr, dtype=np.float64).copy()
    left_value = float(g_prev)
    right_value = float(g_curr)
    time_tol = 1.0e-12 * max(1.0, abs(left_time), abs(right_time))

    if _runtime_event_is_zero(left_value):
        return left_time, left_state
    if _runtime_event_is_zero(right_value):
        return right_time, right_state
    if left_value * right_value > 0.0:
        midpoint = 0.5 * (left_time + right_time)
        return midpoint, _runtime_interpolate_state(
            left_time,
            left_state,
            right_time,
            right_state,
            midpoint,
        )

    best_time = left_time if abs(left_value) <= abs(right_value) else right_time
    best_state = left_state.copy() if abs(left_value) <= abs(right_value) else right_state.copy()
    best_value = left_value if abs(left_value) <= abs(right_value) else right_value

    for _ in range(64):
        if abs(right_time - left_time) <= time_tol:
            break

        if right_value != left_value:
            candidate_time = right_time - right_value * (right_time - left_time) / (
                right_value - left_value
            )
        else:
            candidate_time = 0.5 * (left_time + right_time)

        if not (left_time < candidate_time < right_time):
            candidate_time = 0.5 * (left_time + right_time)

        candidate_state = _runtime_interpolate_state(
            left_time,
            left_state,
            right_time,
            right_state,
            candidate_time,
        )
        candidate_value = _evaluate_runtime_event_scalar(
            event_fn,
            candidate_time,
            candidate_state,
            parameters=parameters,
            rule_name=rule_name,
        )

        if abs(candidate_value) < abs(best_value):
            best_time = candidate_time
            best_state = candidate_state.copy()
            best_value = candidate_value

        if _runtime_event_is_zero(candidate_value):
            return candidate_time, candidate_state

        if left_value * candidate_value <= 0.0:
            right_time = candidate_time
            right_state = candidate_state
            right_value = candidate_value
        else:
            left_time = candidate_time
            left_state = candidate_state
            left_value = candidate_value

    return best_time, best_state


def _with_runtime_stats(
    stats: OdeRuntimeStats,
    *,
    n_accepted: int | None = None,
    n_event_detect: int | None = None,
) -> OdeRuntimeStats:
    return OdeRuntimeStats(
        n_rhs_eval=stats.n_rhs_eval,
        n_jac_eval=stats.n_jac_eval,
        n_lu_decomp=stats.n_lu_decomp,
        n_accepted=stats.n_accepted if n_accepted is None else int(n_accepted),
        n_rejected=stats.n_rejected,
        n_event_detect=stats.n_event_detect if n_event_detect is None else int(n_event_detect),
        n_newton_iter=stats.n_newton_iter,
        wall_time_ms=stats.wall_time_ms,
        peak_memory_bytes=stats.peak_memory_bytes,
    )


def _fallback_detect_formal_events(
    *,
    system_definition: OdeSystemDefinition,
    event_functions: Mapping[str, Callable[..., Any]] | Sequence[Callable[..., Any] | None] | None,
    parameters: Mapping[str, float],
    t_values: np.ndarray,
    y_rows: np.ndarray,
) -> tuple[np.ndarray, np.ndarray, tuple[OdeRuntimeEventRecord, ...], str | None, str | None, int]:
    contracts = tuple(system_definition.event_rule_contracts)
    if not any(item.enabled for item in contracts):
        return (
            np.asarray(t_values, dtype=np.float64).reshape(-1),
            np.asarray(y_rows, dtype=np.float64),
            (),
            None,
            None,
            0,
        )

    resolved_events = _resolve_formal_event_functions(system_definition, event_functions)
    time_grid = np.asarray(t_values, dtype=np.float64).reshape(-1)
    states = np.asarray(y_rows, dtype=np.float64)
    if time_grid.size <= 1:
        return time_grid, states, (), None, None, 0

    previous_values: list[float | None] = []
    for contract, callback in zip(contracts, resolved_events):
        if callback is None or not contract.enabled:
            previous_values.append(None)
            continue
        previous_values.append(
            _evaluate_runtime_event_scalar(
                callback,
                float(time_grid[0]),
                states[0],
                parameters=parameters,
                rule_name=contract.rule_name,
            )
        )

    event_records: list[OdeRuntimeEventRecord] = []
    steps_checked = 0

    for step_index in range(1, time_grid.size):
        t_prev = float(time_grid[step_index - 1])
        t_curr = float(time_grid[step_index])
        y_prev = np.asarray(states[step_index - 1], dtype=np.float64)
        y_curr = np.asarray(states[step_index], dtype=np.float64)
        steps_checked += 1

        segment_records: list[OdeRuntimeEventRecord] = []
        terminal_time: float | None = None

        for event_index, (contract, callback) in enumerate(zip(contracts, resolved_events)):
            g_prev = previous_values[event_index]
            if callback is None or g_prev is None or not contract.enabled:
                continue

            g_curr = _evaluate_runtime_event_scalar(
                callback,
                t_curr,
                y_curr,
                parameters=parameters,
                rule_name=contract.rule_name,
            )
            previous_values[event_index] = g_curr

            if _runtime_event_is_zero(g_prev) and _runtime_event_is_zero(g_curr):
                continue

            direction_filter = _event_direction_code(contract.direction)
            cross_direction = 0
            event_time: float | None = None
            event_state: np.ndarray | None = None

            if _runtime_event_is_zero(g_curr):
                cross_direction = _runtime_event_cross_direction(g_prev, g_curr)
                if cross_direction == 0 or direction_filter == 0 or direction_filter == cross_direction:
                    event_time = t_curr
                    event_state = y_curr.copy()
            elif _runtime_event_is_zero(g_prev) or g_prev * g_curr > 0.0:
                continue
            else:
                cross_direction = _runtime_event_cross_direction(g_prev, g_curr)
                if direction_filter != 0 and direction_filter != cross_direction:
                    continue
                event_time, event_state = _locate_runtime_event_root(
                    callback,
                    t_prev=t_prev,
                    y_prev=y_prev,
                    g_prev=g_prev,
                    t_curr=t_curr,
                    y_curr=y_curr,
                    g_curr=g_curr,
                    parameters=parameters,
                    rule_name=contract.rule_name,
                )

            if event_time is None or event_state is None:
                continue

            segment_records.append(
                OdeRuntimeEventRecord(
                    rule_name=contract.rule_name,
                    event_index=event_index,
                    t_event=float(event_time),
                    state_snapshot=tuple(float(item) for item in np.asarray(event_state, dtype=np.float64)),
                    direction=_event_crossing_label(cross_direction),
                    terminal=bool(contract.terminal),
                    source_tag=contract.source_tag,
                    bracket_start_time=t_prev,
                    bracket_end_time=t_curr,
                    location_method=(
                        "sample_hit" if _runtime_event_is_zero(g_curr) else "brent_root"
                    ),
                )
            )
            if contract.terminal and (terminal_time is None or float(event_time) < terminal_time):
                terminal_time = float(event_time)

        if terminal_time is None:
            event_records.extend(
                sorted(segment_records, key=lambda item: (float(item.t_event), int(item.event_index)))
            )
            continue

        terminal_tol = 1.0e-9 * max(1.0, abs(terminal_time))
        event_records.extend(
            sorted(
                (
                    item
                    for item in segment_records
                    if float(item.t_event) <= terminal_time + terminal_tol
                ),
                key=lambda item: (float(item.t_event), int(item.event_index)),
            )
        )

        terminal_event = min(
            (item for item in event_records if item.terminal),
            key=lambda item: float(item.t_event),
        )
        prefix_count = int(np.searchsorted(time_grid, float(terminal_event.t_event) - terminal_tol, side="left"))
        terminal_state = np.asarray(terminal_event.state_snapshot, dtype=np.float64).reshape(1, -1)
        if prefix_count > 0:
            truncated_times = np.concatenate(
                (
                    time_grid[:prefix_count],
                    np.asarray([float(terminal_event.t_event)], dtype=np.float64),
                )
            )
            truncated_states = np.vstack((states[:prefix_count], terminal_state))
        else:
            truncated_times = np.asarray([float(terminal_event.t_event)], dtype=np.float64)
            truncated_states = terminal_state

        return (
            truncated_times,
            truncated_states,
            tuple(event_records),
            "event_terminal",
            "integration stopped by a terminal event",
            steps_checked,
        )

    return time_grid, states, tuple(event_records), None, None, steps_checked


def _apply_t_eval_to_fallback_solution(
    t_values: np.ndarray,
    y_rows: np.ndarray,
    t_eval: Sequence[float] | None,
    *,
    raw_status: str,
) -> tuple[np.ndarray, np.ndarray]:
    if t_eval is None:
        return t_values, y_rows

    requested_times = np.asarray(t_eval, dtype=float).reshape(-1)
    if requested_times.size == 0:
        return t_values, y_rows

    if raw_status != "event_terminal":
        interpolated = np.empty((requested_times.size, y_rows.shape[1]), dtype=np.float64)
        for index in range(y_rows.shape[1]):
            interpolated[:, index] = np.interp(requested_times, t_values, y_rows[:, index])
        return requested_times, interpolated

    t_first = float(t_values[0])
    t_last = float(t_values[-1])
    tolerance = 1.0e-9 * max(1.0, abs(t_first), abs(t_last))
    kept_times = requested_times[
        (requested_times >= t_first - tolerance) & (requested_times <= t_last + tolerance)
    ]
    kept_times = np.clip(kept_times, t_first, t_last)

    if kept_times.size > 0:
        interpolated = np.empty((kept_times.size, y_rows.shape[1]), dtype=np.float64)
        for index in range(y_rows.shape[1]):
            interpolated[:, index] = np.interp(kept_times, t_values, y_rows[:, index])
    else:
        interpolated = np.empty((0, y_rows.shape[1]), dtype=np.float64)

    if kept_times.size == 0 or abs(float(kept_times[-1]) - t_last) > tolerance:
        kept_times = np.concatenate((kept_times, np.asarray([t_last], dtype=np.float64)))
        interpolated = np.vstack((interpolated, y_rows[-1].reshape(1, -1)))

    return kept_times, interpolated


def _finalize_fallback_formal_result(
    *,
    system_definition: OdeSystemDefinition,
    initial_values: OdeInitialValueSpecification,
    profile: OdeErrorControlProfile,
    solver_name: str,
    t_values: np.ndarray,
    y_rows: np.ndarray,
    raw_status: str,
    message: str,
    stats: OdeRuntimeStats,
    event_functions: Mapping[str, Callable[..., Any]] | Sequence[Callable[..., Any] | None] | None,
    t_eval: Sequence[float] | None,
) -> OdeFormalSolveResult:
    parameters = _formal_parameters(system_definition)
    event_time_grid, event_states, events, status_override, message_override, steps_checked = (
        _fallback_detect_formal_events(
            system_definition=system_definition,
            event_functions=event_functions,
            parameters=parameters,
            t_values=t_values,
            y_rows=y_rows,
        )
    )
    if steps_checked > 0:
        stats = _with_runtime_stats(stats, n_event_detect=steps_checked)
    if status_override is not None:
        raw_status = status_override
        message = message_override or message
        stats = _with_runtime_stats(stats, n_accepted=max(len(event_time_grid) - 1, 0))

    sampled_times, sampled_states = _apply_t_eval_to_fallback_solution(
        np.asarray(event_time_grid, dtype=np.float64).reshape(-1),
        np.asarray(event_states, dtype=np.float64),
        t_eval,
        raw_status=str(raw_status),
    )
    return _build_formal_solve_result(
        system_definition=system_definition,
        initial_values=initial_values,
        profile=profile,
        solver_name=solver_name,
        backend="python",
        native_backend_used=False,
        t_values=sampled_times,
        y_rows=sampled_states,
        raw_status=raw_status,
        message=message,
        stats=stats,
        events=events,
    )


def _fallback_implicit_formal_solve(
    *,
    system_definition: OdeSystemDefinition,
    initial_values: OdeInitialValueSpecification,
    rhs: Callable[..., Any],
    t_end: float,
    profile: OdeErrorControlProfile,
    t_eval: Sequence[float] | None,
    event_functions: Mapping[str, Callable[..., Any]] | Sequence[Callable[..., Any] | None] | None,
    jacobian: Callable[..., Any] | None,
    mass_matrix: Callable[..., Any] | None,
) -> OdeFormalSolveResult:
    parameters = _formal_parameters(system_definition)
    n_vars = system_definition.n_vars
    gamma = 0.29289321881345247560
    a21 = 1.0 - gamma
    step_safety = 0.9
    step_fac_min = 0.2
    step_fac_max = 5.0
    max_newton = 10
    newton_tol = 1.0e-8
    final_tol = 1.0e-12 * max(1.0, abs(float(t_end)))

    n_rhs_eval = 0
    n_jac_eval = 0
    n_lu_decomp = 0
    n_newton_iter = 0
    accepted_steps = 0
    rejected_steps = 0
    start_time = time.perf_counter()

    def _wrapped_rhs(time_value: float, state: np.ndarray) -> np.ndarray:
        nonlocal n_rhs_eval
        values = _call_with_bound_parameters(
            rhs,
            time_value,
            np.asarray(state, dtype=float),
            parameters=parameters,
        )
        n_rhs_eval += 1
        return _ensure_runtime_vector(values, n_vars, "rhs")

    def _evaluate_mass_matrix(time_value: float) -> np.ndarray:
        if mass_matrix is None:
            return np.eye(n_vars, dtype=np.float64)
        values = _call_with_bound_parameters(
            mass_matrix,
            time_value,
            parameters=parameters,
        )
        return _ensure_runtime_matrix(values, n_vars, "mass_matrix")

    def _evaluate_jacobian(
        time_value: float,
        state: np.ndarray,
        rhs_base: np.ndarray | None = None,
    ) -> np.ndarray:
        nonlocal n_jac_eval
        state = np.asarray(state, dtype=np.float64)
        if jacobian is not None:
            values = _call_with_bound_parameters(
                jacobian,
                time_value,
                state,
                parameters=parameters,
            )
            n_jac_eval += 1
            return _ensure_runtime_matrix(values, n_vars, "jacobian")

        if rhs_base is None:
            rhs_base = _wrapped_rhs(time_value, state)
        jac = np.empty((n_vars, n_vars), dtype=np.float64)
        base_state = state.copy()
        for column in range(n_vars):
            eps = np.sqrt(np.finfo(np.float64).eps) * max(1.0, abs(base_state[column]))
            if eps <= 0.0:
                eps = np.sqrt(np.finfo(np.float64).eps)
            trial_state = base_state.copy()
            trial_state[column] += eps
            rhs_trial = _wrapped_rhs(time_value, trial_state)
            jac[:, column] = (rhs_trial - rhs_base) / eps
        n_jac_eval += 1
        return jac

    def _weighted_error_norm(
        y_curr: np.ndarray,
        y_next: np.ndarray,
        err: np.ndarray,
    ) -> float:
        scale = float(profile.atol) + float(profile.rtol) * np.maximum(
            np.abs(y_curr),
            np.abs(y_next),
        )
        scale = np.maximum(scale, 1.0)
        ratio = np.abs(err) / scale
        if not np.all(np.isfinite(ratio)):
            return float("inf")
        return float(np.sqrt(np.mean(ratio * ratio)))

    def _suggest_step(
        h_current: float,
        err_norm: float,
        *,
        accepted: bool,
        remaining: float,
    ) -> float:
        if not np.isfinite(err_norm) or err_norm <= 0.0:
            factor = step_fac_max
        else:
            factor = step_safety * float(err_norm) ** (-0.5)
        factor = min(max(factor, step_fac_min), step_fac_max)
        if not accepted and factor > 1.0:
            factor = 1.0
        h_new = h_current * factor
        if not np.isfinite(h_new) or h_new <= 0.0:
            h_new = h_current * step_fac_min
        if float(profile.min_step) > 0.0:
            h_new = max(h_new, float(profile.min_step))
        if float(profile.max_step) > 0.0:
            h_new = min(h_new, float(profile.max_step))
        if remaining > 0.0:
            h_new = min(h_new, remaining)
        return float(h_new)

    def _solve_stage(
        *,
        t_stage: float,
        y_base: np.ndarray,
        gamma_h: float,
        k_guess: np.ndarray,
    ) -> np.ndarray:
        nonlocal n_lu_decomp, n_newton_iter
        k_stage = np.asarray(k_guess, dtype=np.float64).copy()
        for _ in range(max_newton):
            y_stage = y_base + gamma_h * k_stage
            rhs_stage = _wrapped_rhs(t_stage, y_stage)
            mass = _evaluate_mass_matrix(t_stage)
            jac = _evaluate_jacobian(t_stage, y_stage, rhs_base=rhs_stage)
            residual = mass @ k_stage - rhs_stage
            try:
                delta = np.linalg.solve(mass - gamma_h * jac, -residual)
            except np.linalg.LinAlgError as exc:
                raise RuntimeError(
                    "python implicit fallback encountered a singular stage system"
                ) from exc
            n_lu_decomp += 1
            n_newton_iter += 1
            k_stage = k_stage + delta
            delta_norm = float(np.linalg.norm(delta) / np.sqrt(float(n_vars)))
            stage_norm = max(float(np.linalg.norm(k_stage) / np.sqrt(float(n_vars))), 1.0)
            if delta_norm <= newton_tol * stage_norm:
                return k_stage
        raise RuntimeError("python implicit fallback failed to converge")

    t = float(initial_values.t0)
    y_curr = np.asarray(initial_values.y0, dtype=np.float64)
    span = max(float(t_end) - t, 1.0e-12)
    h = float(profile.initial_step) if float(profile.initial_step) > 0.0 else min(span / 32.0, 1.0e-2)
    if float(profile.min_step) > 0.0:
        h = max(h, float(profile.min_step))
    if float(profile.max_step) > 0.0:
        h = min(h, float(profile.max_step))
    if not np.isfinite(h) or h <= 0.0:
        raise RuntimeError("python implicit fallback could not determine a valid initial step")

    t_values = [t]
    y_values = [y_curr.copy()]
    raw_status: str = "success"
    message = "Integration successful"

    while t < float(t_end) - final_tol:
        if accepted_steps + rejected_steps >= int(profile.max_steps):
            raw_status = "max_steps"
            message = "integration stopped after reaching the configured step limit"
            break

        remaining = float(t_end) - t
        if remaining <= final_tol:
            break
        h = min(h, remaining)
        if float(profile.min_step) > 0.0:
            h = max(h, float(profile.min_step))
        if float(profile.max_step) > 0.0:
            h = min(h, float(profile.max_step))
        if h > remaining:
            h = remaining
        if not np.isfinite(h) or h <= 0.0:
            raw_status = "diverged"
            message = "python implicit fallback produced an invalid step size"
            break

        rhs0 = _wrapped_rhs(t, y_curr)
        if mass_matrix is None:
            k1_guess = rhs0.copy()
        else:
            try:
                k1_guess = np.linalg.solve(_evaluate_mass_matrix(t), rhs0)
            except np.linalg.LinAlgError as exc:
                raise RuntimeError(
                    "python implicit fallback encountered a singular mass matrix"
                ) from exc
            n_lu_decomp += 1

        try:
            k1 = _solve_stage(
                t_stage=t + gamma * h,
                y_base=y_curr,
                gamma_h=gamma * h,
                k_guess=k1_guess,
            )
            k2 = _solve_stage(
                t_stage=t + h,
                y_base=y_curr + h * a21 * k1,
                gamma_h=gamma * h,
                k_guess=k1.copy(),
            )
        except RuntimeError:
            rejected_steps += 1
            h = _suggest_step(h, float("inf"), accepted=False, remaining=remaining)
            if float(profile.min_step) > 0.0 and h <= float(profile.min_step) * (1.0 + 1.0e-12):
                raise
            continue

        y_next = y_curr + h * (a21 * k1 + gamma * k2)
        y_embedded = y_curr + h * k2
        err_norm = _weighted_error_norm(y_curr, y_next, y_next - y_embedded)

        if err_norm <= 1.0:
            t += h
            if abs(float(t_end) - t) <= final_tol:
                t = float(t_end)
            y_curr = y_next
            t_values.append(t)
            y_values.append(y_curr.copy())
            accepted_steps += 1
            h = _suggest_step(h, err_norm, accepted=True, remaining=float(t_end) - t)
        else:
            rejected_steps += 1
            h = _suggest_step(h, err_norm, accepted=False, remaining=remaining)
            if float(profile.min_step) > 0.0 and h <= float(profile.min_step) * (1.0 + 1.0e-12):
                raw_status = "diverged"
                message = "python implicit fallback reached the minimum step size"
                break

    t_values_array = np.asarray(t_values, dtype=np.float64)
    y_rows = np.asarray(y_values, dtype=np.float64)

    stats = OdeRuntimeStats(
        n_rhs_eval=n_rhs_eval,
        n_jac_eval=n_jac_eval,
        n_lu_decomp=n_lu_decomp,
        n_accepted=accepted_steps,
        n_rejected=rejected_steps,
        n_event_detect=0,
        n_newton_iter=n_newton_iter,
        wall_time_ms=(time.perf_counter() - start_time) * 1000.0,
        peak_memory_bytes=0,
    )
    return _finalize_fallback_formal_result(
        system_definition=system_definition,
        initial_values=initial_values,
        profile=profile,
        solver_name="sdirk",
        t_values=t_values_array,
        y_rows=y_rows,
        raw_status=raw_status,
        message=message,
        stats=stats,
        event_functions=event_functions,
        t_eval=t_eval,
    )


def _fallback_rosenbrock_formal_solve(
    *,
    system_definition: OdeSystemDefinition,
    initial_values: OdeInitialValueSpecification,
    rhs: Callable[..., Any],
    t_end: float,
    profile: OdeErrorControlProfile,
    t_eval: Sequence[float] | None,
    event_functions: Mapping[str, Callable[..., Any]] | Sequence[Callable[..., Any] | None] | None,
    jacobian: Callable[..., Any] | None,
) -> OdeFormalSolveResult:
    parameters = _formal_parameters(system_definition)
    n_vars = system_definition.n_vars
    d = 1.0 / (2.0 + np.sqrt(2.0))
    e32 = 6.0 + np.sqrt(2.0)
    step_safety = 0.9
    step_fac_min = 0.2
    step_fac_max = 5.0
    final_tol = 1.0e-12 * max(1.0, abs(float(t_end)))

    n_rhs_eval = 0
    n_jac_eval = 0
    n_lu_decomp = 0
    accepted_steps = 0
    rejected_steps = 0
    start_time = time.perf_counter()

    def _wrapped_rhs(time_value: float, state: np.ndarray) -> np.ndarray:
        nonlocal n_rhs_eval
        values = _call_with_bound_parameters(
            rhs,
            time_value,
            np.asarray(state, dtype=float),
            parameters=parameters,
        )
        n_rhs_eval += 1
        return _ensure_runtime_vector(values, n_vars, "rhs")

    def _evaluate_jacobian(
        time_value: float,
        state: np.ndarray,
        rhs_base: np.ndarray | None = None,
    ) -> np.ndarray:
        nonlocal n_jac_eval
        state = np.asarray(state, dtype=np.float64)
        if jacobian is not None:
            values = _call_with_bound_parameters(
                jacobian,
                time_value,
                state,
                parameters=parameters,
            )
            n_jac_eval += 1
            return _ensure_runtime_matrix(values, n_vars, "jacobian")

        if rhs_base is None:
            rhs_base = _wrapped_rhs(time_value, state)
        jac = np.empty((n_vars, n_vars), dtype=np.float64)
        base_state = state.copy()
        for column in range(n_vars):
            eps = np.sqrt(np.finfo(np.float64).eps) * max(1.0, abs(base_state[column]))
            if eps <= 0.0:
                eps = np.sqrt(np.finfo(np.float64).eps)
            trial_state = base_state.copy()
            trial_state[column] += eps
            rhs_trial = _wrapped_rhs(time_value, trial_state)
            jac[:, column] = (rhs_trial - rhs_base) / eps
        n_jac_eval += 1
        return jac

    def _evaluate_time_derivative(
        time_value: float,
        state: np.ndarray,
        rhs_base: np.ndarray | None = None,
    ) -> np.ndarray:
        if rhs_base is None:
            rhs_base = _wrapped_rhs(time_value, state)
        dt_eps = np.sqrt(np.finfo(np.float64).eps) * max(1.0, abs(float(time_value)))
        if dt_eps <= 0.0 or not np.isfinite(dt_eps):
            dt_eps = np.sqrt(np.finfo(np.float64).eps)
        rhs_time = _wrapped_rhs(float(time_value) + float(dt_eps), state)
        return (rhs_time - rhs_base) / float(dt_eps)

    def _weighted_error_norm(
        y_curr: np.ndarray,
        y_next: np.ndarray,
        err: np.ndarray,
    ) -> float:
        scale = float(profile.atol) + float(profile.rtol) * np.maximum(
            np.abs(y_curr),
            np.abs(y_next),
        )
        scale = np.where(scale > 0.0, scale, 1.0)
        ratio = np.abs(err) / scale
        if not np.all(np.isfinite(ratio)):
            return float("inf")
        return float(np.sqrt(np.mean(ratio * ratio)))

    def _suggest_step(
        h_current: float,
        err_norm: float,
        *,
        accepted: bool,
        remaining: float,
    ) -> float:
        if not np.isfinite(err_norm) or err_norm <= 0.0:
            factor = step_fac_max
        else:
            factor = step_safety * float(err_norm) ** (-1.0 / 3.0)
        factor = min(max(factor, step_fac_min), step_fac_max)
        if not accepted and factor > 1.0:
            factor = 1.0
        h_new = h_current * factor
        if not np.isfinite(h_new) or h_new <= 0.0:
            h_new = h_current * step_fac_min
        if float(profile.min_step) > 0.0:
            h_new = max(h_new, float(profile.min_step))
        if float(profile.max_step) > 0.0:
            h_new = min(h_new, float(profile.max_step))
        if remaining > 0.0:
            h_new = min(h_new, remaining)
        return float(h_new)

    t = float(initial_values.t0)
    y_curr = np.asarray(initial_values.y0, dtype=np.float64)
    span = max(float(t_end) - t, 1.0e-12)
    h = float(profile.initial_step) if float(profile.initial_step) > 0.0 else min(span / 32.0, 1.0e-2)
    if float(profile.min_step) > 0.0:
        h = max(h, float(profile.min_step))
    if float(profile.max_step) > 0.0:
        h = min(h, float(profile.max_step))
    if not np.isfinite(h) or h <= 0.0:
        raise RuntimeError("python rosenbrock fallback could not determine a valid initial step")

    t_values = [t]
    y_values = [y_curr.copy()]
    raw_status: str = "success"
    message = "Integration successful"

    while t < float(t_end) - final_tol:
        if accepted_steps + rejected_steps >= int(profile.max_steps):
            raw_status = "max_steps"
            message = "integration stopped after reaching the configured step limit"
            break

        remaining = float(t_end) - t
        if remaining <= final_tol:
            break
        h = min(h, remaining)
        if float(profile.min_step) > 0.0:
            h = max(h, float(profile.min_step))
        if float(profile.max_step) > 0.0:
            h = min(h, float(profile.max_step))
        if h > remaining:
            h = remaining
        if not np.isfinite(h) or h <= 0.0:
            raw_status = "diverged"
            message = "python rosenbrock fallback produced an invalid step size"
            break

        rhs0 = _wrapped_rhs(t, y_curr)
        time_derivative = _evaluate_time_derivative(t, y_curr, rhs_base=rhs0)
        jac = _evaluate_jacobian(t, y_curr, rhs_base=rhs0)

        try:
            w_matrix = np.eye(n_vars, dtype=np.float64) - (h * d) * jac
            stage_rhs = rhs0 + (h * d) * time_derivative
            k1 = np.linalg.solve(w_matrix, stage_rhs)
            rhs_mid = _wrapped_rhs(t + 0.5 * h, y_curr + 0.5 * h * k1)
            k2 = np.linalg.solve(w_matrix, rhs_mid - k1) + k1
            rhs_end = _wrapped_rhs(t + h, y_curr + h * k2)
            k3 = np.linalg.solve(
                w_matrix,
                rhs_end
                - e32 * (k2 - rhs_mid)
                - 2.0 * (k1 - rhs0)
                + (h * d) * time_derivative,
            )
        except np.linalg.LinAlgError as exc:
            rejected_steps += 1
            h = _suggest_step(h, float("inf"), accepted=False, remaining=remaining)
            if float(profile.min_step) > 0.0 and h <= float(profile.min_step) * (1.0 + 1.0e-12):
                raise RuntimeError(
                    "python rosenbrock fallback encountered a singular stage matrix"
                ) from exc
            continue

        n_lu_decomp += 1

        y_next = y_curr + h * k2
        err_est = (h / 6.0) * (k1 - 2.0 * k2 + k3)
        err_norm = _weighted_error_norm(y_curr, y_next, err_est)

        if err_norm <= 1.0:
            t += h
            if abs(float(t_end) - t) <= final_tol:
                t = float(t_end)
            y_curr = y_next
            t_values.append(t)
            y_values.append(y_curr.copy())
            accepted_steps += 1
            h = _suggest_step(h, err_norm, accepted=True, remaining=float(t_end) - t)
        else:
            rejected_steps += 1
            h = _suggest_step(h, err_norm, accepted=False, remaining=remaining)
            if float(profile.min_step) > 0.0 and h <= float(profile.min_step) * (1.0 + 1.0e-12):
                raw_status = "diverged"
                message = "python rosenbrock fallback reached the minimum step size"
                break

    t_values_array = np.asarray(t_values, dtype=np.float64)
    y_rows = np.asarray(y_values, dtype=np.float64)

    stats = OdeRuntimeStats(
        n_rhs_eval=n_rhs_eval,
        n_jac_eval=n_jac_eval,
        n_lu_decomp=n_lu_decomp,
        n_accepted=accepted_steps,
        n_rejected=rejected_steps,
        n_event_detect=0,
        n_newton_iter=0,
        wall_time_ms=(time.perf_counter() - start_time) * 1000.0,
        peak_memory_bytes=0,
    )
    return _finalize_fallback_formal_result(
        system_definition=system_definition,
        initial_values=initial_values,
        profile=profile,
        solver_name="rosenbrock",
        t_values=t_values_array,
        y_rows=y_rows,
        raw_status=raw_status,
        message=message,
        stats=stats,
        event_functions=event_functions,
        t_eval=t_eval,
    )


def _fallback_formal_solve(
    *,
    system_definition: OdeSystemDefinition,
    initial_values: OdeInitialValueSpecification,
    rhs: Callable[..., Any],
    t_end: float,
    profile: OdeErrorControlProfile,
    t_eval: Sequence[float] | None,
    event_functions: Mapping[str, Callable[..., Any]] | Sequence[Callable[..., Any] | None] | None,
    jacobian: Callable[..., Any] | None,
    mass_matrix: Callable[..., Any] | None,
) -> OdeFormalSolveResult:
    requires_implicit_runtime = _system_requires_implicit_runtime(
        system_definition,
        mass_matrix_present=mass_matrix is not None,
    )
    if (
        _canonical_solver_name(profile.solver_name) == "rosenbrock"
        and mass_matrix is None
        and not _system_requires_mass_preserving_runtime(
            system_definition,
            mass_matrix_present=False,
        )
    ):
        return _fallback_rosenbrock_formal_solve(
            system_definition=system_definition,
            initial_values=initial_values,
            rhs=rhs,
            t_end=t_end,
            profile=profile,
            t_eval=t_eval,
            event_functions=event_functions,
            jacobian=jacobian,
        )
    if requires_implicit_runtime or jacobian is not None or mass_matrix is not None:
        return _fallback_implicit_formal_solve(
            system_definition=system_definition,
            initial_values=initial_values,
            rhs=rhs,
            t_end=t_end,
            profile=profile,
            t_eval=t_eval,
            event_functions=event_functions,
            jacobian=jacobian,
            mass_matrix=mass_matrix,
        )

    solver_key = _canonical_solver_name(profile.solver_name)
    if solver_key in {"dopri853", "verner65"}:
        return _fallback_high_order_explicit_formal_solve(
            system_definition=system_definition,
            initial_values=initial_values,
            rhs=rhs,
            t_end=t_end,
            profile=profile,
            t_eval=t_eval,
            event_functions=event_functions,
            solver_name=solver_key,
            levels=4 if solver_key == "dopri853" else 2,
            order=8 if solver_key == "dopri853" else 6,
        )

    parameters = _formal_parameters(system_definition)
    n_vars = system_definition.n_vars

    def _wrapped_rhs(time: float, state: np.ndarray) -> np.ndarray:
        values = _call_with_bound_parameters(rhs, time, np.asarray(state, dtype=float), parameters=parameters)
        return _ensure_runtime_vector(values, n_vars, "rhs")

    method_name = _fallback_method_name(profile)
    solve_kwargs: dict[str, Any] = {}
    if profile.initial_step > 0.0:
        solve_kwargs["h"] = profile.initial_step

    t_values, y_values = _solve_ivp_hala(
        _wrapped_rhs,
        (float(initial_values.t0), float(t_end)),
        tuple(float(value) for value in initial_values.y0),
        method=method_name,
        rtol=profile.rtol,
        atol=profile.atol,
        **solve_kwargs,
    )
    t_values = np.asarray(t_values, dtype=float).reshape(-1)
    y_rows = _runtime_solution_rows(y_values, n_vars)
    stats = OdeRuntimeStats(
        n_rhs_eval=0,
        n_jac_eval=0,
        n_lu_decomp=0,
        n_accepted=max(len(t_values) - 1, 0),
        n_rejected=0,
        n_event_detect=0,
        n_newton_iter=0,
        wall_time_ms=0.0,
        peak_memory_bytes=0,
    )
    return _finalize_fallback_formal_result(
        system_definition=system_definition,
        initial_values=initial_values,
        profile=profile,
        solver_name=method_name.lower(),
        t_values=t_values,
        y_rows=y_rows,
        raw_status="success",
        message="Integration successful",
        stats=stats,
        event_functions=event_functions,
        t_eval=t_eval,
    )


def _native_formal_solve(
    *,
    system_definition: OdeSystemDefinition,
    initial_values: OdeInitialValueSpecification,
    rhs: Callable[..., Any],
    t_end: float,
    profile: OdeErrorControlProfile,
    t_eval: Sequence[float] | None,
    event_functions: Mapping[str, Callable[..., Any]] | Sequence[Callable[..., Any] | None] | None,
    jacobian: Callable[..., Any] | None,
    mass_matrix: Callable[..., Any] | None,
) -> OdeFormalSolveResult:
    execution_candidates = _native_execution_solver_candidates(
        profile,
        system_definition=system_definition,
        jacobian_present=jacobian is not None,
        mass_matrix_present=mass_matrix is not None,
    )
    last_retryable: BaseException | None = None

    for index, execution_solver_name in enumerate(execution_candidates):
        try:
            return _native_formal_solve_with_solver(
                system_definition=system_definition,
                initial_values=initial_values,
                rhs=rhs,
                t_end=t_end,
                profile=profile,
                execution_solver_name=execution_solver_name,
                t_eval=t_eval,
                event_functions=event_functions,
                jacobian=jacobian,
                mass_matrix=mass_matrix,
            )
        except Exception as exc:
            if (
                index + 1 >= len(execution_candidates)
                or not _is_retryable_native_runtime_error(exc)
            ):
                raise
            last_retryable = exc

    raise RuntimeError(
        "native ODE runtime exhausted compatible solver fallbacks"
    ) from last_retryable


def _native_formal_solve_with_solver(
    *,
    system_definition: OdeSystemDefinition,
    initial_values: OdeInitialValueSpecification,
    rhs: Callable[..., Any],
    t_end: float,
    profile: OdeErrorControlProfile,
    execution_solver_name: str,
    t_eval: Sequence[float] | None,
    event_functions: Mapping[str, Callable[..., Any]] | Sequence[Callable[..., Any] | None] | None,
    jacobian: Callable[..., Any] | None,
    mass_matrix: Callable[..., Any] | None,
) -> OdeFormalSolveResult:
    lib = _get_native_ode_formal_runtime_lib()
    if lib is None:
        raise RuntimeError("native ODE system runtime is not available")

    parameters = _formal_parameters(system_definition)
    n_vars = system_definition.n_vars
    callback_failures: list[BaseException] = []

    def _record_callback_failure(exc: BaseException) -> None:
        if not callback_failures:
            callback_failures.append(exc)

    @_HalaOdeRhsFunc
    def _rhs_cb(time, y_ptr, dydt_ptr, n, _ctx):
        try:
            state = np.ctypeslib.as_array(y_ptr, shape=(int(n),)).copy()
            values = _call_with_bound_parameters(rhs, float(time), state, parameters=parameters)
            vector = _ensure_runtime_vector(values, int(n), "rhs")
            np.ctypeslib.as_array(dydt_ptr, shape=(int(n),))[:] = vector
        except Exception as exc:  # pragma: no cover - native callback boundary
            _record_callback_failure(exc)
            np.ctypeslib.as_array(dydt_ptr, shape=(int(n),))[:] = 0.0

    jac_cb = None
    if jacobian is not None:
        @_HalaOdeJacFunc
        def _jac_cb(time, y_ptr, jac_ptr, n, _ctx):
            try:
                state = np.ctypeslib.as_array(y_ptr, shape=(int(n),)).copy()
                values = _call_with_bound_parameters(jacobian, float(time), state, parameters=parameters)
                matrix = _ensure_runtime_matrix(values, int(n), "jacobian")
                np.ctypeslib.as_array(jac_ptr, shape=(int(n) * int(n),))[:] = matrix.reshape(-1)
            except Exception as exc:  # pragma: no cover - native callback boundary
                _record_callback_failure(exc)
                np.ctypeslib.as_array(jac_ptr, shape=(int(n) * int(n),))[:] = 0.0

        jac_cb = _jac_cb

    mass_cb = None
    if mass_matrix is not None:
        @_HalaOdeMassFunc
        def _mass_cb(time, mass_ptr, n, _ctx):
            try:
                values = _call_with_bound_parameters(mass_matrix, float(time), parameters=parameters)
                matrix = _ensure_runtime_matrix(values, int(n), "mass_matrix")
                np.ctypeslib.as_array(mass_ptr, shape=(int(n) * int(n),))[:] = matrix.reshape(-1)
            except Exception as exc:  # pragma: no cover - native callback boundary
                _record_callback_failure(exc)
                np.ctypeslib.as_array(mass_ptr, shape=(int(n) * int(n),))[:] = 0.0

        mass_cb = _mass_cb

    resolved_events = _resolve_formal_event_functions(system_definition, event_functions)
    event_callbacks = []
    for contract, callback in zip(system_definition.event_rule_contracts, resolved_events):
        if callback is None or not contract.enabled:
            @_HalaOdeEventFunc
            def _disabled_event(_time, _y_ptr, _n, _ctx):
                return 1.0

            event_callbacks.append(_disabled_event)
            continue

        @_HalaOdeEventFunc
        def _event_cb(time, y_ptr, n, _ctx, callback=callback, rule_name=contract.rule_name):
            try:
                state = np.ctypeslib.as_array(y_ptr, shape=(int(n),)).copy()
                return _evaluate_runtime_event_scalar(
                    callback,
                    float(time),
                    state,
                    parameters=parameters,
                    rule_name=rule_name,
                )
            except Exception as exc:  # pragma: no cover - native callback boundary
                _record_callback_failure(exc)
                return 1.0

        event_callbacks.append(_event_cb)

    y0_array = np.ascontiguousarray(initial_values.y0, dtype=np.float64)
    param_array = None if not parameters else np.ascontiguousarray(
        [parameters[name] for name in system_definition.parameter_names],
        dtype=np.float64,
    )
    t_eval_array = None if t_eval is None else np.ascontiguousarray(t_eval, dtype=np.float64)
    event_array = None

    sys_handle = None
    ic_handle = None
    cfg_handle = None
    sol_handle = None
    try:
        sys_handle = lib.hala_ode_system_create(
            _ctypes.c_int64(n_vars),
            _rhs_cb,
            None,
        )
        if not sys_handle:
            raise RuntimeError("failed to allocate native ode system object")

        sys_handle.contents.type = _system_type_code(
            system_definition,
            has_mass=mass_cb is not None,
        )
        sys_handle.contents.name = system_definition.system_id.encode("utf-8")[: _HALA_MAX_NAME - 1]

        if param_array is not None:
            status = lib.hala_ode_system_set_params(
                sys_handle,
                param_array.ctypes.data_as(_c_double_p),
                _ctypes.c_int32(int(param_array.size)),
            )
            if status != 0:
                raise RuntimeError(f"failed to bind native ODE parameters (status={status})")

        if jac_cb is not None:
            status = lib.hala_ode_system_set_jacobian(sys_handle, jac_cb)
            if status != 0:
                raise RuntimeError(f"failed to bind native ODE jacobian (status={status})")

        if mass_cb is not None:
            status = lib.hala_ode_system_set_mass(sys_handle, mass_cb)
            if status != 0:
                raise RuntimeError(f"failed to bind native ODE mass matrix (status={status})")

        if event_callbacks:
            event_array_type = _HalaOdeEventFunc * len(event_callbacks)
            event_array = event_array_type(*event_callbacks)
            status = lib.hala_ode_system_set_events(
                sys_handle,
                event_array,
                _ctypes.c_int32(len(event_callbacks)),
            )
            if status != 0:
                raise RuntimeError(f"failed to bind native ODE event callbacks (status={status})")

        ic_handle = lib.hala_ode_ic_create(
            _ctypes.c_int64(n_vars),
            _ctypes.c_double(float(initial_values.t0)),
            y0_array.ctypes.data_as(_c_double_p),
        )
        if not ic_handle:
            raise RuntimeError("failed to allocate native ODE initial-value object")
        ic_handle.contents.is_consistent = bool(initial_values.consistent)
        ic_handle.contents.source_tag = initial_values.source_tag.encode("utf-8")[: _HALA_MAX_TAG - 1]

        solver_code = _NATIVE_ODE_SOLVER_CODES.get(execution_solver_name)
        if solver_code is None:
            raise ValueError(f"unsupported formal solver profile {profile.solver_name!r}")

        cfg_handle = lib.hala_ode_config_default(_ctypes.c_int32(solver_code))
        if not cfg_handle:
            raise RuntimeError("failed to allocate native ODE solver configuration")

        status = lib.hala_ode_config_set_tolerances(
            cfg_handle,
            _ctypes.c_double(float(profile.rtol)),
            _ctypes.c_double(float(profile.atol)),
        )
        if status != 0:
            raise RuntimeError(f"failed to set native ODE tolerances (status={status})")

        status = lib.hala_ode_config_set_step_limits(
            cfg_handle,
            _ctypes.c_double(float(profile.initial_step)),
            _ctypes.c_double(float(profile.min_step)),
            _ctypes.c_double(float(profile.max_step)),
        )
        if status != 0:
            raise RuntimeError(f"failed to set native ODE step limits (status={status})")

        cfg_handle.contents.max_steps = int(profile.max_steps)
        cfg_handle.contents.dense_output = bool(profile.dense_output)
        for index, contract in enumerate(system_definition.event_rule_contracts):
            cfg_handle.contents.event_terminal[index] = bool(contract.terminal and contract.enabled)
            cfg_handle.contents.event_direction[index] = (
                _event_direction_code(contract.direction) if contract.enabled else 0
            )

        if t_eval_array is not None:
            status = lib.hala_ode_config_set_output_times(
                cfg_handle,
                t_eval_array.ctypes.data_as(_c_double_p),
                _ctypes.c_int64(int(t_eval_array.size)),
            )
            if status != 0:
                raise RuntimeError(f"failed to set native ODE output times (status={status})")

        system_object = _HalaOdeSystemObject()
        status = lib.hala_ode_system_object_init(
            _ctypes.byref(system_object),
            sys_handle,
            cfg_handle,
        )
        if status != 0:
            raise RuntimeError(f"native ODE system object validation failed (status={status})")

        sol_handle = lib.hala_ode_solve(
            sys_handle,
            ic_handle,
            cfg_handle,
            _ctypes.c_double(float(t_end)),
        )
        if not sol_handle:
            raise RuntimeError("native ODE solve returned a null solution handle")

        if callback_failures:
            raise RuntimeError("python callback failed during native ODE solve") from callback_failures[0]

        t_values = np.asarray(
            _hala_array_to_numpy(sol_handle.contents.trajectory.t_data),
            dtype=float,
        ).reshape(-1)
        y_rows = _runtime_solution_rows(
            _hala_array_to_numpy(sol_handle.contents.trajectory.y_data),
            n_vars,
        )
        stats = OdeRuntimeStats(
            n_rhs_eval=int(sol_handle.contents.stats.n_rhs_eval),
            n_jac_eval=int(sol_handle.contents.stats.n_jac_eval),
            n_lu_decomp=int(sol_handle.contents.stats.n_lu_decomp),
            n_accepted=int(sol_handle.contents.stats.n_accepted),
            n_rejected=int(sol_handle.contents.stats.n_rejected),
            n_event_detect=int(sol_handle.contents.stats.n_event_detect),
            n_newton_iter=int(sol_handle.contents.stats.n_newton_iter),
            wall_time_ms=float(sol_handle.contents.stats.wall_time_ms),
            peak_memory_bytes=int(sol_handle.contents.stats.peak_memory_bytes),
        )

        event_records = []
        if int(sol_handle.contents.n_events_found) > 0 and bool(sol_handle.contents.events):
            rule_names = tuple(system_definition.event_rule_names)
            rule_contracts = tuple(system_definition.event_rule_contracts)
            for record_index in range(int(sol_handle.contents.n_events_found)):
                native_record = sol_handle.contents.events[record_index]
                state_snapshot = np.empty(n_vars, dtype=np.float64)
                interp_status = lib.hala_ode_solution_interpolate(
                    sol_handle,
                    _ctypes.c_double(float(native_record.t_event)),
                    state_snapshot.ctypes.data_as(_c_double_p),
                    _ctypes.c_int64(n_vars),
                )
                if interp_status != 0:
                    captured_n_vars = int(native_record.captured_n_vars)
                    if captured_n_vars <= 0:
                        captured_n_vars = len(native_record.y_event)
                    snap_dim = min(n_vars, captured_n_vars, len(native_record.y_event))
                    state_snapshot = np.asarray(
                        [native_record.y_event[item] for item in range(snap_dim)],
                        dtype=np.float64,
                    )
                event_idx = int(native_record.event_idx)
                rule_name = (
                    rule_names[event_idx]
                    if 0 <= event_idx < len(rule_names)
                    else f"event_{event_idx}"
                )
                source_tag = (
                    rule_contracts[event_idx].source_tag
                    if 0 <= event_idx < len(rule_contracts)
                    else ""
                )
                event_records.append(
                    OdeRuntimeEventRecord(
                        rule_name=rule_name,
                        event_index=event_idx,
                        t_event=float(native_record.t_event),
                        state_snapshot=tuple(float(item) for item in state_snapshot),
                        direction=_event_crossing_label(int(native_record.direction)),
                        terminal=bool(native_record.is_terminal),
                        source_tag=source_tag,
                        bracket_start_time=float(native_record.bracket_t_left),
                        bracket_end_time=float(native_record.bracket_t_right),
                        location_method=_native_event_locate_method_label(
                            int(native_record.locate_method)
                        ),
                    )
                )

        raw_status = int(sol_handle.contents.status)
        solver_name = _native_runtime_solver_name(
            _decode_c_buffer(system_object.stepper_name) or execution_solver_name,
            system_definition=system_definition,
            jacobian_present=jacobian is not None,
            mass_matrix_present=mass_matrix is not None,
        )
        return _build_formal_solve_result(
            system_definition=system_definition,
            initial_values=initial_values,
            profile=profile,
            solver_name=solver_name,
            backend="native",
            native_backend_used=True,
            t_values=t_values,
            y_rows=y_rows,
            raw_status=raw_status,
            message=_decode_c_buffer(sol_handle.contents.message),
            stats=stats,
            events=tuple(event_records),
        )
    finally:
        if sol_handle:
            lib.hala_ode_solution_destroy(sol_handle)
        if cfg_handle:
            lib.hala_ode_config_destroy(cfg_handle)
        if ic_handle:
            lib.hala_ode_ic_destroy(ic_handle)
        if sys_handle:
            lib.hala_ode_system_destroy(sys_handle)


def hala_ode_solve_formal_ivp(
    system_definition: OdeSystemDefinition,
    initial_values: OdeInitialValueSpecification,
    rhs: Callable[..., Any],
    t_end: float,
    *,
    error_control_profile: OdeErrorControlProfile | None = None,
    t_eval: Sequence[float] | None = None,
    event_functions: Mapping[str, Callable[..., Any]] | Sequence[Callable[..., Any] | None] | None = None,
    jacobian: Callable[..., Any] | None = None,
    mass_matrix: Callable[..., Any] | None = None,
    backend: str = "auto",
) -> OdeFormalSolveResult:
    """Run a frozen ODE IVP workflow and return a normalized result archive."""
    system_definition = hala_ode_validate_system_definition(system_definition)
    initial_values = hala_ode_validate_initial_value_specification(
        initial_values,
        system_definition=system_definition,
    )
    t_end = float(t_end)
    if not np.isfinite(t_end):
        raise ValueError("t_end must be finite")
    if t_end <= float(initial_values.t0):
        raise ValueError("t_end must be greater than the formal initial time")

    if t_eval is not None:
        t_eval = tuple(float(item) for item in np.asarray(t_eval, dtype=float).reshape(-1))
        if not t_eval:
            t_eval = None
    event_functions = _resolve_formal_event_functions(system_definition, event_functions)

    profile = error_control_profile
    if profile is None:
        profile = _runtime_solver_profile(
            _default_formal_solver_name(
                system_definition,
                jacobian_present=jacobian is not None,
                mass_matrix_present=mass_matrix is not None,
            ),
            float(initial_values.t0),
            t_end,
        )
    profile = hala_ode_validate_error_control_profile(profile)

    backend_key = str(backend).strip().lower()
    if backend_key not in {"auto", "native", "python"}:
        raise ValueError("backend must be one of: auto, native, python")

    native_available = _get_native_ode_formal_runtime_lib() is not None
    if backend_key == "native":
        return _native_formal_solve(
            system_definition=system_definition,
            initial_values=initial_values,
            rhs=rhs,
            t_end=t_end,
            profile=profile,
            t_eval=t_eval,
            event_functions=event_functions,
            jacobian=jacobian,
            mass_matrix=mass_matrix,
        )
    if backend_key == "python":
        return _fallback_formal_solve(
            system_definition=system_definition,
            initial_values=initial_values,
            rhs=rhs,
            t_end=t_end,
            profile=profile,
            t_eval=t_eval,
            event_functions=event_functions,
            jacobian=jacobian,
            mass_matrix=mass_matrix,
        )
    if native_available:
        try:
            native_result = _native_formal_solve(
                system_definition=system_definition,
                initial_values=initial_values,
                rhs=rhs,
                t_end=t_end,
                profile=profile,
                t_eval=t_eval,
                event_functions=event_functions,
                jacobian=jacobian,
                mass_matrix=mass_matrix,
            )
            if (
                (jacobian is not None or mass_matrix is not None)
                and native_result.status not in {"success", "event_terminal"}
            ):
                return _fallback_formal_solve(
                    system_definition=system_definition,
                    initial_values=initial_values,
                    rhs=rhs,
                    t_end=t_end,
                    profile=profile,
                    t_eval=t_eval,
                    event_functions=event_functions,
                    jacobian=jacobian,
                    mass_matrix=mass_matrix,
                )
            return native_result
        except Exception as exc:
            if not _is_retryable_native_runtime_error(exc):
                raise
            if jacobian is None and mass_matrix is None:
                raise
            return _fallback_formal_solve(
                system_definition=system_definition,
                initial_values=initial_values,
                rhs=rhs,
                t_end=t_end,
                profile=profile,
                t_eval=t_eval,
                event_functions=event_functions,
                jacobian=jacobian,
                mass_matrix=mass_matrix,
            )
    return _fallback_formal_solve(
        system_definition=system_definition,
        initial_values=initial_values,
        rhs=rhs,
        t_end=t_end,
        profile=profile,
        t_eval=t_eval,
        event_functions=event_functions,
        jacobian=jacobian,
        mass_matrix=mass_matrix,
    )


__all__ = [
    "BVPResult",
    "DAEResult",
    "DDEResult",
    "OdeFormalSolveResult",
    "OdeRuntimeEventRecord",
    "OdeRuntimeStats",
    "PDEResult",
    "PythonSurfaceBackendPacket",
    "odeint",
    "solve_ivp",
    "ode_bdf",
    "hala_ode_solve_formal_ivp",
    "solve_bvp",
    "solve_bvp_linear",
    "solve_sturm_liouville",
    "solve_dae",
    "solve_semi_explicit_dae",
    "consistent_initial_conditions",
    "dae_solve",
    "bvp_solve",
    "shooting_method",
    "dde_solve",
    "dde23",
    "ode_surface_packet",
    "ODE_ACCEPTANCE_REPORT",
    "ODE_WORKSPACE_BUNDLE",
    "ODE_BVP_SHOOTING_METHOD_REPRODUCTION",
    "ODE_FOUNDATION_BACKFLOW_CONTRACT",
    "ODE_FOUNDATION_FROZEN_CPU_BASELINE",
    "ODE_FOUNDATION_PACKET",
    "ODE_HARDWARE_PROMOTION_EVALUATION",
    "ODE_INDUSTRIAL_OPERATING_CONDITION_REGRESSION_PACK",
    "ODE_IVP_TEACHING_SAMPLE",
    "ODE_WORKSPACE_ENTRY",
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
    "OdeAcceptanceEvaluationResult",
    "OdeAcceptanceGate",
    "OdeAcceptanceSamplePack",
    "OdeArchiveValidationReport",
    "OdeBuiltinAcceptanceReport",
    "OdeBuiltinWorkspaceBundle",
    "OdeRuntimeWorkspaceBundle",
    "OdeCapabilityContract",
    "OdeCommitmentLevel",
    "OdeDynamicsResultObjectPack",
    "OdeErrorControlProfile",
    "OdeEventAuditReport",
    "OdeEventObject",
    "OdeEventRuleContract",
    "OdeExternalBridge",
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
    "OdeArchivedFormalResult",
    "hala_ode_acceptance_gate_find",
    "hala_ode_acceptance_gates",
    "hala_ode_acceptance_sample_pack_find",
    "hala_ode_acceptance_sample_packs",
    "hala_ode_builtin_acceptance_report",
    "hala_ode_builtin_workspace_bundle",
    "hala_ode_builtin_workspace_records",
    "hala_ode_build_event_audit_report",
    "hala_ode_archive_assets",
    "hala_ode_archive_formal_result",
    "hala_ode_archive_runtime_workspace_bundle",
    "hala_ode_archive_workspace_package",
    "hala_ode_archive_workspace_records",
    "hala_ode_load_archived_formal_result",
    "hala_ode_load_archived_runtime_workspace_bundle",
    "hala_ode_asset",
    "hala_ode_asset_digest",
    "hala_ode_asset_names",
    "hala_ode_asset_path",
    "hala_ode_asset_text",
    "hala_ode_assets",
    "hala_ode_build_result_archive",
    "hala_ode_capability_contract_find",
    "hala_ode_capability_contracts",
    "hala_ode_compare_assets",
    "hala_ode_compare_generated_to_shipped_assets",
    "hala_ode_validate_archived_workspace_package",
    "hala_ode_dynamics_result_object_pack",
    "hala_ode_dynamics_result_object_pack_from_formal_result",
    "hala_ode_dynamics_result_object_pack_from_solution",
    "hala_ode_error_control_profile",
    "hala_ode_generated_assets",
    "hala_ode_event_object",
    "hala_ode_event_rule_contract",
    "hala_ode_external_bridge_find",
    "hala_ode_foundation_backflow_contract",
    "hala_ode_foundation_backflow_targets",
    "hala_ode_initial_value_specification",
    "hala_ode_jump_state_pack",
    "hala_ode_parameter_binding",
    "hala_ode_external_bridges",
    "hala_ode_formal_asset_pack_find",
    "hala_ode_formal_asset_packs",
    "hala_ode_formal_object_find",
    "hala_ode_formal_objects",
    "hala_ode_foundation_frozen_cpu_baseline",
    "hala_ode_foundation_packet",
    "hala_ode_hardware_promotion_evaluation",
    "hala_ode_internal_validation_capability_contracts",
    "hala_ode_internal_validation_capabilities",
    "hala_ode_public_capabilities",
    "hala_ode_public_capability_contracts",
    "hala_ode_result_archive_from_solution",
    "hala_ode_root_location_record",
    "hala_ode_shared_foundation_alignment",
    "hala_ode_shared_foundation_reuse_points",
    "hala_ode_stage_deliverable_find",
    "hala_ode_stage_deliverables",
    "hala_ode_step_trace_record",
    "hala_ode_system_definition",
    "hala_ode_template_asset_find",
    "hala_ode_template_assets",
    "hala_ode_time_advance_event_cache_pack",
    "hala_ode_time_advance_event_cache_pack_from_formal_result",
    "hala_ode_time_advance_event_cache_pack_from_solution",
    "hala_ode_validate_acceptance_sample_pack",
    "hala_ode_validate_builtin_acceptance",
    "hala_ode_validate_builtin_acceptance_report",
    "hala_ode_validate_builtin_workspace_bundle",
    "hala_ode_validate_dynamics_result_object_pack",
    "hala_ode_validate_error_control_profile",
    "hala_ode_validate_event_audit_report",
    "hala_ode_validate_event_object",
    "hala_ode_validate_event_rule_contract",
    "hala_ode_validate_foundation_backflow_contract",
    "hala_ode_validate_foundation_frozen_cpu_baseline",
    "hala_ode_validate_foundation_packet",
    "hala_ode_validate_hardware_promotion_evaluation",
    "hala_ode_validate_initial_value_specification",
    "hala_ode_validate_jump_state_pack",
    "hala_ode_validate_parameter_binding",
    "hala_ode_validate_performance_metric",
    "hala_ode_validate_promotion_candidate",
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
    "heat_equation_1d",
    "wave_equation_1d",
    "laplace_equation_2d",
    "chebyshev_differentiation_matrix",
    "spectral_ode_solve",
    "spectral_poisson_2d",
    "fem_1d_poisson",
    "fem_1d_elasticity",
    "FEMesh",
    "FEMSolver",
    "solve_poisson_1d",
    "solve_poisson_2d",
]
