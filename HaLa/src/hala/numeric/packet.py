"""Phase 1 capability declaration assets for the numeric dense core."""

from __future__ import annotations

import ctypes
from dataclasses import dataclass, field, fields
from enum import Enum
from pathlib import Path
from typing import Any, Dict, Tuple

from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity


_NUMERIC_DENSE_CORE_KERNEL_SCOPE = (
    "sum",
    "asum",
    "nrm2",
    "dot",
    "copy",
    "fill",
    "scal",
    "axpy",
    "vadd",
    "vmul",
)

_NUMERIC_DENSE_CORE_BUFFER_CONTRACT = (
    "contiguous_float64_1d_views_only",
    "length_zero_accepts_null_data_pointer",
    "positive_length_requires_non_null_data_pointer",
    "negative_lengths_rejected",
    "dtype_must_be_float64",
    "binary_kernels_require_equal_lengths",
)

_NUMERIC_BLAS1_PYTHON_ENTRYPOINTS = (
    "hala.numeric.dense_vector_copy",
    "hala.numeric.dense_vector_fill",
    "hala.numeric.dense_vector_scal",
    "hala.numeric.dense_vector_axpy",
    "hala.numeric.dense_vector_vadd",
    "hala.numeric.dense_vector_vmul",
)

_NUMERIC_REDUCTION_PYTHON_ENTRYPOINTS = (
    "hala.numeric.dense_vector_sum",
    "hala.numeric.dense_vector_asum",
    "hala.numeric.dense_vector_nrm2",
    "hala.numeric.dense_vector_dot",
)

_NUMERIC_REDUCTION_COMPATIBILITY_ENTRYPOINTS = (
    "hala.numeric.Matrix.sum",
    "hala.numeric.Matrix.mean",
)

_NUMERIC_BLAS1_EXPECTED_EXPORTS = (
    ("copy", "hala_dense_vector_copy"),
    ("fill", "hala_dense_vector_fill"),
    ("scal", "hala_dense_vector_scal"),
    ("axpy", "hala_dense_vector_axpy"),
    ("vadd", "hala_dense_vector_vadd"),
    ("vmul", "hala_dense_vector_vmul"),
)

_NUMERIC_REDUCTION_EXPECTED_EXPORTS = (
    ("sum", "hala_dense_vector_sum"),
    ("asum", "hala_dense_vector_asum"),
    ("nrm2", "hala_dense_vector_nrm2"),
    ("dot", "hala_dense_vector_dot"),
)


class NumericSimdMode(str, Enum):
    AUTO = "auto"
    FORCE_SCALAR = "force_scalar"
    UNAVAILABLE = "unavailable"


@dataclass(frozen=True)
class NumericSimdState:
    mode: NumericSimdMode
    active_cpu_isa: str
    native_available: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NumericDenseCoreSurfaceContract:
    surface: str
    kernels: Tuple[str, ...]
    python_entrypoints: Tuple[str, ...]
    native_lane: str
    bridge_contract: str
    connected: bool
    native_library_loaded: bool
    native_bridge_ready: bool
    native_exports: Tuple[str, ...] = field(default_factory=tuple)
    missing_native_exports: Tuple[str, ...] = field(default_factory=tuple)
    compatibility_entrypoints: Tuple[str, ...] = field(default_factory=tuple)
    overlap_contract: str | None = None
    simd_modes: Tuple[str, ...] = field(default_factory=tuple)

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NumericDenseCorePacket:
    packet: str
    dtype_support: Tuple[str, ...]
    python_surface_layouts: Tuple[str, ...]
    native_vector_layouts: Tuple[str, ...]
    simd_dispatch: str
    simd_state: NumericSimdState
    smoke_tests: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    benchmark_targets: Tuple[str, ...] = field(default_factory=tuple)
    acceptance_entrypoints: Tuple[str, ...] = field(default_factory=tuple)
    optional_validation_lanes: Tuple[str, ...] = field(default_factory=tuple)
    kernel_scope: Tuple[str, ...] = field(default_factory=tuple)
    buffer_contract: Tuple[str, ...] = field(default_factory=tuple)
    surface_contracts: Tuple[NumericDenseCoreSurfaceContract, ...] = field(default_factory=tuple)

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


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


def _get_lib():
    try:
        from hala.backends._clib import get_lib as _lightweight_get_lib

        lib = _lightweight_get_lib()
        if lib is not None:
            return lib
    except Exception:
        pass

    try:
        from hala._c_bridge import _get_lib as _bridge_get_lib

        return _bridge_get_lib()
    except Exception:
        return None


def _collect_build_artifacts(patterns: Tuple[str, ...], build_dirs: Tuple[str, ...]) -> Tuple[str, ...]:
    project_root = Path(__file__).resolve().parents[3]
    artifacts = set()
    for directory_name in build_dirs:
        smoke_dir = project_root / directory_name
        for pattern in patterns:
            artifacts.update(path.name for path in smoke_dir.glob(pattern) if path.is_file())
    return tuple(sorted(artifacts))


