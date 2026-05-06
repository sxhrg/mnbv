"""Shared result-contract helpers for Phase 1 algorithm objects."""

from __future__ import annotations

from dataclasses import dataclass
from typing import Any, Iterable, Optional, Sequence, Tuple

import numpy as np

from hala.core.foundation import (
    DeviceKind,
    DiagnosticRecord,
    DiagnosticSeverity,
    NativeDeviceBuffer,
    create_native_device_buffer_from_array,
    describe_dense,
    describe_device_buffer,
)


def merge_diagnostics(*groups: Iterable[DiagnosticRecord]) -> Tuple[DiagnosticRecord, ...]:
    """Flatten diagnostic groups into a single immutable tuple."""
    records = []
    for group in groups:
        if group is None:
            continue
        for record in group:
            records.append(record)
    return tuple(records)


def dense_array_diagnostics(
    value: Any,
    *,
    name: str,
    device_kind: DeviceKind | str = DeviceKind.CPU,
    device_id: int = 0,
    empty_code: str = "HALA_RESULT_EMPTY",
    nonfinite_code: str = "HALA_RESULT_NONFINITE",
) -> Tuple[DiagnosticRecord, ...]:
    """Collect container and finite-value diagnostics for a dense result array."""
    descriptor = describe_dense(
        value,
        name=name,
        device_kind=device_kind,
        device_id=device_id,
    )
    array = np.asarray(value)
    records = []

    for record in descriptor.diagnostics:
        if record.code == "HALA_CONTAINER_EMPTY":
            records.append(
                DiagnosticRecord(
                    code=empty_code,
                    severity=record.severity,
                    message=record.message,
                    context=record.context,
                )
            )
        else:
            records.append(record)

    try:
        finite = np.isfinite(array)
    except TypeError:
        finite = np.ones(array.shape, dtype=bool)

    if array.size > 0 and not bool(np.all(finite)):
        records.append(
            DiagnosticRecord(
                code=nonfinite_code,
                severity=DiagnosticSeverity.WARNING,
                message=f"{name} contains non-finite values",
                context={"shape": [int(dim) for dim in array.shape]},
            )
        )

    return tuple(records)


def solver_diagnostics(
    *,
    method: str,
    converged: bool,
    iterations: int,
    residual_norm: float,
    tolerance: float,
    maxiter: int,
    backend: str,
) -> Tuple[DiagnosticRecord, ...]:
    """Build convergence diagnostics for iterative sparse solvers."""
    records = []

    if not np.isfinite(residual_norm):
        records.append(
            DiagnosticRecord(
                code="HALA_SOLVER_RESIDUAL_NONFINITE",
                severity=DiagnosticSeverity.WARNING,
                message=f"{method} produced a non-finite residual norm",
                context={"backend": backend},
            )
        )

    if converged:
        records.append(
            DiagnosticRecord(
                code="HALA_SOLVER_CONVERGED",
                severity=DiagnosticSeverity.INFO,
                message=f"{method} converged in {iterations} iterations",
                context={
                    "iterations": int(iterations),
                    "residual_norm": float(residual_norm),
                    "tolerance": float(tolerance),
                    "backend": backend,
                },
            )
        )
    else:
        records.append(
            DiagnosticRecord(
                code="HALA_SOLVER_NOT_CONVERGED",
                severity=DiagnosticSeverity.WARNING,
                message=f"{method} did not converge within the configured iteration budget",
                context={
                    "iterations": int(iterations),
                    "maxiter": int(maxiter),
                    "residual_norm": float(residual_norm),
                    "tolerance": float(tolerance),
                    "backend": backend,
                },
            )
        )

    return tuple(records)


def _native_buffer_from_dense_result(
    value: Any,
    *,
    device_kind: DeviceKind | str = DeviceKind.CPU,
    device_id: int = 0,
) -> NativeDeviceBuffer:
    return create_native_device_buffer_from_array(
        value,
        device_kind=device_kind,
        device_id=device_id,
    )


def _resolve_named_dense_component(
    mapping: dict[str, np.ndarray],
    key: str,
    *,
    owner_method: str,
) -> np.ndarray:
    if key not in mapping:
        expected = ", ".join(sorted(mapping))
        raise ValueError(f"{owner_method} expected one of: {expected}")
    return mapping[key]