def _smoke_tests() -> Tuple[str, ...]:
    return _collect_build_artifacts(
        patterns=("test_*",),
        build_dirs=("build_numeric_smoke", "build_numeric_agent"),
    )


def _benchmark_targets() -> Tuple[str, ...]:
    return _collect_build_artifacts(
        patterns=("benchmark_dense_core*",),
        build_dirs=("build_numeric_agent", "build_resume_verify_blas"),
    )


def _available_native_exports(
    expected_exports: Tuple[Tuple[str, str], ...],
) -> Tuple[Tuple[str, ...], Tuple[str, ...], bool]:
    lib = _get_lib()
    if lib is None:
        return (), tuple(name for name, _ in expected_exports), False

    available = []
    missing = []
    for public_name, symbol in expected_exports:
        if hasattr(lib, symbol):
            available.append(public_name)
        else:
            missing.append(public_name)
    return tuple(available), tuple(missing), True


def _blas1_surface_contract() -> NumericDenseCoreSurfaceContract:
    available, missing, native_library_loaded = _available_native_exports(_NUMERIC_BLAS1_EXPECTED_EXPORTS)
    return NumericDenseCoreSurfaceContract(
        surface="blas1",
        kernels=tuple(name for name, _ in _NUMERIC_BLAS1_EXPECTED_EXPORTS),
        python_entrypoints=_NUMERIC_BLAS1_PYTHON_ENTRYPOINTS,
        native_lane="csrc/numeric/blas1.cpp",
        bridge_contract=(
            "copy/fill/scal/axpy/vadd/vmul operate on contiguous float64 dense-vector views; "
            "fill and scal mutate the target in place, while copy/axpy/vadd/vmul allow exact "
            "aliasing but reject partial overlap"
        ),
        connected=True,
        native_library_loaded=native_library_loaded,
        native_bridge_ready=native_library_loaded and not missing,
        native_exports=available,
        missing_native_exports=missing,
        overlap_contract="fill_scal_in_place_exact_alias_ok_partial_overlap_rejected",
        simd_modes=(
            NumericSimdMode.AUTO.value,
            NumericSimdMode.FORCE_SCALAR.value,
        ),
    )


def _reduction_surface_contract() -> NumericDenseCoreSurfaceContract:
    available, missing, native_library_loaded = _available_native_exports(_NUMERIC_REDUCTION_EXPECTED_EXPORTS)
    return NumericDenseCoreSurfaceContract(
        surface="reduction",
        kernels=tuple(name for name, _ in _NUMERIC_REDUCTION_EXPECTED_EXPORTS),
        python_entrypoints=_NUMERIC_REDUCTION_PYTHON_ENTRYPOINTS,
        compatibility_entrypoints=_NUMERIC_REDUCTION_COMPATIBILITY_ENTRYPOINTS,
        native_lane="csrc/numeric/reduction.cpp",
        bridge_contract=(
            "contiguous float64 1-D Matrix.sum/mean plus hala_dense_vector_sum, "
            "hala_dense_vector_asum, hala_dense_vector_nrm2, and hala_dense_vector_dot route "
            "through the shared reduction bridge when all four reduction exports are present; "
            "axis-based or multi-dimensional reductions stay on the NumPy fallback"
        ),
        connected=True,
        native_library_loaded=native_library_loaded,
        native_bridge_ready=native_library_loaded and not missing,
        native_exports=available,
        missing_native_exports=missing,
        simd_modes=(
            NumericSimdMode.AUTO.value,
            NumericSimdMode.FORCE_SCALAR.value,
        ),
    )


def _surface_contract_diagnostics(
    surface_contracts: Tuple[NumericDenseCoreSurfaceContract, ...],
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics = []
    for contract in surface_contracts:
        if not contract.native_library_loaded:
            continue
        if contract.native_bridge_ready:
            continue

        diagnostics.append(
            DiagnosticRecord(
                code=f"HALA_NUMERIC_{contract.surface.upper()}_EXPORTS_INCOMPLETE",
                severity=DiagnosticSeverity.WARNING,
                message=(
                    f"{contract.surface} dense-core bridge is only partially exported from the native library"
                ),
                context={
                    "native_lane": contract.native_lane,
                    "missing_exports": contract.missing_native_exports,
                    "available_exports": contract.native_exports,
                },
            )
        )
    return tuple(diagnostics)


def numeric_simd_state() -> NumericSimdState:
    lib = _get_lib()
    if lib is None:
        diagnostics = (
            DiagnosticRecord(
                code="HALA_NUMERIC_SIMD_NATIVE_UNAVAILABLE",
                severity=DiagnosticSeverity.WARNING,
                message="numeric SIMD state is unavailable because no native library is loaded",
                context={},
            ),
        )
        return NumericSimdState(
            mode=NumericSimdMode.UNAVAILABLE,
            active_cpu_isa="unavailable",
            native_available=False,
            diagnostics=diagnostics,
        )

    try:
        lib.hala_numeric_active_cpu_isa.restype = ctypes.c_int
        lib.hala_numeric_get_simd_mode.restype = ctypes.c_int
        lib.hala_accel_cpu_isa_name.restype = ctypes.c_char_p

        mode_value = int(lib.hala_numeric_get_simd_mode())
        isa_value = int(lib.hala_numeric_active_cpu_isa())
        isa_name_raw = lib.hala_accel_cpu_isa_name(ctypes.c_int(isa_value))
        isa_name = isa_name_raw.decode("utf-8") if isa_name_raw else "unknown"

        mode = {
            0: NumericSimdMode.AUTO,
            1: NumericSimdMode.FORCE_SCALAR,
        }.get(mode_value, NumericSimdMode.UNAVAILABLE)

        diagnostics = []
        if mode == NumericSimdMode.FORCE_SCALAR:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_NUMERIC_SIMD_FORCE_SCALAR",
                    severity=DiagnosticSeverity.INFO,
                    message="numeric SIMD dispatch is pinned to scalar mode",
                    context={"active_cpu_isa": isa_name},
                )
            )

        return NumericSimdState(
            mode=mode,
            active_cpu_isa=isa_name,
            native_available=True,
            diagnostics=tuple(diagnostics),
        )
    except Exception:
        diagnostics = (
            DiagnosticRecord(
                code="HALA_NUMERIC_SIMD_QUERY_FAILED",
                severity=DiagnosticSeverity.WARNING,
                message="numeric SIMD state could not be queried from the native library",
                context={},
            ),
        )
        return NumericSimdState(
            mode=NumericSimdMode.UNAVAILABLE,
            active_cpu_isa="unknown",
            native_available=True,
            diagnostics=diagnostics,
        )


def set_numeric_simd_mode(mode: NumericSimdMode | str) -> NumericSimdState:
    resolved_mode = NumericSimdMode(mode)
    native_value = {
        NumericSimdMode.AUTO: 0,
        NumericSimdMode.FORCE_SCALAR: 1,
    }.get(resolved_mode)

    if native_value is None:
        raise ValueError(f"unsupported SIMD mode: {mode}")

    lib = _get_lib()
    if lib is None:
        return numeric_simd_state()

    lib.hala_numeric_set_simd_mode.argtypes = [ctypes.c_int]
    lib.hala_numeric_set_simd_mode(ctypes.c_int(native_value))
    return numeric_simd_state()


def numeric_dense_core_packet() -> NumericDenseCorePacket:
    simd_state = numeric_simd_state()
    smoke_tests = _smoke_tests()
    benchmark_targets = _benchmark_targets()
    surface_contracts = (
        _blas1_surface_contract(),
        _reduction_surface_contract(),
    )
    diagnostics = list(simd_state.diagnostics)

    if not smoke_tests:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_NUMERIC_SMOKE_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="no prebuilt numeric smoke binaries were found",
                context={},
            )
        )

    if not benchmark_targets:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_NUMERIC_BENCHMARK_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="no prebuilt dense-core benchmark target was found",
                context={"expected_target": "benchmark_dense_core"},
            )
        )

    diagnostics.extend(_surface_contract_diagnostics(surface_contracts))

    simd_dispatch = "native_query_unavailable"
    if simd_state.native_available:
        simd_dispatch = (
            "scalar_forced"
            if simd_state.mode == NumericSimdMode.FORCE_SCALAR
            else "dispatch_table_available"
        )

    return NumericDenseCorePacket(
        packet="P1-NUMERIC-001",
        dtype_support=("float64",),
        python_surface_layouts=("row_major", "column_major", "strided"),
        native_vector_layouts=("contiguous_1d",),
        simd_dispatch=simd_dispatch,
        simd_state=simd_state,
        smoke_tests=smoke_tests,
        diagnostics=tuple(diagnostics),
        benchmark_targets=benchmark_targets,
        acceptance_entrypoints=(
            "tests/numeric/test_reduction.cpp",
            "tests/numeric/test_blas1.cpp",
            "tests/numeric/test_dispatch.cpp",
            "csrc/numeric/hala_numeric_blas1_bridge_test.c",
            "csrc/numeric/hala_numeric_reduction_bridge_test.c",
            "tests/test_numeric.py::TestBlas1Surface",
            "tests/test_numeric.py::TestReductionSurface",
            "tests/numeric/benchmark_dense_core.cpp",
            "ops/scripts/run_phase1_reference_benchmark.ps1",
        ),
        optional_validation_lanes=(
            "tests/numeric/test_trusted_blas_parity.cpp",
        ),
        kernel_scope=_NUMERIC_DENSE_CORE_KERNEL_SCOPE,
        buffer_contract=_NUMERIC_DENSE_CORE_BUFFER_CONTRACT,
        surface_contracts=surface_contracts,
    )


__all__ = [
    "NumericDenseCoreSurfaceContract",
    "NumericDenseCorePacket",
    "NumericSimdMode",
    "NumericSimdState",
    "numeric_dense_core_packet",
    "numeric_simd_state",
    "set_numeric_simd_mode",
]