@dataclass(frozen=True)
class IterativeSolveResult:
    """Formal result object for sparse iterative solvers."""

    method: str
    solution: np.ndarray
    iterations: int
    residual_norm: float
    converged: bool
    tolerance: float
    maxiter: int
    backend: str
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_legacy(self) -> Tuple[np.ndarray, dict]:
        """Return the historical ``(x, info)`` solver payload."""
        return self.solution, {
            "iterations": int(self.iterations),
            "residual_norm": float(self.residual_norm),
            "converged": bool(self.converged),
        }

    def describe_solution(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return describe_dense(
            self.solution,
            name=name or f"{self.method}_solution",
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
            self.solution,
            name=name or f"{self.method}_solution",
            device_kind=device_kind,
            device_id=device_id,
        owner=owner,
        )

    def native_device_buffer(
        self,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> NativeDeviceBuffer:
        return _native_buffer_from_dense_result(
            self.solution,
            device_kind=device_kind,
            device_id=device_id,
        )


def direct_solve_diagnostics(
    *,
    method: str,
    residual_norm: float,
    backend: str,
) -> Tuple[DiagnosticRecord, ...]:
    """Build diagnostics for direct dense/sparse solve workflows."""
    if not np.isfinite(residual_norm):
        return (
            DiagnosticRecord(
                code="HALA_DIRECT_SOLVE_RESIDUAL_NONFINITE",
                severity=DiagnosticSeverity.WARNING,
                message=f"{method} produced a non-finite residual norm",
                context={"backend": backend},
            ),
        )

    return (
        DiagnosticRecord(
            code="HALA_DIRECT_SOLVE_RESIDUAL_EVALUATED",
            severity=DiagnosticSeverity.INFO,
            message=f"{method} solved the system and evaluated the residual norm",
            context={
                "residual_norm": float(residual_norm),
                "backend": backend,
            },
        ),
    )


@dataclass(frozen=True)
class DirectSolveResult:
    """Formal result object for direct linear solves."""

    method: str
    solution: np.ndarray
    residual_norm: float
    backend: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    legacy_solution: Any | None = None

    def to_legacy(self) -> Any:
        """Return the historical solve payload for the calling surface."""
        if self.legacy_solution is not None:
            return self.legacy_solution
        return self.solution

    def describe_solution(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return describe_dense(
            self.solution,
            name=name or f"{self.method}_solution",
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
            self.solution,
            name=name or f"{self.method}_solution",
            device_kind=device_kind,
            device_id=device_id,
            owner=owner,
        )

    def native_device_buffer(
        self,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> NativeDeviceBuffer:
        return _native_buffer_from_dense_result(
            self.solution,
            device_kind=device_kind,
            device_id=device_id,
        )


def least_squares_diagnostics(
    *,
    method: str,
    rank: int,
    column_count: int,
    residual_count: int,
    backend: str,
) -> Tuple[DiagnosticRecord, ...]:
    """Build diagnostics for dense least-squares workflows."""
    records = []

    if rank < column_count:
        records.append(
            DiagnosticRecord(
                code="HALA_LSTSQ_RANK_DEFICIENT",
                severity=DiagnosticSeverity.WARNING,
                message=f"{method} detected a rank-deficient least-squares system",
                context={
                    "rank": int(rank),
                    "column_count": int(column_count),
                    "backend": backend,
                },
            )
        )
    else:
        records.append(
            DiagnosticRecord(
                code="HALA_LSTSQ_FULL_RANK",
                severity=DiagnosticSeverity.INFO,
                message=f"{method} detected a full-rank least-squares system",
                context={
                    "rank": int(rank),
                    "column_count": int(column_count),
                    "backend": backend,
                },
            )
        )

    if residual_count > 0:
        records.append(
            DiagnosticRecord(
                code="HALA_LSTSQ_RESIDUALS_EVALUATED",
                severity=DiagnosticSeverity.INFO,
                message=f"{method} evaluated least-squares residual energies",
                context={
                    "residual_count": int(residual_count),
                    "backend": backend,
                },
            )
        )

    return tuple(records)


@dataclass(frozen=True)
class LeastSquaresResult:
    """Formal result object for dense least-squares workflows."""

    method: str
    solution: np.ndarray
    residuals: np.ndarray
    rank: int
    singular_values: np.ndarray
    backend: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    legacy_payload: Any | None = None

    def to_legacy(self) -> Any:
        """Return the historical ``(x, residuals, rank, singular_values)`` payload."""
        if self.legacy_payload is not None:
            return self.legacy_payload
        return self.solution, self.residuals, int(self.rank), self.singular_values

    def describe_solution(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return describe_dense(
            self.solution,
            name=name or f"{self.method}_solution",
            device_kind=device_kind,
            device_id=device_id,
        )

    def describe_residuals(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return describe_dense(
            self.residuals,
            name=name or f"{self.method}_residuals",
            device_kind=device_kind,
            device_id=device_id,
        )

    def describe_singular_values(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return describe_dense(
            self.singular_values,
            name=name or f"{self.method}_singular_values",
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
            self.solution,
            name=name or f"{self.method}_solution",
            device_kind=device_kind,
            device_id=device_id,
            owner=owner,
        )

    def native_device_buffer(
        self,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> NativeDeviceBuffer:
        return _native_buffer_from_dense_result(
            self.solution,
            device_kind=device_kind,
            device_id=device_id,
        )


def tensor_decomposition_diagnostics(
    *,
    method: str,
    converged: bool,
    iterations: int,
    fit: float,
    residual: Optional[float],
    backend: str,
) -> Tuple[DiagnosticRecord, ...]:
    """Build diagnostics for iterative tensor decomposition workflows."""
    records = []

    if not np.isfinite(fit):
        records.append(
            DiagnosticRecord(
                code="HALA_TENSOR_FIT_NONFINITE",
                severity=DiagnosticSeverity.WARNING,
                message=f"{method} produced a non-finite fit score",
                context={"backend": backend},
            )
        )

    if residual is not None and not np.isfinite(residual):
        records.append(
            DiagnosticRecord(
                code="HALA_TENSOR_RESIDUAL_NONFINITE",
                severity=DiagnosticSeverity.WARNING,
                message=f"{method} produced a non-finite residual",
                context={"backend": backend},
            )
        )

    context = {
        "iterations": int(iterations),
        "fit": float(fit),
        "backend": backend,
    }
    if residual is not None:
        context["residual"] = float(residual)

    if converged:
        records.append(
            DiagnosticRecord(
                code="HALA_TENSOR_DECOMP_CONVERGED",
                severity=DiagnosticSeverity.INFO,
                message=f"{method} converged in {iterations} iterations",
                context=context,
            )
        )
    else:
        records.append(
            DiagnosticRecord(
                code="HALA_TENSOR_DECOMP_NOT_CONVERGED",
                severity=DiagnosticSeverity.WARNING,
                message=f"{method} reached the iteration budget without converging",
                context=context,
            )
        )

    return tuple(records)


@dataclass(frozen=True)
class CPDecompositionResult:
    """Formal result object for CP tensor decomposition workflows."""

    method: str
    decomposition: Any
    iterations: int
    converged: bool
    fit: float
    residual: Optional[float]
    backend: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    legacy_include_residual: bool = False

    def to_legacy(self) -> Tuple[Any, dict]:
        info = {
            "iterations": int(self.iterations),
            "converged": bool(self.converged),
            "fit": float(self.fit),
        }
        if self.legacy_include_residual and self.residual is not None:
            info["residual"] = float(self.residual)
        return self.decomposition, info

    def describe_weights(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return self.decomposition.describe_weights(
            name=name,
            device_kind=device_kind,
            device_id=device_id,
        )

    def describe_factor(
        self,
        index: int,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return self.decomposition.describe_factor(
            index,
            name=name,
            device_kind=device_kind,
            device_id=device_id,
        )

    def native_weights_buffer(
        self,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> NativeDeviceBuffer:
        return _native_buffer_from_dense_result(
            self.decomposition.weights,
            device_kind=device_kind,
            device_id=device_id,
        )

    def native_factor_buffer(
        self,
        index: int,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> NativeDeviceBuffer:
        return _native_buffer_from_dense_result(
            self.decomposition.factors[index],
            device_kind=device_kind,
            device_id=device_id,
        )


@dataclass(frozen=True)
class TuckerDecompositionResult:
    """Formal result object for Tucker tensor decomposition workflows."""

    method: str
    decomposition: Any
    iterations: int
    converged: bool
    fit: float
    residual: Optional[float]
    backend: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    legacy_include_residual: bool = False
    legacy_result_only: bool = False

    def to_legacy(self) -> Any:
        if self.legacy_result_only:
            return self.decomposition
        info = {
            "iterations": int(self.iterations),
            "converged": bool(self.converged),
            "fit": float(self.fit),
        }
        if self.legacy_include_residual and self.residual is not None:
            info["residual"] = float(self.residual)
        return self.decomposition, info

    def describe_core(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return self.decomposition.describe_core(
            name=name,
            device_kind=device_kind,
            device_id=device_id,
        )

    def describe_factor(
        self,
        index: int,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return self.decomposition.describe_factor(
            index,
            name=name,
            device_kind=device_kind,
            device_id=device_id,
        )

    def native_core_buffer(
        self,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> NativeDeviceBuffer:
        return _native_buffer_from_dense_result(
            self.decomposition.core,
            device_kind=device_kind,
            device_id=device_id,
        )

    def native_factor_buffer(
        self,
        index: int,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> NativeDeviceBuffer:
        return _native_buffer_from_dense_result(
            self.decomposition.factors[index],
            device_kind=device_kind,
            device_id=device_id,
        )


def tt_decomposition_diagnostics(
    *,
    method: str,
    residual: float,
    relative_error: float,
    tolerance: float,
    max_rank: Optional[int],
    backend: str,
) -> Tuple[DiagnosticRecord, ...]:
    """Build diagnostics for Tensor-Train approximation workflows."""
    records = []

    if not np.isfinite(residual):
        records.append(
            DiagnosticRecord(
                code="HALA_TT_RESIDUAL_NONFINITE",
                severity=DiagnosticSeverity.WARNING,
                message=f"{method} produced a non-finite residual",
                context={"backend": backend},
            )
        )

    if not np.isfinite(relative_error):
        records.append(
            DiagnosticRecord(
                code="HALA_TT_RELATIVE_ERROR_NONFINITE",
                severity=DiagnosticSeverity.WARNING,
                message=f"{method} produced a non-finite relative error",
                context={"backend": backend},
            )
        )

    context = {
        "residual": float(residual),
        "relative_error": float(relative_error),
        "tolerance": float(tolerance),
        "backend": backend,
    }
    if max_rank is not None:
        context["max_rank"] = int(max_rank)

    if np.isfinite(relative_error) and relative_error <= tolerance:
        records.append(
            DiagnosticRecord(
                code="HALA_TT_APPROXIMATION_WITHIN_TOLERANCE",
                severity=DiagnosticSeverity.INFO,
                message=f"{method} stayed within the requested TT approximation tolerance",
                context=context,
            )
        )
    else:
        records.append(
            DiagnosticRecord(
                code="HALA_TT_APPROXIMATION_ABOVE_TOLERANCE",
                severity=DiagnosticSeverity.WARNING,
                message=f"{method} exceeded the requested TT approximation tolerance",
                context=context,
            )
        )

    return tuple(records)


@dataclass(frozen=True)
class TTDecompositionResult:
    """Formal result object for Tensor-Train approximation workflows."""

    method: str
    decomposition: Any
    residual: float
    relative_error: float
    tolerance: float
    max_rank: Optional[int]
    backend: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    within_tolerance: bool

    def to_legacy(self) -> Any:
        return self.decomposition

    def describe_core(
        self,
        index: int,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return self.decomposition.describe_core(
            index,
            name=name,
            device_kind=device_kind,
            device_id=device_id,
        )

    def native_core_buffer(
        self,
        index: int,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> NativeDeviceBuffer:
        return _native_buffer_from_dense_result(
            self.decomposition.cores[index],
            device_kind=device_kind,
            device_id=device_id,
        )


def tensor_completion_diagnostics(
    *,
    method: str,
    converged: bool,
    iterations: int,
    residual: Optional[float],
    observed_fraction: float,
    backend: str,
) -> Tuple[DiagnosticRecord, ...]:
    """Build diagnostics for tensor completion workflows."""
    records = []

    if not np.isfinite(observed_fraction):
        records.append(
            DiagnosticRecord(
                code="HALA_TENSOR_COMPLETION_MASK_INVALID",
                severity=DiagnosticSeverity.WARNING,
                message=f"{method} received an invalid observation mask density",
                context={"backend": backend},
            )
        )
    elif observed_fraction <= 0.0:
        records.append(
            DiagnosticRecord(
                code="HALA_TENSOR_COMPLETION_NO_OBSERVATIONS",
                severity=DiagnosticSeverity.WARNING,
                message=f"{method} received no observed entries",
                context={"backend": backend},
            )
        )

    if residual is not None and not np.isfinite(residual):
        records.append(
            DiagnosticRecord(
                code="HALA_TENSOR_COMPLETION_RESIDUAL_NONFINITE",
                severity=DiagnosticSeverity.WARNING,
                message=f"{method} produced a non-finite completion residual",
                context={"backend": backend},
            )
        )

    context = {
        "iterations": int(iterations),
        "observed_fraction": float(observed_fraction),
        "backend": backend,
    }
    if residual is not None:
        context["residual"] = float(residual)

    if converged:
        records.append(
            DiagnosticRecord(
                code="HALA_TENSOR_COMPLETION_CONVERGED",
                severity=DiagnosticSeverity.INFO,
                message=f"{method} converged in {iterations} iterations",
                context=context,
            )
        )
    else:
        records.append(
            DiagnosticRecord(
                code="HALA_TENSOR_COMPLETION_NOT_CONVERGED",
                severity=DiagnosticSeverity.WARNING,
                message=f"{method} reached the iteration budget without converging",
                context=context,
            )
        )

    return tuple(records)


@dataclass(frozen=True)
class TensorCompletionResult:
    """Formal result object for tensor completion workflows."""

    method: str
    completed_tensor: np.ndarray
    iterations: int
    converged: bool
    residual: Optional[float]
    observed_fraction: float
    backend: str
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_legacy(self) -> Tuple[np.ndarray, dict]:
        info = {
            "iterations": int(self.iterations),
            "converged": bool(self.converged),
        }
        if self.residual is not None:
            info["residual"] = float(self.residual)
        return self.completed_tensor, info

    def describe_tensor(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return describe_dense(
            self.completed_tensor,
            name=name or f"{self.method}_completed_tensor",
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
            self.completed_tensor,
            name=name or f"{self.method}_completed_tensor",
            device_kind=device_kind,
            device_id=device_id,
            owner=owner,
        )

    def native_device_buffer(
        self,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> NativeDeviceBuffer:
        return _native_buffer_from_dense_result(
            self.completed_tensor,
            device_kind=device_kind,
            device_id=device_id,
        )


@dataclass(frozen=True)
class LUFactorizationResult:
    method: str
    permutation: np.ndarray
    lower: np.ndarray
    upper: np.ndarray
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_legacy(self) -> dict:
        return {"P": self.permutation, "L": self.lower, "U": self.upper}

    def describe_factor(
        self,
        factor: str,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        mapping = {"P": self.permutation, "L": self.lower, "U": self.upper}
        return describe_dense(
            _resolve_named_dense_component(mapping, factor, owner_method="LUFactorizationResult.describe_factor"),
            name=name or f"{self.method}_{factor.lower()}",
            device_kind=device_kind,
            device_id=device_id,
        )

    def device_buffer(
        self,
        factor: str,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
        owner: str = "python",
    ):
        mapping = {"P": self.permutation, "L": self.lower, "U": self.upper}
        return describe_device_buffer(
            _resolve_named_dense_component(mapping, factor, owner_method="LUFactorizationResult.device_buffer"),
            name=name or f"{self.method}_{factor.lower()}",
            device_kind=device_kind,
            device_id=device_id,
            owner=owner,
        )

    def native_device_buffer(
        self,
        factor: str,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> NativeDeviceBuffer:
        mapping = {"P": self.permutation, "L": self.lower, "U": self.upper}
        return _native_buffer_from_dense_result(
            _resolve_named_dense_component(mapping, factor, owner_method="LUFactorizationResult.native_device_buffer"),
            device_kind=device_kind,
            device_id=device_id,
        )


@dataclass(frozen=True)
class QRFactorizationResult:
    method: str
    q: np.ndarray
    r: np.ndarray
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_legacy(self) -> Tuple[np.ndarray, np.ndarray]:
        return self.q, self.r

    def describe_factor(
        self,
        factor: str,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        mapping = {"Q": self.q, "R": self.r}
        return describe_dense(
            _resolve_named_dense_component(mapping, factor, owner_method="QRFactorizationResult.describe_factor"),
            name=name or f"{self.method}_{factor.lower()}",
            device_kind=device_kind,
            device_id=device_id,
        )

    def device_buffer(
        self,
        factor: str,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
        owner: str = "python",
    ):
        mapping = {"Q": self.q, "R": self.r}
        return describe_device_buffer(
            _resolve_named_dense_component(mapping, factor, owner_method="QRFactorizationResult.device_buffer"),
            name=name or f"{self.method}_{factor.lower()}",
            device_kind=device_kind,
            device_id=device_id,
            owner=owner,
        )

    def native_device_buffer(
        self,
        factor: str,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> NativeDeviceBuffer:
        mapping = {"Q": self.q, "R": self.r}
        return _native_buffer_from_dense_result(
            _resolve_named_dense_component(mapping, factor, owner_method="QRFactorizationResult.native_device_buffer"),
            device_kind=device_kind,
            device_id=device_id,
        )


@dataclass(frozen=True)
class CholeskyFactorizationResult:
    method: str
    factor: np.ndarray
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_legacy(self) -> np.ndarray:
        return self.factor

    def describe_factor(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return describe_dense(
            self.factor,
            name=name or f"{self.method}_factor",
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
            self.factor,
            name=name or f"{self.method}_factor",
            device_kind=device_kind,
            device_id=device_id,
            owner=owner,
        )

    def native_device_buffer(
        self,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> NativeDeviceBuffer:
        return _native_buffer_from_dense_result(
            self.factor,
            device_kind=device_kind,
            device_id=device_id,
        )


@dataclass(frozen=True)
class EigenSolveResult:
    method: str
    values: np.ndarray
    vectors: np.ndarray
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_legacy(self) -> Tuple[np.ndarray, np.ndarray]:
        return self.values, self.vectors

    def describe_values(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return describe_dense(
            self.values,
            name=name or f"{self.method}_values",
            device_kind=device_kind,
            device_id=device_id,
        )

    def describe_vectors(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return describe_dense(
            self.vectors,
            name=name or f"{self.method}_vectors",
            device_kind=device_kind,
            device_id=device_id,
        )

    def device_buffer(
        self,
        target: str,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
        owner: str = "python",
    ):
        mapping = {"values": self.values, "vectors": self.vectors}
        return describe_device_buffer(
            _resolve_named_dense_component(mapping, target, owner_method="EigenSolveResult.device_buffer"),
            name=name or f"{self.method}_{target}",
            device_kind=device_kind,
            device_id=device_id,
            owner=owner,
        )

    def native_device_buffer(
        self,
        target: str,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> NativeDeviceBuffer:
        mapping = {"values": self.values, "vectors": self.vectors}
        return _native_buffer_from_dense_result(
            _resolve_named_dense_component(mapping, target, owner_method="EigenSolveResult.native_device_buffer"),
            device_kind=device_kind,
            device_id=device_id,
        )


@dataclass(frozen=True)
class TruncatedSVDResult:
    method: str
    u: np.ndarray
    s: np.ndarray
    vt: np.ndarray
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_legacy(self) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
        return self.u, self.s, self.vt

    def describe_left_vectors(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return describe_dense(
            self.u,
            name=name or f"{self.method}_u",
            device_kind=device_kind,
            device_id=device_id,
        )

    def describe_singular_values(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return describe_dense(
            self.s,
            name=name or f"{self.method}_s",
            device_kind=device_kind,
            device_id=device_id,
        )

    def describe_right_vectors(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return describe_dense(
            self.vt,
            name=name or f"{self.method}_vt",
            device_kind=device_kind,
            device_id=device_id,
        )

    def device_buffer(
        self,
        component: str,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
        owner: str = "python",
    ):
        mapping = {"u": self.u, "s": self.s, "vt": self.vt}
        return describe_device_buffer(
            _resolve_named_dense_component(mapping, component, owner_method="TruncatedSVDResult.device_buffer"),
            name=name or f"{self.method}_{component}",
            device_kind=device_kind,
            device_id=device_id,
            owner=owner,
        )

    def native_device_buffer(
        self,
        component: str,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> NativeDeviceBuffer:
        mapping = {"u": self.u, "s": self.s, "vt": self.vt}
        return _native_buffer_from_dense_result(
            _resolve_named_dense_component(mapping, component, owner_method="TruncatedSVDResult.native_device_buffer"),
            device_kind=device_kind,
            device_id=device_id,
        )


def matrix_function_diagnostics(
    *,
    method: str,
    frobenius_residual: float,
    spectral_norm_est: float,
    scaling_squarings: int,
    pade_order: int,
    backend: str,
) -> Tuple[DiagnosticRecord, ...]:
    records = []
    if not np.isfinite(frobenius_residual) or not np.isfinite(spectral_norm_est):
        records.append(
            DiagnosticRecord(
                code="HALA_MATFUNC_EVIDENCE_NONFINITE",
                severity=DiagnosticSeverity.WARNING,
                message=f"{method} produced non-finite matrix-function evidence",
                context={"backend": backend},
            )
        )
    else:
        records.append(
            DiagnosticRecord(
                code="HALA_MATFUNC_EVIDENCE_CAPTURED",
                severity=DiagnosticSeverity.INFO,
                message=f"{method} captured matrix-function evidence",
                context={
                    "frobenius_residual": float(frobenius_residual),
                    "spectral_norm_est": float(spectral_norm_est),
                    "scaling_squarings": int(scaling_squarings),
                    "pade_order": int(pade_order),
                    "backend": backend,
                },
            )
        )
    return tuple(records)


@dataclass(frozen=True)
class MatrixFunctionEvidence:
    frobenius_residual: float
    spectral_norm_est: float
    scaling_squarings: int
    pade_order: int


@dataclass(frozen=True)
class MatrixFunctionResult:
    method: str
    result: np.ndarray
    evidence: MatrixFunctionEvidence
    backend: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    legacy_result: Any | None = None

    def to_legacy(self) -> Any:
        if self.legacy_result is not None:
            return self.legacy_result
        return self.result

    def describe_result(
        self,
        *,
        name: Optional[str] = None,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ):
        return describe_dense(
            self.result,
            name=name or f"{self.method}_result",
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
            self.result,
            name=name or f"{self.method}_result",
            device_kind=device_kind,
            device_id=device_id,
            owner=owner,
        )

    def native_device_buffer(
        self,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> NativeDeviceBuffer:
        return _native_buffer_from_dense_result(
            self.result,
            device_kind=device_kind,
            device_id=device_id,
        )


def build_iterative_solve_result(
    *,
    method: str,
    solution: Sequence[float] | np.ndarray,
    iterations: int,
    residual_norm: float,
    converged: bool,
    tolerance: float,
    maxiter: int,
    backend: str = "python",
) -> IterativeSolveResult:
    """Normalize iterative solver metadata into a formal result object."""
    solution_array = np.asarray(solution, dtype=float)
    diagnostics = merge_diagnostics(
        dense_array_diagnostics(
            solution_array,
            name=f"{method}_solution",
            empty_code="HALA_SOLVER_EMPTY_SOLUTION",
            nonfinite_code="HALA_SOLVER_NONFINITE_SOLUTION",
        ),
        solver_diagnostics(
            method=method,
            converged=converged,
            iterations=iterations,
            residual_norm=residual_norm,
            tolerance=tolerance,
            maxiter=maxiter,
            backend=backend,
        ),
    )

    return IterativeSolveResult(
        method=method,
        solution=solution_array,
        iterations=int(iterations),
        residual_norm=float(residual_norm),
        converged=bool(converged),
        tolerance=float(tolerance),
        maxiter=int(maxiter),
        backend=backend,
        diagnostics=diagnostics,
    )


def build_direct_solve_result(
    *,
    method: str,
    solution: Sequence[float] | np.ndarray,
    residual_norm: float,
    backend: str = "python",
    legacy_solution: Any | None = None,
) -> DirectSolveResult:
    """Normalize direct-solve metadata into a formal result object."""
    solution_array = np.asarray(solution)
    diagnostics = merge_diagnostics(
        dense_array_diagnostics(
            solution_array,
            name=f"{method}_solution",
            empty_code="HALA_DIRECT_SOLVE_EMPTY_SOLUTION",
            nonfinite_code="HALA_DIRECT_SOLVE_NONFINITE_SOLUTION",
        ),
        direct_solve_diagnostics(
            method=method,
            residual_norm=residual_norm,
            backend=backend,
        ),
    )
    return DirectSolveResult(
        method=method,
        solution=solution_array,
        residual_norm=float(residual_norm),
        backend=backend,
        diagnostics=diagnostics,
        legacy_solution=legacy_solution,
    )


def build_least_squares_result(
    *,
    method: str,
    solution: Sequence[float] | np.ndarray,
    residuals: Sequence[float] | np.ndarray,
    rank: int,
    singular_values: Sequence[float] | np.ndarray,
    column_count: int,
    backend: str = "python",
    legacy_payload: Any | None = None,
) -> LeastSquaresResult:
    """Normalize least-squares metadata into a formal result object."""
    solution_array = np.asarray(solution)
    residuals_array = np.asarray(residuals)
    singular_values_array = np.asarray(singular_values)
    diagnostics = merge_diagnostics(
        dense_array_diagnostics(
            solution_array,
            name=f"{method}_solution",
            empty_code="HALA_LSTSQ_SOLUTION_EMPTY",
            nonfinite_code="HALA_LSTSQ_SOLUTION_NONFINITE",
        ),
        dense_array_diagnostics(
            residuals_array,
            name=f"{method}_residuals",
            empty_code="HALA_LSTSQ_RESIDUALS_EMPTY",
            nonfinite_code="HALA_LSTSQ_RESIDUALS_NONFINITE",
        ),
        dense_array_diagnostics(
            singular_values_array,
            name=f"{method}_singular_values",
            empty_code="HALA_LSTSQ_SINGULAR_VALUES_EMPTY",
            nonfinite_code="HALA_LSTSQ_SINGULAR_VALUES_NONFINITE",
        ),
        least_squares_diagnostics(
            method=method,
            rank=rank,
            column_count=column_count,
            residual_count=residuals_array.size,
            backend=backend,
        ),
    )
    return LeastSquaresResult(
        method=method,
        solution=solution_array,
        residuals=residuals_array,
        rank=int(rank),
        singular_values=singular_values_array,
        backend=backend,
        diagnostics=diagnostics,
        legacy_payload=legacy_payload,
    )


def build_lu_factorization_result(
    *,
    method: str,
    permutation: Sequence[Sequence[float]] | np.ndarray,
    lower: Sequence[Sequence[float]] | np.ndarray,
    upper: Sequence[Sequence[float]] | np.ndarray,
) -> LUFactorizationResult:
    permutation_array = np.asarray(permutation, dtype=float)
    lower_array = np.asarray(lower, dtype=float)
    upper_array = np.asarray(upper, dtype=float)
    diagnostics = merge_diagnostics(
        dense_array_diagnostics(
            permutation_array,
            name=f"{method}_permutation",
            empty_code="HALA_FACTOR_PERMUTATION_EMPTY",
            nonfinite_code="HALA_FACTOR_PERMUTATION_NONFINITE",
        ),
        dense_array_diagnostics(
            lower_array,
            name=f"{method}_lower",
            empty_code="HALA_FACTOR_LOWER_EMPTY",
            nonfinite_code="HALA_FACTOR_LOWER_NONFINITE",
        ),
        dense_array_diagnostics(
            upper_array,
            name=f"{method}_upper",
            empty_code="HALA_FACTOR_UPPER_EMPTY",
            nonfinite_code="HALA_FACTOR_UPPER_NONFINITE",
        ),
    )
    return LUFactorizationResult(
        method=method,
        permutation=permutation_array,
        lower=lower_array,
        upper=upper_array,
        diagnostics=diagnostics,
    )


def build_qr_factorization_result(
    *,
    method: str,
    q: Sequence[Sequence[float]] | np.ndarray,
    r: Sequence[Sequence[float]] | np.ndarray,
) -> QRFactorizationResult:
    q_array = np.asarray(q, dtype=float)
    r_array = np.asarray(r, dtype=float)
    diagnostics = merge_diagnostics(
        dense_array_diagnostics(
            q_array,
            name=f"{method}_q",
            empty_code="HALA_FACTOR_Q_EMPTY",
            nonfinite_code="HALA_FACTOR_Q_NONFINITE",
        ),
        dense_array_diagnostics(
            r_array,
            name=f"{method}_r",
            empty_code="HALA_FACTOR_R_EMPTY",
            nonfinite_code="HALA_FACTOR_R_NONFINITE",
        ),
    )
    return QRFactorizationResult(method=method, q=q_array, r=r_array, diagnostics=diagnostics)


def build_cholesky_factorization_result(
    *,
    method: str,
    factor: Sequence[Sequence[float]] | np.ndarray,
) -> CholeskyFactorizationResult:
    factor_array = np.asarray(factor, dtype=float)
    diagnostics = dense_array_diagnostics(
        factor_array,
        name=f"{method}_factor",
        empty_code="HALA_FACTOR_CHOLESKY_EMPTY",
        nonfinite_code="HALA_FACTOR_CHOLESKY_NONFINITE",
    )
    return CholeskyFactorizationResult(method=method, factor=factor_array, diagnostics=diagnostics)


def build_eigen_solve_result(
    *,
    method: str,
    values: Sequence[complex] | np.ndarray,
    vectors: Sequence[Sequence[complex]] | np.ndarray,
) -> EigenSolveResult:
    values_array = np.asarray(values)
    vectors_array = np.asarray(vectors)
    diagnostics = merge_diagnostics(
        dense_array_diagnostics(
            values_array,
            name=f"{method}_values",
            empty_code="HALA_EIGEN_VALUES_EMPTY",
            nonfinite_code="HALA_EIGEN_VALUES_NONFINITE",
        ),
        dense_array_diagnostics(
            vectors_array,
            name=f"{method}_vectors",
            empty_code="HALA_EIGEN_VECTORS_EMPTY",
            nonfinite_code="HALA_EIGEN_VECTORS_NONFINITE",
        ),
    )
    return EigenSolveResult(
        method=method,
        values=values_array,
        vectors=vectors_array,
        diagnostics=diagnostics,
    )


def build_truncated_svd_result(
    *,
    method: str,
    u: Sequence[Sequence[float]] | np.ndarray,
    s: Sequence[float] | np.ndarray,
    vt: Sequence[Sequence[float]] | np.ndarray,
) -> TruncatedSVDResult:
    u_array = np.asarray(u, dtype=float)
    s_array = np.asarray(s, dtype=float)
    vt_array = np.asarray(vt, dtype=float)
    diagnostics = merge_diagnostics(
        dense_array_diagnostics(
            u_array,
            name=f"{method}_u",
            empty_code="HALA_SVD_U_EMPTY",
            nonfinite_code="HALA_SVD_U_NONFINITE",
        ),
        dense_array_diagnostics(
            s_array,
            name=f"{method}_s",
            empty_code="HALA_SVD_S_EMPTY",
            nonfinite_code="HALA_SVD_S_NONFINITE",
        ),
        dense_array_diagnostics(
            vt_array,
            name=f"{method}_vt",
            empty_code="HALA_SVD_VT_EMPTY",
            nonfinite_code="HALA_SVD_VT_NONFINITE",
        ),
    )
    return TruncatedSVDResult(
        method=method,
        u=u_array,
        s=s_array,
        vt=vt_array,
        diagnostics=diagnostics,
    )


def build_matrix_function_result(
    *,
    method: str,
    result: Sequence[complex] | np.ndarray,
    frobenius_residual: float,
    spectral_norm_est: float,
    scaling_squarings: int = 0,
    pade_order: int = 0,
    backend: str = "python",
    legacy_result: Any | None = None,
) -> MatrixFunctionResult:
    result_array = np.asarray(result)
    evidence = MatrixFunctionEvidence(
        frobenius_residual=float(frobenius_residual),
        spectral_norm_est=float(spectral_norm_est),
        scaling_squarings=int(scaling_squarings),
        pade_order=int(pade_order),
    )
    diagnostics = merge_diagnostics(
        dense_array_diagnostics(
            result_array,
            name=f"{method}_result",
            empty_code="HALA_MATFUNC_EMPTY_RESULT",
            nonfinite_code="HALA_MATFUNC_NONFINITE_RESULT",
        ),
        matrix_function_diagnostics(
            method=method,
            frobenius_residual=evidence.frobenius_residual,
            spectral_norm_est=evidence.spectral_norm_est,
            scaling_squarings=evidence.scaling_squarings,
            pade_order=evidence.pade_order,
            backend=backend,
        ),
    )
    return MatrixFunctionResult(
        method=method,
        result=result_array,
        evidence=evidence,
        backend=backend,
        diagnostics=diagnostics,
        legacy_result=legacy_result,
    )


def build_cp_decomposition_result(
    *,
    method: str,
    decomposition: Any,
    iterations: int,
    converged: bool,
    fit: float,
    residual: Optional[float] = None,
    backend: str = "python",
    legacy_include_residual: bool = False,
) -> CPDecompositionResult:
    diagnostics = merge_diagnostics(
        getattr(decomposition, "diagnostics", ()),
        tensor_decomposition_diagnostics(
            method=method,
            converged=converged,
            iterations=iterations,
            fit=fit,
            residual=residual,
            backend=backend,
        ),
    )
    return CPDecompositionResult(
        method=method,
        decomposition=decomposition,
        iterations=int(iterations),
        converged=bool(converged),
        fit=float(fit),
        residual=None if residual is None else float(residual),
        backend=backend,
        diagnostics=diagnostics,
        legacy_include_residual=legacy_include_residual,
    )


def build_tucker_decomposition_result(
    *,
    method: str,
    decomposition: Any,
    iterations: int,
    converged: bool,
    fit: float,
    residual: Optional[float] = None,
    backend: str = "python",
    legacy_include_residual: bool = False,
    legacy_result_only: bool = False,
) -> TuckerDecompositionResult:
    diagnostics = merge_diagnostics(
        getattr(decomposition, "diagnostics", ()),
        tensor_decomposition_diagnostics(
            method=method,
            converged=converged,
            iterations=iterations,
            fit=fit,
            residual=residual,
            backend=backend,
        ),
    )
    return TuckerDecompositionResult(
        method=method,
        decomposition=decomposition,
        iterations=int(iterations),
        converged=bool(converged),
        fit=float(fit),
        residual=None if residual is None else float(residual),
        backend=backend,
        diagnostics=diagnostics,
        legacy_include_residual=legacy_include_residual,
        legacy_result_only=legacy_result_only,
    )


def build_tt_decomposition_result(
    *,
    method: str,
    decomposition: Any,
    residual: float,
    relative_error: float,
    tolerance: float,
    max_rank: Optional[int] = None,
    backend: str = "python",
) -> TTDecompositionResult:
    within_tolerance = bool(np.isfinite(relative_error) and relative_error <= tolerance)
    diagnostics = merge_diagnostics(
        getattr(decomposition, "diagnostics", ()),
        tt_decomposition_diagnostics(
            method=method,
            residual=residual,
            relative_error=relative_error,
            tolerance=tolerance,
            max_rank=max_rank,
            backend=backend,
        ),
    )
    return TTDecompositionResult(
        method=method,
        decomposition=decomposition,
        residual=float(residual),
        relative_error=float(relative_error),
        tolerance=float(tolerance),
        max_rank=None if max_rank is None else int(max_rank),
        backend=backend,
        diagnostics=diagnostics,
        within_tolerance=within_tolerance,
    )


def build_tensor_completion_result(
    *,
    method: str,
    completed_tensor: Sequence[float] | np.ndarray,
    iterations: int,
    converged: bool,
    mask: Optional[Sequence[float] | np.ndarray] = None,
    residual: Optional[float] = None,
    backend: str = "python",
) -> TensorCompletionResult:
    completed_array = np.asarray(completed_tensor, dtype=float)

    if mask is None:
        observed_fraction = 1.0
    else:
        mask_array = np.asarray(mask)
        observed_fraction = 0.0 if mask_array.size == 0 else float(np.mean(mask_array != 0))

    diagnostics = merge_diagnostics(
        dense_array_diagnostics(
            completed_array,
            name=f"{method}_completed_tensor",
            empty_code="HALA_TENSOR_COMPLETION_EMPTY",
            nonfinite_code="HALA_TENSOR_COMPLETION_NONFINITE",
        ),
        tensor_completion_diagnostics(
            method=method,
            converged=converged,
            iterations=iterations,
            residual=residual,
            observed_fraction=observed_fraction,
            backend=backend,
        ),
    )
    return TensorCompletionResult(
        method=method,
        completed_tensor=completed_array,
        iterations=int(iterations),
        converged=bool(converged),
        residual=None if residual is None else float(residual),
        observed_fraction=observed_fraction,
        backend=backend,
        diagnostics=diagnostics,
    )


__all__ = [
    "CPDecompositionResult",
    "CholeskyFactorizationResult",
    "DirectSolveResult",
    "EigenSolveResult",
    "IterativeSolveResult",
    "LeastSquaresResult",
    "LUFactorizationResult",
    "MatrixFunctionEvidence",
    "MatrixFunctionResult",
    "QRFactorizationResult",
    "TensorCompletionResult",
    "TTDecompositionResult",
    "TuckerDecompositionResult",
    "TruncatedSVDResult",
    "build_cp_decomposition_result",
    "build_cholesky_factorization_result",
    "build_direct_solve_result",
    "build_eigen_solve_result",
    "build_iterative_solve_result",
    "build_least_squares_result",
    "build_lu_factorization_result",
    "build_matrix_function_result",
    "build_qr_factorization_result",
    "build_tt_decomposition_result",
    "build_tensor_completion_result",
    "build_tucker_decomposition_result",
    "build_truncated_svd_result",
    "dense_array_diagnostics",
    "direct_solve_diagnostics",
    "least_squares_diagnostics",
    "matrix_function_diagnostics",
    "merge_diagnostics",
    "solver_diagnostics",
    "tensor_completion_diagnostics",
    "tensor_decomposition_diagnostics",
    "tt_decomposition_diagnostics",
]
