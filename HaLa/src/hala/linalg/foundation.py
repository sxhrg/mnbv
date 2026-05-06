"""Foundation-freeze objects and acceptance assets for dense linear algebra."""

from __future__ import annotations

import ctypes
import json
from dataclasses import dataclass, fields, replace
from enum import Enum
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, Iterable, Mapping, Optional, Sequence, Tuple

import numpy as np

from hala._paths import hala_project_root, hala_resource_root
from hala.core.foundation import (
    BatchLayout,
    DenseDescriptor,
    DeviceBufferHandle,
    DeviceKind,
    DiagnosticRecord,
    DiagnosticSeverity,
    StorageOrder,
    describe_batch_layout,
    describe_dense,
    describe_device_buffer,
)
from hala.core.results import dense_array_diagnostics

from ._abi import (
    HALA_LINALG_FOUNDATION_NATIVE_SYMBOLS,
    HALA_LINALG_FROZEN_ASSET_NATIVE_SYMBOLS,
    load_dense_linalg_bridge,
    load_dense_linalg_frozen_asset_names,
    load_dense_linalg_frozen_asset_path,
    load_dense_linalg_frozen_asset_text,
)
from ._abi import (
    _HalaArray,
    _HalaLinalgLayoutDescriptor,
    _HalaLinalgMatrixPropertyArchive,
    _HalaLinalgResultValidationReport,
    _HalaLinalgWorkspaceBudgetTable,
    _numpy_to_hala_dtype,
    native_array_decref,
    native_array_from_numpy,
)


DENSE_LINALG_FOUNDATION_PACKET = "P1-LINALG-FOUNDATION-001"
DENSE_LINALG_FOUNDATION_STAGE = "foundation_freeze"
DENSE_LINALG_FOUNDATION_VERSION = "dense-linalg.foundation.v1"
_HALA_DENSE_LINALG_RUNTIME_ALIGNMENT = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
)
_HALA_DENSE_LINALG_REFERENCE_PROFILES = (
    "matlab_linear_algebra_workflow_reference",
    "eigen_blas_lapack_capability_threshold",
)
_DENSE_LINALG_RESULT_OBJECT_PACKAGE_KIND = "linear_algebra_result_object_package/result_object_pack"
_DENSE_LINALG_WORKSPACE_CACHE_PACKAGE_KIND = (
    "decomposition_workspace_cache_package/workspace_cache_pack"
)
_DENSE_LINALG_REGRESSION_SAMPLE_PACKAGE_KIND = (
    "sparse_tensor_regression_example_package/dense_linalg_sample_pack"
)
_NATIVE_DIAGNOSTIC_EMPTY = 1 << 0
_NATIVE_DIAGNOSTIC_NONFINITE = 1 << 1
_NATIVE_DIAGNOSTIC_BATCH_SAMPLE = 1 << 2
_NATIVE_DIAGNOSTIC_ILL_CONDITIONED = 1 << 3
_NATIVE_DIAGNOSTIC_DIMENSION_MISMATCH = 1 << 4
_NATIVE_DIAGNOSTIC_UNSUPPORTED_DTYPE = 1 << 5
_NATIVE_DIAGNOSTIC_VALIDATION_FAILED = 1 << 6
_NATIVE_DIAGNOSTIC_VALIDATION_PASSED = 1 << 7
_NATIVE_DIAGNOSTIC_RECOMMENDED_WORKSPACE = 1 << 8
_NATIVE_DIAGNOSTIC_NON_MATRIX_INPUT = 1 << 9
_NATIVE_DIAGNOSTIC_NULL_INPUT = 1 << 10
_HALA_ARRAY_FLAG_CONTIGUOUS = 1 << 1
_HALA_ARRAY_FLAG_F_CONTIGUOUS = 1 << 2
_HALA_ARRAY_FLAG_WRITEABLE = 1 << 3


def _normalized_lookup_token(value: Any) -> str:
    return str(value).strip().lower().replace("_", " ").replace("-", " ")


class DenseWorkspaceStrategy(str, Enum):
    AUTO = "auto"
    MINIMAL = "minimal"
    OPTIMAL = "optimal"
    USER_BUFFER = "user_buffer"


class DenseValidationMode(str, Enum):
    RECONSTRUCTION = "reconstruction"
    DIRECT_REFERENCE = "direct_reference"
    RESIDUAL = "residual"


def _native_validation_mode(value: int) -> DenseValidationMode:
    return {
        0: DenseValidationMode.RECONSTRUCTION,
        1: DenseValidationMode.DIRECT_REFERENCE,
        2: DenseValidationMode.RESIDUAL,
    }.get(int(value), DenseValidationMode.DIRECT_REFERENCE)


_NATIVE_PROPERTY_FLAG_NAMES = (
    (1 << 0, "square"),
    (1 << 1, "tall"),
    (1 << 2, "wide"),
    (1 << 3, "symmetric"),
    (1 << 4, "hermitian"),
    (1 << 5, "upper_triangular"),
    (1 << 6, "lower_triangular"),
    (1 << 7, "diagonal"),
    (1 << 8, "orthogonal_or_unitary"),
    (1 << 9, "positive_definite"),
    (1 << 10, "singular_or_rank_deficient"),
    (1 << 11, "ill_conditioned"),
    (1 << 12, "batched"),
)

_NATIVE_DIAGNOSTIC_FLAG_NAMES = {
    1 << 0: (
        "HALA_LINALG_ARCHIVE_EMPTY",
        DiagnosticSeverity.WARNING,
        "{name} is empty in the dense-linalg native foundation path",
    ),
    1 << 1: (
        "HALA_LINALG_ARCHIVE_NONFINITE",
        DiagnosticSeverity.WARNING,
        "{name} contains non-finite values in the dense-linalg native foundation path",
    ),
    1 << 2: (
        "HALA_LINALG_PROPERTY_ARCHIVE_BATCH_SAMPLE",
        DiagnosticSeverity.INFO,
        "{name} property archive summarizes the first dense batch sample",
    ),
    1 << 3: (
        "HALA_LINALG_ARCHIVE_ILL_CONDITIONED",
        DiagnosticSeverity.WARNING,
        "{name} exceeds the dense-linalg conditioning guidance",
    ),
    1 << 8: (
        "HALA_LINALG_WORKSPACE_REUSE_RECOMMENDED",
        DiagnosticSeverity.INFO,
        "recommended dense-linalg workspace exceeds the minimal scratch path",
    ),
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


def _workspace_record(kind: str, version_tag: str, payload: Any) -> Dict[str, Any]:
    return {
        "artifact_family": "dense_linalg",
        "artifact_kind": kind,
        "version_tag": version_tag,
        "payload": payload.to_dict(),
    }


def _diagnostic_key(record: DiagnosticRecord) -> Tuple[str, str, str, str]:
    context = json.dumps(
        _plain_value(dict(record.context)),
        sort_keys=True,
        ensure_ascii=True,
        default=str,
    )
    return (str(record.code), str(record.severity.value), str(record.message), context)


def _merge_unique_diagnostics(*groups: Iterable[DiagnosticRecord]) -> Tuple[DiagnosticRecord, ...]:
    records = []
    seen = set()
    for group in groups:
        if group is None:
            continue
        for record in group:
            key = _diagnostic_key(record)
            if key in seen:
                continue
            seen.add(key)
            records.append(record)
    return tuple(records)


def _merge_unique_workspace_records(
    *groups: Iterable[Mapping[str, Any]],
) -> Tuple[Dict[str, Any], ...]:
    records = []
    seen = set()
    for group in groups:
        if group is None:
            continue
        for record in group:
            kind = str(record.get("artifact_kind", "")).strip()
            key = kind or json.dumps(record, sort_keys=True, ensure_ascii=True, default=str)
            if key in seen:
                continue
            seen.add(key)
            records.append(dict(record))
    return tuple(records)


def _workspace_route_payload_map_for_package_records(
    sample_id: str,
    package_records: Mapping[str, Mapping[str, Any]],
    *,
    routes: Optional[Sequence["DenseLinalgWorkspaceRoute"]] = None,
) -> Dict[str, Dict[str, Any]]:
    sample_key = str(sample_id)
    payloads: Dict[str, Dict[str, Any]] = {}
    route_items = dense_linalg_workspace_routes() if routes is None else tuple(routes)
    for route in route_items:
        record = package_records.get(str(route.package_id))
        if record is None:
            continue
        payloads[route.route_id] = {
            "sample_id": sample_key,
            "route_id": route.route_id,
            "target": route.target,
            "entry_target": route.entry_target,
            "package_id": route.package_id,
            "required_objects": route.required_objects,
            "record": dict(record),
        }
    return payloads


def _project_root() -> Path:
    return hala_project_root(__file__)


def _asset_dir() -> Path:
    return hala_resource_root(__file__, "hala-linalg", "assets")


def _asset_path() -> Path:
    return _asset_dir() / "dense_linalg_foundation_freeze.json"


def _foundation_readiness_path() -> Path:
    return _asset_dir() / "dense_linalg_foundation_readiness.json"


def _acceptance_report_path() -> Path:
    return _asset_dir() / "dense_linalg_acceptance_report.json"


def _task_sheet_path() -> Path:
    return _asset_dir() / "dense_linalg_task_sheet.jsonl"


def _workspace_entry_dir() -> Path:
    return hala_resource_root(__file__, "hala-linalg", "workspace-entry")


def _workspace_entry_path() -> Path:
    return _workspace_entry_dir() / "dense_linalg_workspace_entry.json"


def _known_asset_paths() -> Dict[str, Path]:
    return {
        "foundation_packet": _asset_path(),
        "task_sheet": _task_sheet_path(),
        "acceptance_report": _acceptance_report_path(),
        "foundation_readiness": _foundation_readiness_path(),
        "workspace_entry": _workspace_entry_path(),
    }


def _project_relative_asset_path(path: str | Path) -> str:
    asset_path = Path(path)
    try:
        asset_path = asset_path.relative_to(_project_root())
    except ValueError:
        pass
    return asset_path.as_posix()


def _read_asset_text_from_file(asset_file: Path) -> Optional[str]:
    if not asset_file.exists():
        return None
    try:
        payload = asset_file.read_text(encoding="utf-8")
    except OSError:
        return None
    return payload or None
def _native_asset_symbol_presence(lib: Any) -> Dict[str, bool]:
    if lib is None:
        return {}
    return {
        asset_name: bool(getattr(lib, symbol, None) is not None)
        for asset_name, symbol in HALA_LINALG_FROZEN_ASSET_NATIVE_SYMBOLS.items()
    }


def _read_asset_text(asset_name: str, asset_file: Path) -> Optional[str]:
    if asset_name in HALA_LINALG_FROZEN_ASSET_NATIVE_SYMBOLS:
        native_payload = load_dense_linalg_frozen_asset_text(asset_name)
        if native_payload is not None:
            return native_payload
    return _read_asset_text_from_file(asset_file)


def _load_json_asset(asset_name: str, asset_file: Path) -> Dict[str, Any]:
    payload = _read_asset_text(asset_name, asset_file)
    if not payload:
        return {}
    return json.loads(payload)


def _load_jsonl(name: str) -> Tuple[Mapping[str, Any], ...]:
    asset_file = _asset_dir() / name
    asset_name = "task_sheet" if name == "dense_linalg_task_sheet.jsonl" else name
    payload = _read_asset_text(asset_name, asset_file)
    if not payload:
        return ()

    rows = []
    for line in payload.splitlines():
        line_payload = line.strip()
        if line_payload:
            rows.append(json.loads(line_payload))
    return tuple(rows)


def _shape_tuple(shape: Sequence[int]) -> Tuple[int, ...]:
    return tuple(int(dim) for dim in shape)


def _coerce_dense_input(value: Any) -> tuple[np.ndarray, str]:
    if getattr(value, "_is_sparse", False):
        return np.asarray(value.toarray()), "sparse_materialized"
    if hasattr(value, "toarray") and not isinstance(value, np.ndarray):
        return np.asarray(value.toarray()), "sparse_materialized"
    data = getattr(value, "data", None)
    if isinstance(data, np.ndarray):
        return np.asarray(data), type(value).__name__.lower()
    array = np.asarray(value)
    if array.dtype == object and not isinstance(value, (list, tuple)):
        raise TypeError("unable to normalize the input as a dense array")
    return array, "dense"


def _matrix_sample(array: np.ndarray) -> tuple[np.ndarray, Tuple[int, ...], Tuple[int, int]]:
    if array.ndim < 2:
        raise ValueError("dense linalg matrix contracts require at least rank-2 inputs")
    batch_shape = _shape_tuple(array.shape[:-2])
    matrix_shape = (int(array.shape[-2]), int(array.shape[-1]))
    if array.ndim == 2:
        return np.asarray(array), batch_shape, matrix_shape
    sample = np.asarray(array).reshape((-1, matrix_shape[0], matrix_shape[1]))[0]
    return sample, batch_shape, matrix_shape


def _max_abs(value: np.ndarray) -> float:
    if value.size == 0:
        return 0.0
    return float(np.max(np.abs(value)))


def _relative_error(delta: np.ndarray, reference: np.ndarray) -> float:
    if delta.size == 0:
        return 0.0
    delta_norm = float(np.linalg.norm(delta))
    reference_norm = float(np.linalg.norm(reference))
    if reference_norm == 0.0:
        return delta_norm
    return delta_norm / reference_norm


def _nonzero_bandwidth(matrix: np.ndarray, tol: float) -> tuple[int, int]:
    rows, cols = matrix.shape
    lower = 0
    upper = 0
    for row in range(rows):
        for col in range(cols):
            if abs(matrix[row, col]) > tol:
                lower = max(lower, row - col)
                upper = max(upper, col - row)
    return lower, upper


def _leading_dimension(array: np.ndarray) -> int:
    if array.ndim < 2:
        return int(array.size)
    itemsize = max(int(array.itemsize), 1)
    row_stride = int(abs(array.strides[-2]) // itemsize)
    column_stride = int(abs(array.strides[-1]) // itemsize)
    if array.flags.f_contiguous and not array.flags.c_contiguous:
        return column_stride
    if array.flags.c_contiguous:
        return row_stride
    return max(row_stride, column_stride)


def _native_foundation_function(symbol_key: str):
    lib = load_dense_linalg_bridge()
    if lib is None:
        return None
    symbol = HALA_LINALG_FOUNDATION_NATIVE_SYMBOLS.get(symbol_key)
    if not symbol:
        return None
    return getattr(lib, symbol, None)


def _decode_native_tag(value: Any, fallback: str) -> str:
    try:
        payload = bytes(value)
    except TypeError:
        return fallback
    decoded = payload.split(b"\0", 1)[0].decode("utf-8", errors="ignore").strip()
    return decoded or fallback


def _native_array_view_handle(
    value: Any,
) -> tuple[ctypes.POINTER(_HalaArray), np.ndarray, _HalaArray]:
    array_value = np.asarray(value)
    if array_value.ndim > 32:
        raise ValueError("dense-linalg native bridge supports at most 32 dimensions")

    metadata = _HalaArray()
    metadata.data = ctypes.c_void_p(int(array_value.__array_interface__["data"][0]))
    metadata.ndim = int(array_value.ndim)
    metadata.size = int(array_value.size)
    metadata.dtype = _numpy_to_hala_dtype(array_value.dtype)
    metadata.refcount = 1
    flags = 0
    if array_value.flags.c_contiguous:
        flags |= _HALA_ARRAY_FLAG_CONTIGUOUS
    if array_value.flags.f_contiguous:
        flags |= _HALA_ARRAY_FLAG_F_CONTIGUOUS
    if array_value.flags.writeable:
        flags |= _HALA_ARRAY_FLAG_WRITEABLE
    metadata.flags = flags
    metadata.base = None

    for axis, extent in enumerate(array_value.shape):
        metadata.shape[axis] = int(extent)
    for axis, stride in enumerate(array_value.strides):
        metadata.strides[axis] = int(stride)

    handle = ctypes.cast(ctypes.pointer(metadata), ctypes.POINTER(_HalaArray))
    return handle, array_value, metadata


def _native_layout_descriptor(array: np.ndarray) -> Optional[_HalaLinalgLayoutDescriptor]:
    function = _native_foundation_function("layout_descriptor")
    lib = load_dense_linalg_bridge()
    if lib is None or function is None:
        return None
    try:
        handle, _, _ = _native_array_view_handle(array)
    except (TypeError, ValueError):
        return None
    if not handle:
        return None

    result = _HalaLinalgLayoutDescriptor()
    function.argtypes = [
        ctypes.POINTER(_HalaArray),
        ctypes.POINTER(_HalaLinalgLayoutDescriptor),
    ]
    function.restype = ctypes.c_int32
    status = int(function(handle, ctypes.byref(result)))
    if status != 0:
        return None
    return result


@lru_cache(maxsize=1)
def _native_complex_validation_supported() -> bool:
    lib = load_dense_linalg_bridge()
    function = _native_foundation_function("validation_max_abs_diff")
    if lib is None or function is None:
        return False

    left_handle = None
    right_handle = None
    try:
        left_handle, _ = native_array_from_numpy(lib, np.array([1.0 + 2.0j], dtype=np.complex128))
        right_handle, _ = native_array_from_numpy(lib, np.array([0.0 + 0.0j], dtype=np.complex128))
        if not left_handle or not right_handle:
            return False
        function.argtypes = [ctypes.POINTER(_HalaArray), ctypes.POINTER(_HalaArray)]
        function.restype = ctypes.c_double
        measured = float(function(left_handle, right_handle))
        return bool(np.isfinite(measured) and measured > 2.0)
    except Exception:
        return False
    finally:
        native_array_decref(lib, right_handle)
        native_array_decref(lib, left_handle)


def _native_property_tags(property_flags: int) -> Tuple[str, ...]:
    return tuple(name for flag, name in _NATIVE_PROPERTY_FLAG_NAMES if int(property_flags) & int(flag))


def _native_archive_diagnostics(
    flags: int,
    *,
    name: str,
    batch_shape: Tuple[int, ...],
    condition_estimate: float,
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics = []
    for flag, (code, severity, message_template) in _NATIVE_DIAGNOSTIC_FLAG_NAMES.items():
        if flag in {(1 << 0), (1 << 1)}:
            continue
        if not int(flags) & int(flag):
            continue
        context: Dict[str, Any] = {}
        if flag == (1 << 2) and batch_shape:
            context["batch_shape"] = list(batch_shape)
        if flag == (1 << 3):
            context["condition_estimate"] = float(condition_estimate)
        diagnostics.append(
            DiagnosticRecord(
                code=code,
                severity=severity,
                message=message_template.format(name=name),
                context=context,
            )
        )
    return tuple(diagnostics)


def _native_workspace_diagnostics(flags: int, *, minimal: int, recommended: int) -> Tuple[DiagnosticRecord, ...]:
    diagnostics = []
    if int(flags) & (1 << 8):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_WORKSPACE_REUSE_RECOMMENDED",
                severity=DiagnosticSeverity.INFO,
                message="recommended dense-linalg workspace exceeds the minimal scratch path",
                context={
                    "minimal_workspace_bytes": int(minimal),
                    "recommended_workspace_bytes": int(recommended),
                },
            )
        )
    return tuple(diagnostics)


def _native_validation_reference_array(operation: str, result: Any) -> np.ndarray:
    if operation == "solve":
        return _extract_solution(result)
    if operation == "lstsq":
        return _extract_solution(result)
    if operation == "cholesky":
        return _extract_cholesky(result)
    if operation == "ldl":
        return np.diag(_extract_ldl(result)[1])
    if operation == "qr":
        return _extract_qr(result)[1]
    if operation == "svd":
        return np.diag(_extract_svd(result)[1])
    if operation in {"eig", "eigh"}:
        return np.diag(_extract_eig(result)[0])
    if operation == "lu":
        return _extract_lu(result)[2]
    if operation in {"expm", "logm", "sqrtm", "powm", "sinm", "cosm"}:
        return _extract_matrix_function_result(result)
    return _ensure_array(result)


def _native_validation_report(
    operation: str,
    matrix: np.ndarray,
    result: Any,
    *,
    rhs: Optional[np.ndarray],
    expected: Any,
) -> Optional[Tuple[_HalaLinalgResultValidationReport, int]]:
    lib = load_dense_linalg_bridge()
    if lib is None:
        return None
    if (operation not in {"eig", "eigh"} and np.iscomplexobj(matrix)) or (
        rhs is not None and np.iscomplexobj(rhs)
    ):
        return None

    views = []

    def register_handle(value: Any):
        if value is None:
            return None
        handle, buffer, metadata = _native_array_view_handle(value)
        views.append((buffer, metadata))
        return handle

    try:
        matrix_handle = register_handle(matrix)
        if not matrix_handle:
            return None

        report = _HalaLinalgResultValidationReport()
        if expected is not None:
            actual_array = _native_validation_reference_array(operation, result)
            expected_array = _ensure_array(expected)
            if (
                np.iscomplexobj(actual_array) or np.iscomplexobj(expected_array)
            ) and not _native_complex_validation_supported():
                return None
            function = _native_foundation_function("validation_reference")
            if function is None:
                return None
            operation_codes = {
                "lu": 0,
                "qr": 1,
                "cholesky": 2,
                "svd": 3,
                "eig": 4,
                "eigh": 4,
                "solve": 5,
                "lstsq": 6,
                "ldl": 7,
            }
            op_code = operation_codes.get(operation)
            if op_code is None:
                return None
            actual_handle = register_handle(actual_array)
            expected_handle = register_handle(expected_array)
            if not actual_handle or not expected_handle:
                return None
            function.argtypes = [
                ctypes.c_int32,
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaLinalgResultValidationReport),
            ]
            function.restype = ctypes.c_int32
            status = int(
                function(
                    ctypes.c_int32(op_code),
                    actual_handle,
                    expected_handle,
                    ctypes.byref(report),
                )
            )
            return report, status

        symbol_map = {
            "lu": "validation_lu",
            "qr": "validation_qr",
            "cholesky": "validation_cholesky",
            "ldl": "validation_ldl",
            "svd": "validation_svd",
            "eig": "validation_eig",
            "eigh": "validation_eigh",
            "solve": "validation_solve",
            "lstsq": "validation_lstsq",
        }
        symbol_key = symbol_map.get(operation)
        if symbol_key is None:
            return None
        function = _native_foundation_function(symbol_key)
        if function is None:
            return None

        if operation == "lu":
            permutation, lower, upper = _extract_lu(result)
            if any(np.iscomplexobj(item) for item in (permutation, lower, upper)):
                return None
            permutation_handle = register_handle(permutation)
            lower_handle = register_handle(lower)
            upper_handle = register_handle(upper)
            if not permutation_handle or not lower_handle or not upper_handle:
                return None
            function.argtypes = [
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaLinalgResultValidationReport),
            ]
            function.restype = ctypes.c_int32
            status = int(
                function(
                    matrix_handle,
                    permutation_handle,
                    lower_handle,
                    upper_handle,
                    ctypes.byref(report),
                )
            )
            return report, status

        if operation == "qr":
            q_value, r_value = _extract_qr(result)
            if np.iscomplexobj(q_value) or np.iscomplexobj(r_value):
                return None
            q_handle = register_handle(q_value)
            r_handle = register_handle(r_value)
            if not q_handle or not r_handle:
                return None
            function.argtypes = [
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaLinalgResultValidationReport),
            ]
            function.restype = ctypes.c_int32
            status = int(function(matrix_handle, q_handle, r_handle, ctypes.byref(report)))
            return report, status

        if operation == "cholesky":
            factor = _extract_cholesky(result)
            if np.iscomplexobj(factor):
                return None
            factor_handle = register_handle(factor)
            if not factor_handle:
                return None
            function.argtypes = [
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaLinalgResultValidationReport),
            ]
            function.restype = ctypes.c_int32
            status = int(function(matrix_handle, factor_handle, ctypes.byref(report)))
            return report, status

        if operation == "ldl":
            lower_value, diagonal_value = _extract_ldl(result)
            if np.iscomplexobj(lower_value) or np.iscomplexobj(diagonal_value):
                return None
            lower_handle = register_handle(lower_value)
            diagonal_handle = register_handle(diagonal_value)
            if not lower_handle or not diagonal_handle:
                return None
            function.argtypes = [
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaLinalgResultValidationReport),
            ]
            function.restype = ctypes.c_int32
            status = int(function(matrix_handle, lower_handle, diagonal_handle, ctypes.byref(report)))
            return report, status

        if operation == "svd":
            u_value, s_value, vt_value = _extract_svd(result)
            if any(np.iscomplexobj(item) for item in (u_value, s_value, vt_value)):
                return None
            u_handle = register_handle(u_value)
            s_handle = register_handle(s_value)
            vt_handle = register_handle(vt_value)
            if not u_handle or not s_handle or not vt_handle:
                return None
            function.argtypes = [
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaLinalgResultValidationReport),
            ]
            function.restype = ctypes.c_int32
            status = int(function(matrix_handle, u_handle, s_handle, vt_handle, ctypes.byref(report)))
            return report, status

        if operation in {"eig", "eigh"}:
            values, vectors = _extract_eig(result)
            if (
                np.iscomplexobj(matrix)
                or np.iscomplexobj(values)
                or np.iscomplexobj(vectors)
            ) and not _native_complex_validation_supported():
                return None
            values_handle = register_handle(values)
            vectors_handle = register_handle(vectors)
            if not values_handle or not vectors_handle:
                return None
            function.argtypes = [
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaLinalgResultValidationReport),
            ]
            function.restype = ctypes.c_int32
            status = int(function(matrix_handle, values_handle, vectors_handle, ctypes.byref(report)))
            return report, status

        if operation in {"solve", "lstsq"}:
            if rhs is None:
                return None
            solution = _extract_solution(result)
            if np.iscomplexobj(solution):
                return None
            rhs_handle = register_handle(rhs)
            solution_handle = register_handle(solution)
            if not rhs_handle or not solution_handle:
                return None
            function.argtypes = [
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaArray),
                ctypes.POINTER(_HalaLinalgResultValidationReport),
            ]
            function.restype = ctypes.c_int32
            status = int(function(matrix_handle, rhs_handle, solution_handle, ctypes.byref(report)))
            return report, status
    except (TypeError, ValueError):
        return None

    return None


def _native_validation_metrics(
    operation: str,
    report: _HalaLinalgResultValidationReport,
    *,
    expected: Any,
) -> Dict[str, float]:
    metrics: Dict[str, float] = {}
    if operation == "lu":
        metrics["reconstruction_error"] = float(report.reconstruction_error)
        metrics["lower_unit_diagonal_error"] = float(report.lower_unit_diagonal_error)
        metrics["upper_triangle_error"] = float(report.upper_triangle_error)
    elif operation == "qr":
        metrics["reconstruction_error"] = float(report.reconstruction_error)
        metrics["orthogonality_error"] = float(report.orthogonality_error)
    elif operation == "cholesky":
        metrics["reconstruction_error"] = float(report.reconstruction_error)
        metrics["triangular_error"] = float(report.triangular_error)
    elif operation == "ldl":
        metrics["reconstruction_error"] = float(report.reconstruction_error)
        metrics["lower_unit_diagonal_error"] = float(report.lower_unit_diagonal_error)
        metrics["triangular_error"] = float(report.triangular_error)
    elif operation == "svd":
        metrics["reconstruction_error"] = float(report.reconstruction_error)
        metrics["left_orthogonality_error"] = float(report.left_orthogonality_error)
        metrics["right_orthogonality_error"] = float(report.right_orthogonality_error)
    elif operation == "eig":
        metrics["eigen_residual"] = float(report.eigen_residual)
    elif operation == "eigh":
        metrics["eigen_residual"] = float(report.eigen_residual)
        metrics["vector_orthogonality_error"] = float(report.vector_orthogonality_error)
    elif operation in {"solve", "lstsq"}:
        metrics["residual_norm"] = float(report.residual_norm)
    else:
        metrics["direct_error"] = float(report.relative_diff)

    if expected is not None:
        metrics["reference_error"] = float(report.reference_error)
    return metrics


def _native_validation_diagnostics(
    flags: int,
    *,
    operation: str,
    metrics: Mapping[str, float],
    thresholds: Mapping[str, float],
    status: int,
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics = []
    if int(flags) & _NATIVE_DIAGNOSTIC_DIMENSION_MISMATCH:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_VALIDATION_DIMENSION_MISMATCH",
                severity=DiagnosticSeverity.WARNING,
                message=f"{operation} validation payload does not satisfy the frozen dense-linalg shape contract",
                context={"status": int(status)},
            )
        )
    if int(flags) & _NATIVE_DIAGNOSTIC_NON_MATRIX_INPUT:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_VALIDATION_NON_MATRIX_INPUT",
                severity=DiagnosticSeverity.WARNING,
                message=f"{operation} validation requires matrix-shaped dense inputs",
                context={"status": int(status)},
            )
        )
    if int(flags) & _NATIVE_DIAGNOSTIC_NULL_INPUT:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_VALIDATION_NULL_INPUT",
                severity=DiagnosticSeverity.WARNING,
                message=f"{operation} validation received a null input in the dense-linalg native path",
                context={"status": int(status)},
            )
        )
    if int(flags) & _NATIVE_DIAGNOSTIC_UNSUPPORTED_DTYPE:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_VALIDATION_UNSUPPORTED_DTYPE",
                severity=DiagnosticSeverity.WARNING,
                message=f"{operation} validation dtype is unsupported by the dense-linalg native path",
                context={"status": int(status)},
            )
        )
    if int(flags) & _NATIVE_DIAGNOSTIC_VALIDATION_FAILED:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_VALIDATION_FAILED",
                severity=DiagnosticSeverity.WARNING,
                message=f"{operation} validation exceeds the frozen dense-linalg thresholds",
                context={
                    "metrics": {key: float(value) for key, value in metrics.items()},
                    "thresholds": {key: float(value) for key, value in thresholds.items()},
                    "status": int(status),
                },
            )
        )
    elif int(flags) & _NATIVE_DIAGNOSTIC_VALIDATION_PASSED:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_VALIDATION_PASSED",
                severity=DiagnosticSeverity.INFO,
                message=f"{operation} validation satisfies the frozen dense-linalg thresholds",
                context={
                    "metrics": {key: float(value) for key, value in metrics.items()},
                    "status": int(status),
                },
            )
        )
    return tuple(diagnostics)


def _native_matrix_property_archive(
    array: np.ndarray,
    *,
    tol: float,
) -> Optional[_HalaLinalgMatrixPropertyArchive]:
    function = _native_foundation_function("matrix_property_archive")
    lib = load_dense_linalg_bridge()
    if lib is None or function is None:
        return None
    try:
        handle, _, _ = _native_array_view_handle(array)
    except (TypeError, ValueError):
        return None
    if not handle:
        return None

    result = _HalaLinalgMatrixPropertyArchive()
    function.argtypes = [
        ctypes.POINTER(_HalaArray),
        ctypes.c_double,
        ctypes.POINTER(_HalaLinalgMatrixPropertyArchive),
    ]
    function.restype = ctypes.c_int32
    status = int(function(handle, ctypes.c_double(float(tol)), ctypes.byref(result)))
    if status != 0:
        return None
    return result


def _native_workspace_budget_table(
    operation: str,
    matrix: np.ndarray,
    *,
    rhs: Optional[np.ndarray],
    strategy_code: int,
) -> Optional[_HalaLinalgWorkspaceBudgetTable]:
    function = _native_foundation_function("workspace_budget_table")
    lib = load_dense_linalg_bridge()
    if lib is None or function is None:
        return None
    if operation == "ldl" and _native_foundation_function("validation_ldl") is None:
        return None

    operation_codes = {
        "lu": 0,
        "qr": 1,
        "cholesky": 2,
        "svd": 3,
        "eig": 4,
        "eigh": 4,
        "solve": 5,
        "lstsq": 6,
        "ldl": 7,
    }
    op_code = operation_codes.get(operation)
    if op_code is None:
        return None

    try:
        matrix_handle, _, _ = _native_array_view_handle(matrix)
        rhs_handle = None
        if rhs is not None:
            rhs_handle, _, _ = _native_array_view_handle(rhs)
    except (TypeError, ValueError):
        return None

    if not matrix_handle:
        return None

    result = _HalaLinalgWorkspaceBudgetTable()
    function.argtypes = [
        ctypes.c_int32,
        ctypes.POINTER(_HalaArray),
        ctypes.POINTER(_HalaArray),
        ctypes.c_int32,
        ctypes.POINTER(_HalaLinalgWorkspaceBudgetTable),
    ]
    function.restype = ctypes.c_int32
    status = int(
        function(
            ctypes.c_int32(op_code),
            matrix_handle,
            rhs_handle,
            ctypes.c_int32(strategy_code),
            ctypes.byref(result),
        )
    )
    if status != 0:
        return None
    return result


def _native_workspace_budget_bytes(
    operation: str,
    m: int,
    n: int,
    nrhs: int,
    strategy: DenseWorkspaceStrategy,
) -> Optional[int]:
    lib = load_dense_linalg_bridge()
    if lib is None:
        return None

    symbol = HALA_LINALG_FOUNDATION_NATIVE_SYMBOLS["workspace_budget"]
    native_function = getattr(lib, symbol, None)
    if native_function is None:
        return None
    if operation == "ldl" and _native_foundation_function("validation_ldl") is None:
        return None

    operation_codes = {
        "lu": 0,
        "qr": 1,
        "cholesky": 2,
        "svd": 3,
        "eig": 4,
        "eigh": 4,
        "solve": 5,
        "lstsq": 6,
        "ldl": 7,
    }
    strategy_codes = {
        DenseWorkspaceStrategy.AUTO: 0,
        DenseWorkspaceStrategy.MINIMAL: 1,
        DenseWorkspaceStrategy.OPTIMAL: 2,
        DenseWorkspaceStrategy.USER_BUFFER: 3,
    }

    op_code = operation_codes.get(operation)
    if op_code is None:
        return None

    native_function.argtypes = [
        ctypes.c_int32,
        ctypes.c_int64,
        ctypes.c_int64,
        ctypes.c_int64,
        ctypes.c_int32,
    ]
    native_function.restype = ctypes.c_uint64
    return int(
        native_function(
            ctypes.c_int32(op_code),
            ctypes.c_int64(int(m)),
            ctypes.c_int64(int(n)),
            ctypes.c_int64(int(max(nrhs, 1))),
            ctypes.c_int32(strategy_codes[strategy]),
        )
    )


def _fallback_workspace_budget_bytes(
    operation: str,
    m: int,
    n: int,
    nrhs: int,
    itemsize: int,
    strategy: DenseWorkspaceStrategy,
) -> int:
    k_value = min(m, n)
    base_elements = {
        "lu": m * n,
        "qr": m * n + k_value,
        "cholesky": n * n,
        "ldl": n * n + n,
        "svd": m * n + m * m + n * n,
        "eig": 3 * n * n,
        "eigh": 3 * n * n,
        "solve": m * n + n * max(nrhs, 1),
        "lstsq": m * n + k_value + n * max(nrhs, 1),
    }.get(operation, m * n)

    multiplier = 2 if strategy == DenseWorkspaceStrategy.OPTIMAL else 1
    return int(base_elements * multiplier * itemsize)


def _workspace_budget_bytes(
    operation: str,
    m: int,
    n: int,
    nrhs: int,
    itemsize: int,
    strategy: DenseWorkspaceStrategy,
) -> int:
    native_value = _native_workspace_budget_bytes(operation, m, n, nrhs, strategy)
    if native_value is not None and native_value > 0:
        return native_value
    return _fallback_workspace_budget_bytes(operation, m, n, nrhs, itemsize, strategy)


def _result_storage_bytes(operation: str, m: int, n: int, nrhs: int, itemsize: int) -> int:
    k_value = min(m, n)
    result_elements = {
        "lu": m * n + m * n + m * m + k_value,
        "qr": m * m + m * n,
        "cholesky": n * n,
        "ldl": n * n + n,
        "svd": m * m + k_value + n * n,
        "eig": 2 * n + n * n,
        "eigh": n + n * n,
        "solve": n * max(nrhs, 1),
        "lstsq": n * max(nrhs, 1) + max(nrhs, 1) + k_value,
    }.get(operation, m * n)
    return int(result_elements * itemsize)


class _DenseAcceptanceSparseAdapter:
    _is_sparse = True

    def __init__(self, value: np.ndarray, *, storage_kind: str):
        self._array = np.asarray(value, dtype=np.float64)
        self.storage_kind = str(storage_kind)
        self.format = str(storage_kind)

    def toarray(self) -> np.ndarray:
        return np.asarray(self._array)


def _acceptance_input_object(value: np.ndarray, input_kind: Optional[str]) -> Any:
    resolved_kind = str(input_kind or "dense")
    array_value = np.asarray(value, dtype=np.float64)
    if resolved_kind == "dense":
        return array_value
    if resolved_kind == "sparse_csr_materialized":
        return _DenseAcceptanceSparseAdapter(array_value, storage_kind="csr")
    if resolved_kind == "sparse_csc_materialized":
        return _DenseAcceptanceSparseAdapter(array_value, storage_kind="csc")
    if resolved_kind == "sparse_coo_materialized":
        return _DenseAcceptanceSparseAdapter(array_value, storage_kind="coo")
    raise ValueError(f"unsupported dense-linalg acceptance input kind: {resolved_kind}")


@dataclass(frozen=True)
class DenseAcceptanceCase:
    case_id: str
    stage: str
    scenario: str
    operation: str
    matrix: Tuple[Tuple[float, ...], ...]
    rhs: Optional[Tuple[float, ...]]
    expected_tags: Tuple[str, ...]
    thresholds: Mapping[str, float]
    workflow_lanes: Tuple[str, ...]
    public: bool
    matrix_input_kind: str = "dense"
    rhs_input_kind: Optional[str] = None
    reference_profile: Optional[str] = None

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("acceptance_case", DENSE_LINALG_FOUNDATION_VERSION, self)

    def matrix_array(self) -> np.ndarray:
        return np.asarray(self.matrix, dtype=np.float64)

    def rhs_array(self) -> Optional[np.ndarray]:
        if self.rhs is None:
            return None
        return np.asarray(self.rhs, dtype=np.float64)

    def matrix_input(self) -> Any:
        return _acceptance_input_object(self.matrix_array(), self.matrix_input_kind)

    def rhs_input(self) -> Optional[Any]:
        rhs = self.rhs_array()
        if rhs is None:
            return None
        return _acceptance_input_object(rhs, self.rhs_input_kind)


@dataclass(frozen=True)
class DenseLayoutDescriptor:
    version_tag: str
    name: Optional[str]
    source_kind: str
    batch_shape: Tuple[int, ...]
    matrix_shape: Tuple[int, int]
    dense_descriptor: DenseDescriptor
    batch_layout: Optional[BatchLayout]
    device_buffer: DeviceBufferHandle
    leading_dimension: int
    transpose_ready: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("layout_descriptor", self.version_tag, self)


@dataclass(frozen=True)
class DenseMatrixPropertyArchive:
    version_tag: str
    name: Optional[str]
    source_kind: str
    batch_shape: Tuple[int, ...]
    matrix_shape: Tuple[int, int]
    dtype: str
    property_tags: Tuple[str, ...]
    layout: DenseLayoutDescriptor
    symmetry_error: float
    hermitian_error: float
    orthogonality_error: float
    lower_bandwidth: int
    upper_bandwidth: int
    diagonal_min_abs: float
    diagonal_max_abs: float
    numerical_rank: int
    condition_estimate: float
    frobenius_norm: float
    one_norm: float
    infinity_norm: float
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("matrix_property_archive", self.version_tag, self)


@dataclass(frozen=True)
class DenseWorkspaceBudgetEntry:
    name: str
    category: str
    bytes: int
    reusable: bool
    shared_allocator_group: Optional[str]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DenseWorkspaceBudgetTable:
    version_tag: str
    operation: str
    algorithm: str
    matrix_shape: Tuple[int, int]
    rhs_shape: Optional[Tuple[int, ...]]
    strategy: DenseWorkspaceStrategy
    source_kind: str
    entries: Tuple[DenseWorkspaceBudgetEntry, ...]
    minimal_workspace_bytes: int
    recommended_workspace_bytes: int
    peak_workspace_bytes: int
    result_storage_bytes: int
    reusable_workspace_bytes: int
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("workspace_budget_table", self.version_tag, self)


@dataclass(frozen=True)
class DenseResultValidationReport:
    version_tag: str
    operation: str
    method: str
    validation_mode: DenseValidationMode
    input_shape: Tuple[int, ...]
    rhs_shape: Optional[Tuple[int, ...]]
    metrics: Mapping[str, float]
    thresholds: Mapping[str, float]
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("result_validation_report", self.version_tag, self)


@dataclass(frozen=True)
class DenseLinalgFoundationPacket:
    packet: str
    stage: str
    version_semantics: str
    frozen_objects: Tuple[str, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_only_capabilities: Tuple[str, ...]
    capability_contracts: Tuple["DenseLinalgCapabilityContract", ...]
    workflows_served: Tuple[Mapping[str, Any], ...]
    formal_objects: Tuple["DenseLinalgFormalObject", ...]
    workflows: Tuple["DenseLinalgWorkflowContract", ...]
    acceptance_gates: Tuple["DenseLinalgAcceptanceGate", ...]
    template_assets: Tuple["DenseLinalgTemplateAsset", ...]
    stage_deliverables: Tuple["DenseLinalgStageDeliverable", ...]
    workspace_entry_id: str
    workspace_entry_asset: str
    workspace_entry_routes: Tuple["DenseLinalgWorkspaceRoute", ...]
    external_bridges: Tuple["DenseLinalgExternalBridgePlan", ...]
    task_sheet: Tuple["DenseLinalgTaskSheetEntry", ...]
    shared_foundation_alignment: Mapping[str, str]
    shared_writeback_items: Tuple["DenseLinalgSharedWritebackItem", ...]
    acceptance_thresholds: Mapping[str, Any]
    acceptance_cases: Tuple[DenseAcceptanceCase, ...]
    asset_paths: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    hardware_evaluation_lanes: Tuple[str, ...]
    external_bridge_policy: Mapping[str, str]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("foundation_packet", self.version_semantics, self)


class DenseLinalgCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class DenseLinalgGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


@dataclass(frozen=True)
class DenseLinalgCapabilityContract:
    capability_id: str
    display_name: str
    commitment: DenseLinalgCommitmentLevel
    current_stage: str
    promotion_stage: str
    status: str
    workflow_lanes: Tuple[str, ...]
    shared_foundation_dependencies: Tuple[str, ...]
    whole_machine_entry_required: bool
    notes: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DenseLinalgFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: DenseLinalgCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DenseLinalgWorkflowContract:
    workflow_id: str
    display_name: str
    status: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    entrypoints: Tuple[str, ...]
    commitment: DenseLinalgCommitmentLevel
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DenseLinalgAcceptanceGate:
    gate_id: str
    dimension: DenseLinalgGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DenseLinalgGateEvaluation:
    gate: DenseLinalgAcceptanceGate
    measured_value: float
    passed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DenseLinalgTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: DenseLinalgCommitmentLevel
    reference_profile: str
    public_example: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DenseLinalgStageDeliverable:
    deliverable_id: str
    deliverable_kind: str
    asset_path: str
    commitment: DenseLinalgCommitmentLevel
    stage: str
    summary: str
    workflow_bindings: Tuple[str, ...]
    evidence_objects: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DenseLinalgWorkspaceRoute:
    route_id: str
    target: str
    entry_target: str
    package_id: str
    required_objects: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DenseLinalgExternalBridgePlan:
    bridge_id: str
    reference_project: str
    scope: Tuple[str, ...]
    active_stage: str
    replacement_stage: str
    replacement_plan: str
    exit_condition: str
    commitment: DenseLinalgCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DenseLinalgExternalBridgePolicy:
    bridge_key: str
    policy: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DenseLinalgSharedWritebackItem:
    item_id: str
    item_kind: str
    destination_asset: str
    shared_foundation_area: str
    source_assets: Tuple[str, ...]
    reused_by_workflows: Tuple[str, ...]
    freeze_requirement: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DenseLinalgTaskSheetEntry:
    task_id: str
    title: str
    scenario: str
    primary_role: str
    workflow_lanes: Tuple[str, ...]
    operations: Tuple[str, ...]
    asset_paths: Tuple[str, ...]
    required_outputs: Tuple[str, ...]
    acceptance_case_ids: Tuple[str, ...]
    status: str
    version_tag: str
    version_trace: Tuple[Mapping[str, Any], ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DenseLinalgWorkflowBundle:
    workflow_id: str
    display_name: str
    operation: str
    sample_id: str
    result_object_pack: Optional["DenseLinalgResultObjectPack"]
    workspace_cache_pack: Optional["DenseLinalgWorkspaceCachePack"]
    integration_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = DENSE_LINALG_FOUNDATION_VERSION
    asset_path: str = "linear_algebra_result_object_package/workflow_bundle"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("dense_linalg_workflow_bundle", self.version_tag, self)


@dataclass(frozen=True)
class DenseLinalgResultObjectPack:
    pack_id: str
    sample_id: str
    operation: str
    primary_result_name: str
    primary_result_shape: Tuple[int, ...]
    primary_result_preview: Tuple[Tuple[float, ...], ...]
    layout_descriptor: DenseLayoutDescriptor
    matrix_property_archive: DenseMatrixPropertyArchive
    workspace_budget_table: DenseWorkspaceBudgetTable
    result_validation_report: DenseResultValidationReport
    workspace_targets: Tuple[str, ...]
    workflow_bindings: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = DENSE_LINALG_FOUNDATION_VERSION
    asset_path: str = "linear_algebra_result_object_package/result_object_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def formal_object_records(self) -> Tuple[Dict[str, Any], ...]:
        return (
            self.matrix_property_archive.to_workspace_record(),
            self.layout_descriptor.to_workspace_record(),
            self.workspace_budget_table.to_workspace_record(),
            self.result_validation_report.to_workspace_record(),
        )

    def formal_object_record_map(self) -> Dict[str, Dict[str, Any]]:
        return {
            str(item["artifact_kind"]): item
            for item in self.formal_object_records()
            if str(item.get("artifact_kind", "")).strip()
        }

    def formal_object_record(self, object_id: str) -> Optional[Dict[str, Any]]:
        return self.formal_object_record_map().get(str(object_id))

    def package_record_map(self) -> Dict[str, Dict[str, Any]]:
        return {
            _DENSE_LINALG_RESULT_OBJECT_PACKAGE_KIND: self.to_workspace_record(),
        }

    def package_records(self) -> Tuple[Dict[str, Any], ...]:
        return tuple(self.package_record_map().values())

    def package_record(self, package_id: str) -> Optional[Dict[str, Any]]:
        return self.package_record_map().get(str(package_id))

    def route_payload_map(self) -> Dict[str, Dict[str, Any]]:
        return _workspace_route_payload_map_for_package_records(
            self.sample_id,
            self.package_record_map(),
        )

    def route_payload(self, route_id: str) -> Optional[Dict[str, Any]]:
        return self.route_payload_map().get(str(route_id))

    def route_payload_for_target(self, target: str) -> Optional[Dict[str, Any]]:
        route = hala_dense_linalg_workspace_route_for_target(target)
        if route is None:
            return None
        return self.route_payload(route.route_id)

    def route_payload_for_package(self, package_id: str) -> Optional[Dict[str, Any]]:
        route = hala_dense_linalg_workspace_route_for_package(package_id)
        if route is None:
            return None
        return self.route_payload(route.route_id)

    def route_payloads(self) -> Tuple[Dict[str, Any], ...]:
        return tuple(self.route_payload_map().values())

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("dense_linalg_result_object_pack", self.version_tag, self)


@dataclass(frozen=True)
class DenseLinalgWorkspaceCachePack:
    pack_id: str
    sample_id: str
    operation: str
    strategy: DenseWorkspaceStrategy
    hardware_lane: str
    reusable_allocator_group: str
    layout_descriptor: DenseLayoutDescriptor
    matrix_property_archive: DenseMatrixPropertyArchive
    workspace_budget_table: DenseWorkspaceBudgetTable
    result_validation_report: DenseResultValidationReport
    workspace_targets: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = DENSE_LINALG_FOUNDATION_VERSION
    asset_path: str = "decomposition_workspace_cache_package/workspace_cache_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def formal_object_records(self) -> Tuple[Dict[str, Any], ...]:
        return (
            self.matrix_property_archive.to_workspace_record(),
            self.layout_descriptor.to_workspace_record(),
            self.workspace_budget_table.to_workspace_record(),
            self.result_validation_report.to_workspace_record(),
        )

    def formal_object_record_map(self) -> Dict[str, Dict[str, Any]]:
        return {
            str(item["artifact_kind"]): item
            for item in self.formal_object_records()
            if str(item.get("artifact_kind", "")).strip()
        }

    def formal_object_record(self, object_id: str) -> Optional[Dict[str, Any]]:
        return self.formal_object_record_map().get(str(object_id))

    def package_record_map(self) -> Dict[str, Dict[str, Any]]:
        return {
            _DENSE_LINALG_WORKSPACE_CACHE_PACKAGE_KIND: self.to_workspace_record(),
        }

    def package_records(self) -> Tuple[Dict[str, Any], ...]:
        return tuple(self.package_record_map().values())

    def package_record(self, package_id: str) -> Optional[Dict[str, Any]]:
        return self.package_record_map().get(str(package_id))

    def route_payload_map(self) -> Dict[str, Dict[str, Any]]:
        return _workspace_route_payload_map_for_package_records(
            self.sample_id,
            self.package_record_map(),
        )

    def route_payload(self, route_id: str) -> Optional[Dict[str, Any]]:
        return self.route_payload_map().get(str(route_id))

    def route_payload_for_target(self, target: str) -> Optional[Dict[str, Any]]:
        route = hala_dense_linalg_workspace_route_for_target(target)
        if route is None:
            return None
        return self.route_payload(route.route_id)

    def route_payload_for_package(self, package_id: str) -> Optional[Dict[str, Any]]:
        route = hala_dense_linalg_workspace_route_for_package(package_id)
        if route is None:
            return None
        return self.route_payload(route.route_id)

    def route_payloads(self) -> Tuple[Dict[str, Any], ...]:
        return tuple(self.route_payload_map().values())

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("dense_linalg_workspace_cache_pack", self.version_tag, self)


@dataclass(frozen=True)
class DenseLinalgRegressionSamplePack:
    pack_id: str
    sample_id: str
    scenario: str
    workflow_id: str
    reference_profile: str
    public: bool
    workflow_bundles: Tuple[DenseLinalgWorkflowBundle, ...]
    result_object_pack: DenseLinalgResultObjectPack
    cache_pack: DenseLinalgWorkspaceCachePack
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = DENSE_LINALG_FOUNDATION_VERSION
    asset_path: str = "sparse_tensor_regression_example_package/dense_linalg_sample_pack"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def formal_object_records(self) -> Tuple[Dict[str, Any], ...]:
        return _merge_unique_workspace_records(
            self.result_object_pack.formal_object_records(),
            self.cache_pack.formal_object_records(),
        )

    def formal_object_record_map(self) -> Dict[str, Dict[str, Any]]:
        return {
            str(item["artifact_kind"]): item
            for item in self.formal_object_records()
            if str(item.get("artifact_kind", "")).strip()
        }

    def formal_object_record(self, object_id: str) -> Optional[Dict[str, Any]]:
        return self.formal_object_record_map().get(str(object_id))

    def package_record_map(self) -> Dict[str, Dict[str, Any]]:
        package_records = {}
        package_records.update(self.result_object_pack.package_record_map())
        package_records.update(self.cache_pack.package_record_map())
        package_records[_DENSE_LINALG_REGRESSION_SAMPLE_PACKAGE_KIND] = self.to_workspace_record()
        return package_records

    def package_records(self) -> Tuple[Dict[str, Any], ...]:
        return tuple(self.package_record_map().values())

    def package_record(self, package_id: str) -> Optional[Dict[str, Any]]:
        return self.package_record_map().get(str(package_id))

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("dense_linalg_regression_sample_pack", self.version_tag, self)


@dataclass(frozen=True)
class DenseLinalgAcceptanceEvaluation:
    case: DenseAcceptanceCase
    sample_pack: DenseLinalgRegressionSamplePack
    missing_property_tags: Tuple[str, ...]
    validation_ratio: float
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DenseLinalgAcceptanceReport:
    report_id: str
    evaluations: Tuple[DenseLinalgAcceptanceEvaluation, ...]
    gate_evaluations: Tuple[DenseLinalgGateEvaluation, ...]
    metrics: Mapping[str, float]
    public_case_count: int
    passed_case_count: int
    failed_case_ids: Tuple[str, ...]
    gate_statuses: Mapping[str, bool]
    diagnostics: Tuple[DiagnosticRecord, ...]
    passed: bool
    version_tag: str = DENSE_LINALG_FOUNDATION_VERSION
    asset_path: str = "sparse_tensor_regression_example_package/acceptance_report"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("dense_linalg_acceptance_report", self.version_tag, self)


@dataclass(frozen=True)
class DenseLinalgWorkspaceEntry:
    entry_id: str
    foundation_packet: DenseLinalgFoundationPacket
    foundation_packet_asset: str
    task_sheet_asset: str
    workspace_asset_path: str
    status: str
    ready: bool
    route_count: int
    public_sample_count: int
    formal_object_ids: Tuple[str, ...]
    formal_objects: Tuple[DenseLinalgFormalObject, ...]
    capability_contract_ids: Tuple[str, ...]
    capability_contracts: Tuple[DenseLinalgCapabilityContract, ...]
    shared_writeback_item_ids: Tuple[str, ...]
    shared_writeback_items: Tuple[DenseLinalgSharedWritebackItem, ...]
    task_ids: Tuple[str, ...]
    task_sheet_entries: Tuple[DenseLinalgTaskSheetEntry, ...]
    regression_sample_ids: Tuple[str, ...]
    regression_samples: Tuple[DenseLinalgRegressionSamplePack, ...]
    acceptance_gate_ids: Tuple[str, ...]
    acceptance_case_ids: Tuple[str, ...]
    supported_package_kinds: Tuple[str, ...]
    acceptance_report: DenseLinalgAcceptanceReport
    acceptance_report_asset: str
    foundation_readiness: "DenseLinalgFoundationReadiness"
    foundation_readiness_asset: str
    integration_targets: Tuple[str, ...]
    workspace_routes: Tuple[DenseLinalgWorkspaceRoute, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = DENSE_LINALG_FOUNDATION_VERSION
    resource_asset_path: str = "rsrc/hala-linalg/workspace-entry/dense_linalg_workspace_entry.json"
    asset_path: str = "desktop_shell.workspace/dense_linalg_workspace_entry"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def formal_object_record_map_for_sample(self, sample_id: str) -> Dict[str, Dict[str, Any]]:
        sample_key = str(sample_id)
        sample_pack = next(
            (item for item in self.regression_samples if item.sample_id == sample_key),
            None,
        )
        if sample_pack is None:
            return {}

        formal_records = sample_pack.formal_object_record_map()
        if not self.formal_object_ids:
            return formal_records
        return {
            object_id: formal_records[object_id]
            for object_id in self.formal_object_ids
            if object_id in formal_records
        }

    def formal_object_records_for_sample(self, sample_id: str) -> Tuple[Dict[str, Any], ...]:
        record_map = self.formal_object_record_map_for_sample(sample_id)
        if not self.formal_object_ids:
            return tuple(record_map.values())
        return tuple(
            record_map[object_id]
            for object_id in self.formal_object_ids
            if object_id in record_map
        )

    def formal_object_record_for_sample(
        self,
        sample_id: str,
        object_id: str,
    ) -> Optional[Dict[str, Any]]:
        return self.formal_object_record_map_for_sample(sample_id).get(str(object_id))

    def package_record_map_for_sample(self, sample_id: str) -> Dict[str, Dict[str, Any]]:
        sample_key = str(sample_id)
        sample_pack = next(
            (item for item in self.regression_samples if item.sample_id == sample_key),
            None,
        )
        if sample_pack is None:
            return {}

        package_records = sample_pack.package_record_map()
        if not self.supported_package_kinds:
            return package_records
        return {
            package_id: package_records[package_id]
            for package_id in self.supported_package_kinds
            if package_id in package_records
        }

    def package_records_for_sample(self, sample_id: str) -> Tuple[Dict[str, Any], ...]:
        record_map = self.package_record_map_for_sample(sample_id)
        if not self.supported_package_kinds:
            return tuple(record_map.values())
        return tuple(
            record_map[package_id]
            for package_id in self.supported_package_kinds
            if package_id in record_map
        )

    def package_record_for_sample(
        self,
        sample_id: str,
        package_id: str,
    ) -> Optional[Dict[str, Any]]:
        return self.package_record_map_for_sample(sample_id).get(str(package_id))

    def route_payload_map_for_sample(self, sample_id: str) -> Dict[str, Dict[str, Any]]:
        sample_key = str(sample_id)
        package_records = self.package_record_map_for_sample(sample_key)
        return _workspace_route_payload_map_for_package_records(
            sample_key,
            package_records,
            routes=self.workspace_routes,
        )

    def route_payload_for_sample(
        self,
        sample_id: str,
        route_id: str,
    ) -> Optional[Dict[str, Any]]:
        return self.route_payload_map_for_sample(sample_id).get(str(route_id))

    def route_payload_for_target(
        self,
        sample_id: str,
        target: str,
    ) -> Optional[Dict[str, Any]]:
        route = hala_dense_linalg_workspace_route_for_target(target)
        if route is None:
            return None
        return self.route_payload_for_sample(sample_id, route.route_id)

    def route_payload_for_package(
        self,
        sample_id: str,
        package_id: str,
    ) -> Optional[Dict[str, Any]]:
        route = hala_dense_linalg_workspace_route_for_package(package_id)
        if route is None:
            return None
        return self.route_payload_for_sample(sample_id, route.route_id)

    def route_payloads_for_sample(self, sample_id: str) -> Tuple[Dict[str, Any], ...]:
        return tuple(self.route_payload_map_for_sample(sample_id).values())

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("dense_linalg_workspace_entry", self.version_tag, self)


@dataclass(frozen=True)
class DenseLinalgFoundationReadiness:
    current_stage: str
    promotion_target: str
    public_entrypoint_coverage_ratio: float
    formal_object_coverage_ratio: float
    required_workflow_coverage_ratio: float
    public_template_example_ratio: float
    public_task_sheet_ratio: float
    bridge_exit_coverage_ratio: float
    public_acceptance_case_pass_ratio: float
    max_public_validation_ratio: float
    max_public_peak_workspace_bytes: float
    max_public_recommended_workspace_bytes: float
    gate_statuses: Mapping[str, bool]
    blocking_items: Tuple[str, ...]
    promotion_ready: bool
    diagnostics: Tuple[DiagnosticRecord, ...]
    version_tag: str = DENSE_LINALG_FOUNDATION_VERSION
    asset_path: str = "foundation_readiness/dense_linalg_foundation_readiness"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("dense_linalg_foundation_readiness", self.version_tag, self)


@dataclass(frozen=True)
class DenseLinalgFoundationFreezeChecklist:
    workflow_id: Optional[str]
    stage: str
    version_tag: str
    frozen_object_ids: Tuple[str, ...]
    required_object_ids: Tuple[str, ...]
    capability_contract_ids: Tuple[str, ...]
    public_capability_ids: Tuple[str, ...]
    internal_validation_capability_ids: Tuple[str, ...]
    workflow_contract_ids: Tuple[str, ...]
    stage_deliverable_ids: Tuple[str, ...]
    shared_writeback_item_ids: Tuple[str, ...]
    task_ids: Tuple[str, ...]
    acceptance_case_ids: Tuple[str, ...]
    acceptance_gate_ids: Tuple[str, ...]
    workspace_route_ids: Tuple[str, ...]
    asset_names: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    blocking_items: Tuple[str, ...]
    ready: bool
    diagnostics: Tuple[DiagnosticRecord, ...]
    asset_path: str = "foundation_readiness/dense_linalg_freeze_checklist"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("dense_linalg_freeze_checklist", self.version_tag, self)


@dataclass(frozen=True)
class DenseLinalgFoundationStatusSummary:
    stage: str
    version_tag: str
    promotion_target: str
    status: str
    ready: bool
    promotion_ready: bool
    workspace_entry_id: str
    workspace_ready: bool
    frozen_object_ids: Tuple[str, ...]
    workflow_ids: Tuple[str, ...]
    public_capability_ids: Tuple[str, ...]
    internal_validation_capability_ids: Tuple[str, ...]
    acceptance_case_ids: Tuple[str, ...]
    public_case_count: int
    passed_case_count: int
    failed_case_ids: Tuple[str, ...]
    gate_statuses: Mapping[str, bool]
    workspace_route_ids: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    external_bridge_ids: Tuple[str, ...]
    external_bridge_exit_ready: bool
    asset_names: Tuple[str, ...]
    missing_asset_names: Tuple[str, ...]
    blocking_items: Tuple[str, ...]
    max_public_validation_ratio: float
    max_public_peak_workspace_bytes: float
    max_public_recommended_workspace_bytes: float
    diagnostics: Tuple[DiagnosticRecord, ...]
    asset_path: str = "foundation_readiness/dense_linalg_status_summary"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("dense_linalg_status_summary", self.version_tag, self)


@dataclass(frozen=True)
class DenseLinalgFoundationAssetStatus:
    asset_name: str
    asset_path: str
    native_bridge_ready: bool
    formal_resource_path_ready: bool
    resolved_source: str
    available: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@lru_cache(maxsize=1)
def _foundation_asset() -> Dict[str, Any]:
    return _load_json_asset("foundation_packet", _asset_path())


@lru_cache(maxsize=1)
def _workspace_entry_asset() -> Dict[str, Any]:
    return _load_json_asset("workspace_entry", _workspace_entry_path())


@lru_cache(maxsize=1)
def _foundation_readiness_asset() -> Dict[str, Any]:
    return _load_json_asset("foundation_readiness", _foundation_readiness_path())


@lru_cache(maxsize=1)
def _acceptance_report_asset() -> Dict[str, Any]:
    return _load_json_asset("acceptance_report", _acceptance_report_path())


@lru_cache(maxsize=1)
def _dense_linalg_asset_text_entries() -> Tuple[Tuple[str, str], ...]:
    known_asset_paths = _known_asset_paths()
    native_order = load_dense_linalg_frozen_asset_names() or ()
    ordered_names = []
    seen = set()
    for name in native_order:
        name_value = str(name)
        if name_value in seen:
            continue
        seen.add(name_value)
        ordered_names.append(name_value)
    for name in known_asset_paths:
        if name in seen:
            continue
        seen.add(name)
        ordered_names.append(name)

    entries = []
    for name in ordered_names:
        asset_file = known_asset_paths.get(name)
        if asset_file is None:
            native_payload = load_dense_linalg_frozen_asset_text(name)
            if native_payload is not None:
                entries.append((name, native_payload))
            continue
        payload = _read_asset_text(name, asset_file)
        if payload is not None:
            entries.append((name, payload))
    return tuple(entries)


def _dense_linalg_foundation_asset_statuses(
    lib: Any | None = None,
) -> Tuple[DenseLinalgFoundationAssetStatus, ...]:
    bridge = load_dense_linalg_bridge() if lib is None else lib
    native_asset_presence = _native_asset_symbol_presence(bridge)
    statuses = []
    for asset_name, asset_file in _known_asset_paths().items():
        native_bridge_ready = bool(native_asset_presence.get(asset_name, False))
        formal_resource_path_ready = bool(_read_asset_text_from_file(asset_file))
        if native_bridge_ready:
            resolved_source = "native_bridge"
        elif formal_resource_path_ready:
            resolved_source = "formal_resource_paths"
        else:
            resolved_source = "missing"
        statuses.append(
            DenseLinalgFoundationAssetStatus(
                asset_name=asset_name,
                asset_path=_project_relative_asset_path(asset_file),
                native_bridge_ready=native_bridge_ready,
                formal_resource_path_ready=formal_resource_path_ready,
                resolved_source=resolved_source,
                available=bool(native_bridge_ready or formal_resource_path_ready),
            )
        )
    return tuple(statuses)


def _dense_linalg_foundation_asset_status_summary(
    statuses: Iterable[DenseLinalgFoundationAssetStatus],
) -> Tuple[Tuple[str, ...], Tuple[str, ...], Tuple[str, ...], bool]:
    status_items = tuple(statuses)
    native_bridge_ready = tuple(
        item.asset_name for item in status_items if item.native_bridge_ready
    )
    formal_resource_paths_ready = tuple(
        item.asset_name
        for item in status_items
        if item.formal_resource_path_ready and not item.native_bridge_ready
    )
    missing = tuple(item.asset_name for item in status_items if not item.available)
    partially_native = bool(native_bridge_ready and formal_resource_paths_ready)
    return (
        native_bridge_ready,
        formal_resource_paths_ready,
        missing,
        partially_native,
    )


def _default_validation_thresholds(operation: str) -> Dict[str, float]:
    thresholds = (
        _foundation_asset()
        .get("acceptance_thresholds", {})
        .get("numerical_stability", {})
        .get("operation_thresholds", {})
        .get(operation, {})
    )
    return {str(key): float(value) for key, value in thresholds.items()}


def dense_linalg_acceptance_suite(operation: Optional[str] = None) -> Tuple[DenseAcceptanceCase, ...]:
    acceptance_cases = []
    for item in _foundation_asset().get("acceptance_cases", ()):
        case = DenseAcceptanceCase(
            case_id=str(item["case_id"]),
            stage=str(item.get("stage", DENSE_LINALG_FOUNDATION_STAGE)),
            scenario=str(item["scenario"]),
            operation=str(item["operation"]),
            matrix=tuple(tuple(float(value) for value in row) for row in item["matrix"]),
            rhs=(
                None
                if item.get("rhs") is None
                else tuple(float(value) for value in item["rhs"])
            ),
            expected_tags=tuple(str(tag) for tag in item.get("expected_tags", ())),
            thresholds={str(key): float(value) for key, value in item.get("thresholds", {}).items()},
            workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
            public=bool(item.get("public", True)),
            matrix_input_kind=str(item.get("matrix_input_kind", "dense")),
            rhs_input_kind=(
                None
                if item.get("rhs_input_kind") is None
                else str(item.get("rhs_input_kind"))
            ),
            reference_profile=(
                None
                if item.get("reference_profile") is None
                else str(item.get("reference_profile"))
            ),
        )
        if operation is None or case.operation == operation:
            acceptance_cases.append(case)
    return tuple(acceptance_cases)


def hala_dense_linalg_acceptance_suite(
    operation: Optional[str] = None,
) -> Tuple[DenseAcceptanceCase, ...]:
    return dense_linalg_acceptance_suite(operation)


def hala_dense_linalg_acceptance_case_ids() -> Tuple[str, ...]:
    return tuple(item.case_id for item in dense_linalg_acceptance_suite())


def dense_linalg_acceptance_case_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_acceptance_case_ids()


def hala_dense_linalg_acceptance_cases() -> Tuple[DenseAcceptanceCase, ...]:
    return dense_linalg_acceptance_suite()


def dense_linalg_acceptance_cases() -> Tuple[DenseAcceptanceCase, ...]:
    return hala_dense_linalg_acceptance_cases()


def hala_dense_linalg_regression_sample_ids() -> Tuple[str, ...]:
    sample_ids = tuple(str(item) for item in _workspace_entry_asset().get("regression_sample_ids", ()))
    if sample_ids:
        return sample_ids
    return tuple(item.sample_id for item in dense_linalg_regression_sample_packs(public_only=True))


def dense_linalg_regression_sample_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_regression_sample_ids()


def _diagnostic_tuple(items: Sequence[Mapping[str, Any]]) -> Tuple[DiagnosticRecord, ...]:
    return tuple(
        DiagnosticRecord(
            code=str(item["code"]),
            severity=DiagnosticSeverity(str(item["severity"])),
            message=str(item["message"]),
            context=dict(item.get("context", {})),
        )
        for item in items
    )


def hala_dense_linalg_frozen_object_ids() -> Tuple[str, ...]:
    return tuple(str(item) for item in _foundation_asset().get("frozen_objects", ()))


def dense_linalg_frozen_object_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_frozen_object_ids()


def hala_dense_linalg_public_capability_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_public_capabilities()


def dense_linalg_public_capability_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_public_capability_ids()


def hala_dense_linalg_public_capabilities() -> Tuple[str, ...]:
    return tuple(str(item) for item in _foundation_asset().get("public_capabilities", ()))


def dense_linalg_public_capabilities() -> Tuple[str, ...]:
    return hala_dense_linalg_public_capabilities()


def hala_dense_linalg_internal_validation_capability_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_internal_validation_capabilities()


def dense_linalg_internal_validation_capability_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_internal_validation_capability_ids()


def hala_dense_linalg_internal_validation_capabilities() -> Tuple[str, ...]:
    return tuple(
        str(item)
        for item in _foundation_asset().get("internal_validation_only_capabilities", ())
    )


def dense_linalg_internal_validation_capabilities() -> Tuple[str, ...]:
    return hala_dense_linalg_internal_validation_capabilities()


def hala_dense_linalg_runtime_alignment() -> Tuple[str, ...]:
    return _HALA_DENSE_LINALG_RUNTIME_ALIGNMENT


def dense_linalg_runtime_alignment() -> Tuple[str, ...]:
    return hala_dense_linalg_runtime_alignment()


def hala_dense_linalg_shared_foundation_alignment() -> Mapping[str, str]:
    return dict(_foundation_asset().get("shared_foundation_alignment", {}))


def dense_linalg_shared_foundation_alignment() -> Mapping[str, str]:
    return hala_dense_linalg_shared_foundation_alignment()


def hala_dense_linalg_asset_names() -> Tuple[str, ...]:
    return tuple(name for name, _ in _dense_linalg_asset_text_entries())


def dense_linalg_asset_names() -> Tuple[str, ...]:
    return hala_dense_linalg_asset_names()


def hala_dense_linalg_asset(name: str) -> Optional[str]:
    asset_name = str(name)
    for current_name, payload in _dense_linalg_asset_text_entries():
        if current_name == asset_name:
            return payload
    return None


def dense_linalg_asset(name: str) -> Optional[str]:
    return hala_dense_linalg_asset(name)


def hala_dense_linalg_assets() -> Dict[str, str]:
    return {name: payload for name, payload in _dense_linalg_asset_text_entries()}


def dense_linalg_assets() -> Dict[str, str]:
    return hala_dense_linalg_assets()


def hala_dense_linalg_asset_paths() -> Tuple[str, ...]:
    default_asset_paths = (
        "rsrc/hala-linalg/assets/dense_linalg_foundation_freeze.json",
        "rsrc/hala-linalg/assets/dense_linalg_task_sheet.jsonl",
        "rsrc/hala-linalg/assets/dense_linalg_acceptance_report.json",
        "rsrc/hala-linalg/assets/dense_linalg_foundation_readiness.json",
        "rsrc/hala-linalg/workspace-entry/dense_linalg_workspace_entry.json",
    )
    native_names = load_dense_linalg_frozen_asset_names() or ()
    native_asset_paths = tuple(
        path
        for path in (
            load_dense_linalg_frozen_asset_path(name)
            for name in native_names
        )
        if path
    )
    asset_paths = tuple(str(item) for item in _foundation_asset().get("asset_paths", ()))
    if native_asset_paths:
        merged_paths = []
        seen = set()
        for path in native_asset_paths + asset_paths + default_asset_paths:
            if path in seen:
                continue
            seen.add(path)
            merged_paths.append(path)
        return tuple(merged_paths)
    if not asset_paths:
        return default_asset_paths
    acceptance_report_asset_path = "rsrc/hala-linalg/assets/dense_linalg_acceptance_report.json"
    readiness_asset_path = "rsrc/hala-linalg/assets/dense_linalg_foundation_readiness.json"
    if acceptance_report_asset_path not in asset_paths:
        asset_paths = asset_paths + (acceptance_report_asset_path,)
    if readiness_asset_path not in asset_paths:
        asset_paths = asset_paths + (readiness_asset_path,)
    return asset_paths


def dense_linalg_asset_paths() -> Tuple[str, ...]:
    return hala_dense_linalg_asset_paths()


def hala_dense_linalg_foundation_asset_statuses() -> Tuple[DenseLinalgFoundationAssetStatus, ...]:
    return _dense_linalg_foundation_asset_statuses()


def dense_linalg_foundation_asset_statuses() -> Tuple[DenseLinalgFoundationAssetStatus, ...]:
    return hala_dense_linalg_foundation_asset_statuses()


def hala_dense_linalg_foundation_asset_status(
    asset_name: str,
) -> Optional[DenseLinalgFoundationAssetStatus]:
    key = str(asset_name).strip()
    if not key:
        return None
    for status in hala_dense_linalg_foundation_asset_statuses():
        if key in {status.asset_name, status.asset_path, Path(status.asset_path).name}:
            return status
    return None


def dense_linalg_foundation_asset_status(
    asset_name: str,
) -> Optional[DenseLinalgFoundationAssetStatus]:
    return hala_dense_linalg_foundation_asset_status(asset_name)


def hala_dense_linalg_integration_targets() -> Tuple[str, ...]:
    return tuple(str(item) for item in _foundation_asset().get("integration_targets", ()))


def dense_linalg_integration_targets() -> Tuple[str, ...]:
    return hala_dense_linalg_integration_targets()


def hala_dense_linalg_reference_profiles() -> Tuple[str, ...]:
    return _HALA_DENSE_LINALG_REFERENCE_PROFILES


def dense_linalg_reference_profiles() -> Tuple[str, ...]:
    return hala_dense_linalg_reference_profiles()


def hala_dense_linalg_hardware_evaluation_lanes() -> Tuple[str, ...]:
    return tuple(str(item) for item in _foundation_asset().get("hardware_evaluation_lanes", ()))


def dense_linalg_hardware_evaluation_lanes() -> Tuple[str, ...]:
    return hala_dense_linalg_hardware_evaluation_lanes()


def dense_linalg_capability_contracts() -> Tuple[DenseLinalgCapabilityContract, ...]:
    return tuple(
        DenseLinalgCapabilityContract(
            capability_id=str(item["capability_id"]),
            display_name=str(item.get("display_name", item["capability_id"])),
            commitment=DenseLinalgCommitmentLevel(str(item["commitment"])),
            current_stage=str(item.get("current_stage", DENSE_LINALG_FOUNDATION_STAGE)),
            promotion_stage=str(item.get("promotion_stage", DENSE_LINALG_FOUNDATION_STAGE)),
            status=str(item.get("status", "frozen_public_contract")),
            workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
            shared_foundation_dependencies=tuple(
                str(name) for name in item.get("shared_foundation_dependencies", ())
            ),
            whole_machine_entry_required=bool(item.get("whole_machine_entry_required", False)),
            notes=str(item.get("notes", "")),
        )
        for item in _foundation_asset().get("capability_contracts", ())
    )


def hala_dense_linalg_capability_contracts() -> Tuple[DenseLinalgCapabilityContract, ...]:
    return dense_linalg_capability_contracts()


def hala_dense_linalg_capability_contract_ids() -> Tuple[str, ...]:
    return tuple(item.capability_id for item in dense_linalg_capability_contracts())


def dense_linalg_capability_contract_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_capability_contract_ids()


@lru_cache(maxsize=1)
def _capability_contract_map() -> Dict[str, DenseLinalgCapabilityContract]:
    return {item.capability_id: item for item in dense_linalg_capability_contracts()}


def hala_dense_linalg_capability_contract(
    capability_id: str,
) -> Optional[DenseLinalgCapabilityContract]:
    return _capability_contract_map().get(str(capability_id))


def dense_linalg_capability_contract(
    capability_id: str,
) -> Optional[DenseLinalgCapabilityContract]:
    return hala_dense_linalg_capability_contract(capability_id)


def hala_dense_linalg_public_capability_contracts() -> Tuple[DenseLinalgCapabilityContract, ...]:
    public_ids = set(hala_dense_linalg_public_capabilities())
    return tuple(
        item
        for item in dense_linalg_capability_contracts()
        if item.commitment == DenseLinalgCommitmentLevel.PUBLIC_MAINLINE
        or item.capability_id in public_ids
    )


def dense_linalg_public_capability_contracts() -> Tuple[DenseLinalgCapabilityContract, ...]:
    return hala_dense_linalg_public_capability_contracts()


def hala_dense_linalg_internal_validation_capability_contracts(
) -> Tuple[DenseLinalgCapabilityContract, ...]:
    internal_ids = set(hala_dense_linalg_internal_validation_capabilities())
    return tuple(
        item
        for item in dense_linalg_capability_contracts()
        if item.commitment == DenseLinalgCommitmentLevel.INTERNAL_VALIDATION
        or item.capability_id in internal_ids
    )


def dense_linalg_internal_validation_capability_contracts(
) -> Tuple[DenseLinalgCapabilityContract, ...]:
    return hala_dense_linalg_internal_validation_capability_contracts()


def hala_dense_linalg_capability_contracts_for_promotion_stage(
    stage: str,
) -> Tuple[DenseLinalgCapabilityContract, ...]:
    stage_name = str(stage).strip()
    if not stage_name:
        return ()
    return tuple(
        item
        for item in dense_linalg_capability_contracts()
        if item.promotion_stage == stage_name
    )


def dense_linalg_capability_contracts_for_promotion_stage(
    stage: str,
) -> Tuple[DenseLinalgCapabilityContract, ...]:
    return hala_dense_linalg_capability_contracts_for_promotion_stage(stage)


def hala_dense_linalg_capability_contracts_for_workflow_lane(
    workflow_lane: str,
) -> Tuple[DenseLinalgCapabilityContract, ...]:
    workflow_lane = str(workflow_lane).strip()
    if not workflow_lane:
        return ()
    return tuple(
        item
        for item in dense_linalg_capability_contracts()
        if workflow_lane in item.workflow_lanes
    )


def dense_linalg_capability_contracts_for_workflow_lane(
    workflow_lane: str,
) -> Tuple[DenseLinalgCapabilityContract, ...]:
    return hala_dense_linalg_capability_contracts_for_workflow_lane(workflow_lane)


def hala_dense_linalg_capability_contracts_for_shared_foundation_dependency(
    shared_foundation_dependency: str,
) -> Tuple[DenseLinalgCapabilityContract, ...]:
    shared_foundation_dependency = str(shared_foundation_dependency).strip()
    if not shared_foundation_dependency:
        return ()
    return tuple(
        item
        for item in dense_linalg_capability_contracts()
        if shared_foundation_dependency in item.shared_foundation_dependencies
    )


def dense_linalg_capability_contracts_for_shared_foundation_dependency(
    shared_foundation_dependency: str,
) -> Tuple[DenseLinalgCapabilityContract, ...]:
    return hala_dense_linalg_capability_contracts_for_shared_foundation_dependency(
        shared_foundation_dependency
    )


def hala_dense_linalg_whole_machine_entry_capability_contracts(
) -> Tuple[DenseLinalgCapabilityContract, ...]:
    return tuple(
        item
        for item in dense_linalg_capability_contracts()
        if item.whole_machine_entry_required
    )


def dense_linalg_whole_machine_entry_capability_contracts(
) -> Tuple[DenseLinalgCapabilityContract, ...]:
    return hala_dense_linalg_whole_machine_entry_capability_contracts()


def dense_linalg_formal_objects() -> Tuple[DenseLinalgFormalObject, ...]:
    asset = _foundation_asset()
    integration_targets = hala_dense_linalg_integration_targets()
    return tuple(
        DenseLinalgFormalObject(
            object_id=str(item["object_id"]),
            display_name=str(item["display_name"]),
            asset_path=str(item["asset_path"]),
            commitment=DenseLinalgCommitmentLevel(str(item["commitment"])),
            required_by_workflows=tuple(str(name) for name in item.get("required_by_workflows", ())),
            integration_targets=tuple(str(name) for name in item.get("integration_targets", integration_targets)),
        )
        for item in asset.get("formal_objects", ())
    )


def hala_dense_linalg_formal_objects() -> Tuple[DenseLinalgFormalObject, ...]:
    return dense_linalg_formal_objects()


def hala_dense_linalg_formal_object_ids() -> Tuple[str, ...]:
    return tuple(item.object_id for item in dense_linalg_formal_objects())


def dense_linalg_formal_object_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_formal_object_ids()


@lru_cache(maxsize=1)
def _formal_object_map() -> Dict[str, DenseLinalgFormalObject]:
    return {item.object_id: item for item in dense_linalg_formal_objects()}


def hala_dense_linalg_formal_object(object_id: str) -> Optional[DenseLinalgFormalObject]:
    return _formal_object_map().get(str(object_id))


def dense_linalg_formal_object(object_id: str) -> Optional[DenseLinalgFormalObject]:
    return hala_dense_linalg_formal_object(object_id)


def hala_dense_linalg_formal_objects_for_workflow_lane(
    workflow_lane: str,
) -> Tuple[DenseLinalgFormalObject, ...]:
    workflow_lane = str(workflow_lane).strip()
    if not workflow_lane:
        return ()
    return tuple(
        item
        for item in dense_linalg_formal_objects()
        if workflow_lane in item.required_by_workflows
    )


def dense_linalg_formal_objects_for_workflow_lane(
    workflow_lane: str,
) -> Tuple[DenseLinalgFormalObject, ...]:
    return hala_dense_linalg_formal_objects_for_workflow_lane(workflow_lane)


@lru_cache(maxsize=1)
def _workflow_contract_map() -> Dict[str, DenseLinalgWorkflowContract]:
    return {item.workflow_id: item for item in dense_linalg_workflow_contracts()}


def dense_linalg_workflow_contracts() -> Tuple[DenseLinalgWorkflowContract, ...]:
    return tuple(
        DenseLinalgWorkflowContract(
            workflow_id=str(item["id"]),
            display_name=str(item.get("display_name", item["id"])),
            status=str(item.get("status", "public")),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            outputs=tuple(str(name) for name in item.get("outputs", ())),
            entrypoints=tuple(str(name) for name in item.get("entrypoints", ())),
            commitment=DenseLinalgCommitmentLevel(str(item.get("commitment", "public_mainline"))),
            reference_profile=str(item.get("reference_profile", "matlab_linear_algebra_workflow_reference")),
        )
        for item in _foundation_asset().get("workflows_served", ())
    )


def hala_dense_linalg_workflow_contracts() -> Tuple[DenseLinalgWorkflowContract, ...]:
    return dense_linalg_workflow_contracts()


def hala_dense_linalg_workflow_ids() -> Tuple[str, ...]:
    return tuple(item.workflow_id for item in dense_linalg_workflow_contracts())


def dense_linalg_workflow_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_workflow_ids()


def hala_dense_linalg_workflow_contract(workflow_id: str) -> Optional[DenseLinalgWorkflowContract]:
    return _workflow_contract_map().get(str(workflow_id))


def dense_linalg_workflow_contract(workflow_id: str) -> Optional[DenseLinalgWorkflowContract]:
    return hala_dense_linalg_workflow_contract(workflow_id)


def hala_dense_linalg_workflow_contracts_for_formal_object(
    object_id: str,
) -> Tuple[DenseLinalgWorkflowContract, ...]:
    object_id = str(object_id).strip()
    if not object_id:
        return ()
    return tuple(
        item
        for item in dense_linalg_workflow_contracts()
        if object_id in item.required_objects
    )


def dense_linalg_workflow_contracts_for_formal_object(
    object_id: str,
) -> Tuple[DenseLinalgWorkflowContract, ...]:
    return hala_dense_linalg_workflow_contracts_for_formal_object(object_id)


def hala_dense_linalg_workflow_contracts_for_output(
    output_id: str,
) -> Tuple[DenseLinalgWorkflowContract, ...]:
    output_id = str(output_id).strip()
    if not output_id:
        return ()
    return tuple(
        item
        for item in dense_linalg_workflow_contracts()
        if output_id in item.outputs
    )


def dense_linalg_workflow_contracts_for_output(
    output_id: str,
) -> Tuple[DenseLinalgWorkflowContract, ...]:
    return hala_dense_linalg_workflow_contracts_for_output(output_id)


def hala_dense_linalg_workflow_contracts_for_entrypoint(
    entrypoint: str,
) -> Tuple[DenseLinalgWorkflowContract, ...]:
    entrypoint = str(entrypoint).strip()
    if not entrypoint:
        return ()
    return tuple(
        item
        for item in dense_linalg_workflow_contracts()
        if entrypoint in item.entrypoints
    )


def dense_linalg_workflow_contracts_for_entrypoint(
    entrypoint: str,
) -> Tuple[DenseLinalgWorkflowContract, ...]:
    return hala_dense_linalg_workflow_contracts_for_entrypoint(entrypoint)


def dense_linalg_acceptance_gates() -> Tuple[DenseLinalgAcceptanceGate, ...]:
    return tuple(
        DenseLinalgAcceptanceGate(
            gate_id=str(item["gate_id"]),
            dimension=DenseLinalgGateDimension(str(item["dimension"])),
            metric_id=str(item["metric_id"]),
            comparator=str(item["comparator"]),
            threshold=float(item["threshold"]),
            unit=str(item["unit"]),
            evidence_assets=tuple(str(asset_path) for asset_path in item.get("evidence_assets", ())),
        )
        for item in _foundation_asset().get("acceptance_gates", ())
    )


def hala_dense_linalg_acceptance_gates() -> Tuple[DenseLinalgAcceptanceGate, ...]:
    return dense_linalg_acceptance_gates()


@lru_cache(maxsize=1)
def _acceptance_gate_map() -> Dict[str, DenseLinalgAcceptanceGate]:
    return {item.gate_id: item for item in dense_linalg_acceptance_gates()}


def hala_dense_linalg_acceptance_gate(gate_id: str) -> Optional[DenseLinalgAcceptanceGate]:
    return _acceptance_gate_map().get(str(gate_id))


def dense_linalg_acceptance_gate(gate_id: str) -> Optional[DenseLinalgAcceptanceGate]:
    return hala_dense_linalg_acceptance_gate(gate_id)


def dense_linalg_template_assets() -> Tuple[DenseLinalgTemplateAsset, ...]:
    return tuple(
        DenseLinalgTemplateAsset(
            template_id=str(item["template_id"]),
            scenario=str(item["scenario"]),
            workflow_id=str(item["workflow_id"]),
            asset_path=str(item["asset_path"]),
            commitment=DenseLinalgCommitmentLevel(str(item["commitment"])),
            reference_profile=str(item["reference_profile"]),
            public_example=bool(item.get("public_example", True)),
        )
        for item in _foundation_asset().get("template_assets", ())
    )


def hala_dense_linalg_template_assets() -> Tuple[DenseLinalgTemplateAsset, ...]:
    return dense_linalg_template_assets()


def hala_dense_linalg_template_asset_ids() -> Tuple[str, ...]:
    return tuple(item.template_id for item in dense_linalg_template_assets())


def dense_linalg_template_asset_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_template_asset_ids()


@lru_cache(maxsize=1)
def _template_asset_map() -> Dict[str, DenseLinalgTemplateAsset]:
    return {item.template_id: item for item in dense_linalg_template_assets()}


def hala_dense_linalg_template_asset(template_id: str) -> Optional[DenseLinalgTemplateAsset]:
    return _template_asset_map().get(str(template_id))


def dense_linalg_template_asset(template_id: str) -> Optional[DenseLinalgTemplateAsset]:
    return hala_dense_linalg_template_asset(template_id)


def dense_linalg_stage_deliverables() -> Tuple[DenseLinalgStageDeliverable, ...]:
    return tuple(
        DenseLinalgStageDeliverable(
            deliverable_id=str(item["deliverable_id"]),
            deliverable_kind=str(item["deliverable_kind"]),
            asset_path=str(item["asset_path"]),
            commitment=DenseLinalgCommitmentLevel(str(item["commitment"])),
            stage=str(item.get("stage", DENSE_LINALG_FOUNDATION_STAGE)),
            summary=str(item["summary"]),
            workflow_bindings=tuple(str(name) for name in item.get("workflow_bindings", ())),
            evidence_objects=tuple(str(name) for name in item.get("evidence_objects", ())),
        )
        for item in _foundation_asset().get("stage_deliverables", ())
    )


def hala_dense_linalg_stage_deliverables() -> Tuple[DenseLinalgStageDeliverable, ...]:
    return dense_linalg_stage_deliverables()


def hala_dense_linalg_stage_deliverable_ids() -> Tuple[str, ...]:
    return tuple(item.deliverable_id for item in dense_linalg_stage_deliverables())


def dense_linalg_stage_deliverable_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_stage_deliverable_ids()


@lru_cache(maxsize=1)
def _stage_deliverable_map() -> Dict[str, DenseLinalgStageDeliverable]:
    return {item.deliverable_id: item for item in dense_linalg_stage_deliverables()}


def hala_dense_linalg_stage_deliverable(
    deliverable_id: str,
) -> Optional[DenseLinalgStageDeliverable]:
    return _stage_deliverable_map().get(str(deliverable_id))


def dense_linalg_stage_deliverable(deliverable_id: str) -> Optional[DenseLinalgStageDeliverable]:
    return hala_dense_linalg_stage_deliverable(deliverable_id)


def dense_linalg_workspace_routes() -> Tuple[DenseLinalgWorkspaceRoute, ...]:
    routes = _workspace_entry_asset().get("workspace_routes")
    if routes is None:
        routes = _foundation_asset().get("workspace_entry_routes", ())
    return tuple(
        DenseLinalgWorkspaceRoute(
            route_id=str(item["route_id"]),
            target=str(item["target"]),
            entry_target=str(item["entry_target"]),
            package_id=str(item["package_id"]),
            required_objects=tuple(str(name) for name in item.get("required_objects", ())),
            diagnostic_tags=tuple(str(tag) for tag in item.get("diagnostic_tags", ())),
        )
        for item in routes
    )


def hala_dense_linalg_workspace_routes() -> Tuple[DenseLinalgWorkspaceRoute, ...]:
    return dense_linalg_workspace_routes()


def hala_dense_linalg_workspace_route_ids() -> Tuple[str, ...]:
    return tuple(item.route_id for item in dense_linalg_workspace_routes())


def dense_linalg_workspace_route_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_workspace_route_ids()


@lru_cache(maxsize=1)
def _workspace_route_map() -> Dict[str, DenseLinalgWorkspaceRoute]:
    return {item.route_id: item for item in dense_linalg_workspace_routes()}


def hala_dense_linalg_workspace_route(route_id: str) -> Optional[DenseLinalgWorkspaceRoute]:
    return _workspace_route_map().get(str(route_id))


def dense_linalg_workspace_route(route_id: str) -> Optional[DenseLinalgWorkspaceRoute]:
    return hala_dense_linalg_workspace_route(route_id)


def hala_dense_linalg_workspace_route_for_target(
    target: str,
) -> Optional[DenseLinalgWorkspaceRoute]:
    target = str(target)
    return next(
        (item for item in dense_linalg_workspace_routes() if item.target == target),
        None,
    )


def dense_linalg_workspace_route_for_target(
    target: str,
) -> Optional[DenseLinalgWorkspaceRoute]:
    return hala_dense_linalg_workspace_route_for_target(target)


def hala_dense_linalg_workspace_route_for_package(
    package_id: str,
) -> Optional[DenseLinalgWorkspaceRoute]:
    package_id = str(package_id)
    return next(
        (item for item in dense_linalg_workspace_routes() if item.package_id == package_id),
        None,
    )


def dense_linalg_workspace_route_for_package(
    package_id: str,
) -> Optional[DenseLinalgWorkspaceRoute]:
    return hala_dense_linalg_workspace_route_for_package(package_id)


def hala_dense_linalg_workspace_routes_for_required_object(
    object_id: str,
) -> Tuple[DenseLinalgWorkspaceRoute, ...]:
    object_id = str(object_id).strip()
    if not object_id:
        return ()
    return tuple(
        item
        for item in dense_linalg_workspace_routes()
        if object_id in item.required_objects
    )


def dense_linalg_workspace_routes_for_required_object(
    object_id: str,
) -> Tuple[DenseLinalgWorkspaceRoute, ...]:
    return hala_dense_linalg_workspace_routes_for_required_object(object_id)


def dense_linalg_external_bridge_plans() -> Tuple[DenseLinalgExternalBridgePlan, ...]:
    return tuple(
        DenseLinalgExternalBridgePlan(
            bridge_id=str(item["bridge_id"]),
            reference_project=str(item["reference_project"]),
            scope=tuple(str(name) for name in item.get("scope", ())),
            active_stage=str(item.get("active_stage", DENSE_LINALG_FOUNDATION_STAGE)),
            replacement_stage=str(item.get("replacement_stage", "first_usable_capability")),
            replacement_plan=str(item.get("replacement_plan", "")),
            exit_condition=str(item["exit_condition"]),
            commitment=DenseLinalgCommitmentLevel(str(item["commitment"])),
        )
        for item in _foundation_asset().get("external_bridges", ())
    )


def hala_dense_linalg_external_bridge_plans() -> Tuple[DenseLinalgExternalBridgePlan, ...]:
    return dense_linalg_external_bridge_plans()


@lru_cache(maxsize=1)
def _external_bridge_map() -> Dict[str, DenseLinalgExternalBridgePlan]:
    return {item.bridge_id: item for item in dense_linalg_external_bridge_plans()}


def hala_dense_linalg_external_bridge_policies() -> Tuple[DenseLinalgExternalBridgePolicy, ...]:
    return tuple(
        DenseLinalgExternalBridgePolicy(
            bridge_key=str(bridge_key),
            policy=str(policy),
        )
        for bridge_key, policy in _foundation_asset().get("external_bridge_policy", {}).items()
    )


def dense_linalg_external_bridge_policies() -> Tuple[DenseLinalgExternalBridgePolicy, ...]:
    return hala_dense_linalg_external_bridge_policies()


@lru_cache(maxsize=1)
def _external_bridge_policy_map() -> Dict[str, DenseLinalgExternalBridgePolicy]:
    return {item.bridge_key: item for item in dense_linalg_external_bridge_policies()}


def hala_dense_linalg_external_bridge_policy(
    bridge_key: str,
) -> Optional[DenseLinalgExternalBridgePolicy]:
    key = str(bridge_key).strip()
    if not key:
        return None
    return _external_bridge_policy_map().get(key)


def dense_linalg_external_bridge_policy(
    bridge_key: str,
) -> Optional[DenseLinalgExternalBridgePolicy]:
    return hala_dense_linalg_external_bridge_policy(bridge_key)


def hala_dense_linalg_external_bridge_plan(
    bridge_id: str,
) -> Optional[DenseLinalgExternalBridgePlan]:
    return _external_bridge_map().get(str(bridge_id))


def dense_linalg_external_bridge_plan(bridge_id: str) -> Optional[DenseLinalgExternalBridgePlan]:
    return hala_dense_linalg_external_bridge_plan(bridge_id)


def hala_dense_linalg_external_bridge_ids() -> Tuple[str, ...]:
    return tuple(item.bridge_id for item in dense_linalg_external_bridge_plans())


def dense_linalg_external_bridge_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_external_bridge_ids()


def hala_dense_linalg_external_bridge_plans_for_scope(
    scope_name: str,
) -> Tuple[DenseLinalgExternalBridgePlan, ...]:
    scope_name = _normalized_lookup_token(scope_name)
    if not scope_name:
        return ()
    return tuple(
        item
        for item in dense_linalg_external_bridge_plans()
        if any(scope_name in _normalized_lookup_token(scope_item) for scope_item in item.scope)
    )


def dense_linalg_external_bridge_plans_for_scope(
    scope_name: str,
) -> Tuple[DenseLinalgExternalBridgePlan, ...]:
    return hala_dense_linalg_external_bridge_plans_for_scope(scope_name)


def hala_dense_linalg_external_bridge_plans_for_replacement_stage(
    stage: str,
) -> Tuple[DenseLinalgExternalBridgePlan, ...]:
    stage = str(stage).strip()
    if not stage:
        return ()
    return tuple(
        item
        for item in dense_linalg_external_bridge_plans()
        if item.replacement_stage == stage
    )


def dense_linalg_external_bridge_plans_for_replacement_stage(
    stage: str,
) -> Tuple[DenseLinalgExternalBridgePlan, ...]:
    return hala_dense_linalg_external_bridge_plans_for_replacement_stage(stage)


def dense_linalg_shared_writeback_items() -> Tuple[DenseLinalgSharedWritebackItem, ...]:
    return tuple(
        DenseLinalgSharedWritebackItem(
            item_id=str(item["item_id"]),
            item_kind=str(item["item_kind"]),
            destination_asset=str(item["destination_asset"]),
            shared_foundation_area=str(item["shared_foundation_area"]),
            source_assets=tuple(str(name) for name in item.get("source_assets", ())),
            reused_by_workflows=tuple(str(name) for name in item.get("reused_by_workflows", ())),
            freeze_requirement=str(item["freeze_requirement"]),
        )
        for item in _foundation_asset().get("shared_writeback_items", ())
    )


def hala_dense_linalg_shared_writeback_items() -> Tuple[DenseLinalgSharedWritebackItem, ...]:
    return dense_linalg_shared_writeback_items()


def hala_dense_linalg_shared_writeback_item_ids() -> Tuple[str, ...]:
    return tuple(item.item_id for item in dense_linalg_shared_writeback_items())


def dense_linalg_shared_writeback_item_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_shared_writeback_item_ids()


@lru_cache(maxsize=1)
def _shared_writeback_item_map() -> Dict[str, DenseLinalgSharedWritebackItem]:
    return {item.item_id: item for item in dense_linalg_shared_writeback_items()}


def hala_dense_linalg_shared_writeback_item(
    item_id: str,
) -> Optional[DenseLinalgSharedWritebackItem]:
    return _shared_writeback_item_map().get(str(item_id))


def dense_linalg_shared_writeback_item(
    item_id: str,
) -> Optional[DenseLinalgSharedWritebackItem]:
    return hala_dense_linalg_shared_writeback_item(item_id)


def hala_dense_linalg_shared_writeback_items_for_workflow_lane(
    workflow_lane: str,
) -> Tuple[DenseLinalgSharedWritebackItem, ...]:
    workflow_lane = str(workflow_lane).strip()
    if not workflow_lane:
        return ()
    return tuple(
        item
        for item in dense_linalg_shared_writeback_items()
        if workflow_lane in item.reused_by_workflows
    )


def dense_linalg_shared_writeback_items_for_workflow_lane(
    workflow_lane: str,
) -> Tuple[DenseLinalgSharedWritebackItem, ...]:
    return hala_dense_linalg_shared_writeback_items_for_workflow_lane(workflow_lane)


def hala_dense_linalg_shared_writeback_items_for_shared_foundation_area(
    shared_foundation_area: str,
) -> Tuple[DenseLinalgSharedWritebackItem, ...]:
    shared_foundation_area = str(shared_foundation_area).strip()
    if not shared_foundation_area:
        return ()
    return tuple(
        item
        for item in dense_linalg_shared_writeback_items()
        if item.shared_foundation_area == shared_foundation_area
    )


def dense_linalg_shared_writeback_items_for_shared_foundation_area(
    shared_foundation_area: str,
) -> Tuple[DenseLinalgSharedWritebackItem, ...]:
    return hala_dense_linalg_shared_writeback_items_for_shared_foundation_area(
        shared_foundation_area
    )


@lru_cache(maxsize=1)
def dense_linalg_task_sheet() -> Tuple[DenseLinalgTaskSheetEntry, ...]:
    tasks = []
    for item in _load_jsonl("dense_linalg_task_sheet.jsonl"):
        tasks.append(
            DenseLinalgTaskSheetEntry(
                task_id=str(item["task_id"]),
                title=str(item["title"]),
                scenario=str(item["scenario"]),
                primary_role=str(item["primary_role"]),
                workflow_lanes=tuple(str(name) for name in item.get("workflow_lanes", ())),
                operations=tuple(str(name) for name in item.get("operations", ())),
                asset_paths=tuple(str(name) for name in item.get("asset_paths", ())),
                required_outputs=tuple(str(name) for name in item.get("required_outputs", ())),
                acceptance_case_ids=tuple(str(name) for name in item.get("acceptance_case_ids", ())),
                status=str(item.get("status", "public")),
                version_tag=str(item.get("version_tag", "dense-linalg-task-sheet.v1")),
                version_trace=tuple(dict(row) for row in item.get("version_trace", ())),
                diagnostics=_diagnostic_tuple(item.get("diagnostics", ())),
            )
        )
    return tuple(tasks)


def hala_dense_linalg_task_sheet() -> Tuple[DenseLinalgTaskSheetEntry, ...]:
    return dense_linalg_task_sheet()


def hala_dense_linalg_task_ids() -> Tuple[str, ...]:
    return tuple(item.task_id for item in dense_linalg_task_sheet())


def dense_linalg_task_ids() -> Tuple[str, ...]:
    return hala_dense_linalg_task_ids()


@lru_cache(maxsize=1)
def _task_sheet_map() -> Dict[str, DenseLinalgTaskSheetEntry]:
    return {item.task_id: item for item in dense_linalg_task_sheet()}


def hala_dense_linalg_task(task_id: str) -> Optional[DenseLinalgTaskSheetEntry]:
    return _task_sheet_map().get(str(task_id))


def dense_linalg_task(task_id: str) -> Optional[DenseLinalgTaskSheetEntry]:
    return hala_dense_linalg_task(task_id)


def hala_dense_linalg_task_sheet_for_workflow_lane(
    workflow_lane: str,
) -> Tuple[DenseLinalgTaskSheetEntry, ...]:
    workflow_lane = str(workflow_lane).strip()
    if not workflow_lane:
        return ()
    return tuple(
        entry
        for entry in dense_linalg_task_sheet()
        if workflow_lane in entry.workflow_lanes
    )


def dense_linalg_task_sheet_for_workflow_lane(
    workflow_lane: str,
) -> Tuple[DenseLinalgTaskSheetEntry, ...]:
    return hala_dense_linalg_task_sheet_for_workflow_lane(workflow_lane)


def hala_dense_linalg_task_sheet_for_role(
    primary_role: str,
) -> Tuple[DenseLinalgTaskSheetEntry, ...]:
    normalized_role = str(primary_role).strip().lower()
    if not normalized_role:
        return ()
    return tuple(
        entry
        for entry in dense_linalg_task_sheet()
        if str(entry.primary_role).strip().lower() == normalized_role
    )


def dense_linalg_task_sheet_for_role(
    primary_role: str,
) -> Tuple[DenseLinalgTaskSheetEntry, ...]:
    return hala_dense_linalg_task_sheet_for_role(primary_role)


def hala_dense_linalg_task_sheet_for_operation(
    operation: str,
) -> Tuple[DenseLinalgTaskSheetEntry, ...]:
    normalized_operation = str(operation).strip().lower()
    if not normalized_operation:
        return ()
    return tuple(
        entry
        for entry in dense_linalg_task_sheet()
        if normalized_operation
        in tuple(str(name).strip().lower() for name in entry.operations)
    )


def dense_linalg_task_sheet_for_operation(
    operation: str,
) -> Tuple[DenseLinalgTaskSheetEntry, ...]:
    return hala_dense_linalg_task_sheet_for_operation(operation)


def hala_dense_linalg_task_sheet_for_required_output(
    output_id: str,
) -> Tuple[DenseLinalgTaskSheetEntry, ...]:
    output_id = str(output_id).strip()
    if not output_id:
        return ()
    return tuple(
        entry
        for entry in dense_linalg_task_sheet()
        if output_id in entry.required_outputs
    )


def dense_linalg_task_sheet_for_required_output(
    output_id: str,
) -> Tuple[DenseLinalgTaskSheetEntry, ...]:
    return hala_dense_linalg_task_sheet_for_required_output(output_id)


def hala_dense_linalg_public_task_sheet() -> Tuple[DenseLinalgTaskSheetEntry, ...]:
    return tuple(
        entry
        for entry in dense_linalg_task_sheet()
        if str(entry.status).strip().lower() == "public"
    )


def dense_linalg_public_task_sheet() -> Tuple[DenseLinalgTaskSheetEntry, ...]:
    return hala_dense_linalg_public_task_sheet()


@lru_cache(maxsize=1)
def _acceptance_case_map() -> Dict[str, DenseAcceptanceCase]:
    return {item.case_id: item for item in dense_linalg_acceptance_suite()}


def hala_dense_linalg_acceptance_case(case_id: str) -> Optional[DenseAcceptanceCase]:
    return _acceptance_case_map().get(str(case_id))


def dense_linalg_acceptance_case(case_id: str) -> Optional[DenseAcceptanceCase]:
    return hala_dense_linalg_acceptance_case(case_id)


def layout_descriptor(
    value: Any,
    *,
    name: Optional[str] = None,
    device_kind: DeviceKind | str = DeviceKind.CPU,
    device_id: int = 0,
) -> DenseLayoutDescriptor:
    array, source_kind = _coerce_dense_input(value)
    sample, batch_shape, matrix_shape = _matrix_sample(array)
    native_layout = _native_layout_descriptor(array)
    dense_desc = describe_dense(sample, name=name, device_kind=device_kind, device_id=device_id)
    if native_layout is not None:
        dense_desc = replace(
            dense_desc,
            strides=(
                int(native_layout.row_stride_bytes),
                int(native_layout.column_stride_bytes),
            ),
            storage_order={
                1: StorageOrder.ROW_MAJOR,
                2: StorageOrder.COLUMN_MAJOR,
                3: StorageOrder.STRIDED,
            }.get(int(native_layout.layout_kind), StorageOrder.STRIDED),
            contiguous=bool(native_layout.transpose_ready),
        )
    batch_desc = None
    if batch_shape:
        batch_desc = describe_batch_layout(array, batch_dims=array.ndim - 2, name=name)
    device_buffer = describe_device_buffer(array, name=name, device_kind=device_kind, device_id=device_id)
    diagnostics = list(dense_desc.diagnostics)

    if source_kind == "sparse_materialized":
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_DENSE_MATERIALIZED_FROM_SPARSE",
                severity=DiagnosticSeverity.INFO,
                message=f"{name or 'matrix'} was materialized from a sparse source for dense workflows",
                context={"matrix_shape": list(matrix_shape)},
            )
        )
    if batch_shape:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_BATCH_LAYOUT_ACTIVE",
                severity=DiagnosticSeverity.INFO,
                message=f"{name or 'matrix'} carries explicit batch dimensions",
                context={"batch_shape": list(batch_shape)},
            )
        )

    return DenseLayoutDescriptor(
        version_tag=_decode_native_tag(
            native_layout.version_tag,
            "dense-layout-descriptor.v1",
        )
        if native_layout is not None
        else "dense-layout-descriptor.v1",
        name=name,
        source_kind=source_kind,
        batch_shape=batch_shape,
        matrix_shape=matrix_shape,
        dense_descriptor=dense_desc,
        batch_layout=batch_desc,
        device_buffer=device_buffer,
        leading_dimension=(
            int(native_layout.leading_dimension)
            if native_layout is not None
            else _leading_dimension(sample)
        ),
        transpose_ready=(
            bool(native_layout.transpose_ready)
            if native_layout is not None
            else bool(sample.flags.c_contiguous or sample.flags.f_contiguous)
        ),
        diagnostics=tuple(diagnostics),
    )


def matrix_property_archive(
    value: Any,
    *,
    name: Optional[str] = None,
    tol: float = 1e-12,
    device_kind: DeviceKind | str = DeviceKind.CPU,
    device_id: int = 0,
) -> DenseMatrixPropertyArchive:
    array, source_kind = _coerce_dense_input(value)
    sample, batch_shape, matrix_shape = _matrix_sample(array)
    rows, cols = matrix_shape
    native_archive = None

    if not np.iscomplexobj(sample):
        native_archive = _native_matrix_property_archive(array, tol=tol)

    if native_archive is not None:
        layout = layout_descriptor(
            array,
            name=name,
            device_kind=device_kind,
            device_id=device_id,
        )
        diagnostics = list(
            _merge_unique_diagnostics(
                dense_array_diagnostics(
                    sample,
                    name=name or "matrix_property_archive",
                    empty_code="HALA_LINALG_ARCHIVE_EMPTY",
                    nonfinite_code="HALA_LINALG_ARCHIVE_NONFINITE",
                ),
                layout.diagnostics,
                _native_archive_diagnostics(
                    int(native_archive.diagnostic_flags),
                    name=name or "matrix",
                    batch_shape=batch_shape,
                    condition_estimate=float(native_archive.condition_estimate),
                ),
            )
        )
        property_tags = tuple(sorted(_native_property_tags(int(native_archive.property_flags))))
        return DenseMatrixPropertyArchive(
            version_tag="dense-matrix-property-archive.v1",
            name=name,
            source_kind=source_kind,
            batch_shape=batch_shape,
            matrix_shape=matrix_shape,
            dtype=str(sample.dtype),
            property_tags=property_tags,
            layout=layout,
            symmetry_error=float(native_archive.symmetry_error),
            hermitian_error=float(native_archive.hermitian_error),
            orthogonality_error=float(native_archive.orthogonality_error),
            lower_bandwidth=int(native_archive.lower_bandwidth),
            upper_bandwidth=int(native_archive.upper_bandwidth),
            diagonal_min_abs=float(native_archive.diagonal_min_abs),
            diagonal_max_abs=float(native_archive.diagonal_max_abs),
            numerical_rank=int(native_archive.numerical_rank),
            condition_estimate=float(native_archive.condition_estimate),
            frobenius_norm=float(native_archive.frobenius_norm),
            one_norm=float(native_archive.one_norm),
            infinity_norm=float(native_archive.infinity_norm),
            diagnostics=tuple(diagnostics),
        )

    tags = []
    if batch_shape:
        tags.append("batched")
    if rows == cols:
        tags.append("square")
    elif rows > cols:
        tags.append("tall")
    else:
        tags.append("wide")

    symmetry_error = np.inf
    hermitian_error = np.inf
    orthogonality_error = np.inf
    diagonal_min_abs = 0.0
    diagonal_max_abs = 0.0

    if rows == cols:
        delta_symmetric = sample - sample.T
        delta_hermitian = sample - sample.conj().T
        symmetry_error = _relative_error(delta_symmetric, sample)
        hermitian_error = _relative_error(delta_hermitian, sample)

        if symmetry_error <= tol:
            tags.append("symmetric")
            if not np.iscomplexobj(sample):
                tags.append("hermitian")
        if hermitian_error <= tol and np.iscomplexobj(sample):
            tags.append("hermitian")

        diagonal = np.diag(sample)
        if diagonal.size > 0:
            diagonal_abs = np.abs(diagonal)
            diagonal_min_abs = float(np.min(diagonal_abs))
            diagonal_max_abs = float(np.max(diagonal_abs))

        strict_lower = _max_abs(np.tril(sample, k=-1))
        strict_upper = _max_abs(np.triu(sample, k=1))
        if strict_lower <= tol:
            tags.append("upper_triangular")
        if strict_upper <= tol:
            tags.append("lower_triangular")
        if strict_lower <= tol and strict_upper <= tol:
            tags.append("diagonal")

        identity = np.eye(rows, dtype=sample.dtype)
        gram = sample.conj().T @ sample
        orthogonality_error = _relative_error(gram - identity, identity)
        if orthogonality_error <= tol:
            tags.append("orthogonal_or_unitary")

        try:
            np.linalg.cholesky(sample)
            tags.append("positive_definite")
        except np.linalg.LinAlgError:
            pass

    try:
        numerical_rank = int(np.linalg.matrix_rank(sample))
    except np.linalg.LinAlgError:
        numerical_rank = 0
    if numerical_rank < min(rows, cols):
        tags.append("singular_or_rank_deficient")

    try:
        condition_estimate = float(np.linalg.cond(sample))
    except np.linalg.LinAlgError:
        condition_estimate = float("inf")
    if not np.isfinite(condition_estimate) or condition_estimate > 1e12:
        tags.append("ill_conditioned")

    lower_bandwidth, upper_bandwidth = _nonzero_bandwidth(sample, tol)
    frobenius_norm = float(np.linalg.norm(sample))
    one_norm = float(np.linalg.norm(sample, ord=1))
    infinity_norm = float(np.linalg.norm(sample, ord=np.inf))

    layout = layout_descriptor(
        array,
        name=name,
        device_kind=device_kind,
        device_id=device_id,
    )
    diagnostics = list(
        _merge_unique_diagnostics(
            dense_array_diagnostics(
                sample,
                name=name or "matrix_property_archive",
                empty_code="HALA_LINALG_ARCHIVE_EMPTY",
                nonfinite_code="HALA_LINALG_ARCHIVE_NONFINITE",
            ),
            layout.diagnostics,
        )
    )
    if batch_shape:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_PROPERTY_ARCHIVE_BATCH_SAMPLE",
                severity=DiagnosticSeverity.INFO,
                message=f"{name or 'matrix'} property archive summarizes the first dense batch sample",
                context={"batch_shape": list(batch_shape)},
            )
        )
    if condition_estimate > 1e12 or not np.isfinite(condition_estimate):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_ARCHIVE_ILL_CONDITIONED",
                severity=DiagnosticSeverity.WARNING,
                message=f"{name or 'matrix'} exceeds the dense-linalg conditioning guidance",
                context={"condition_estimate": condition_estimate},
            )
        )

    return DenseMatrixPropertyArchive(
        version_tag="dense-matrix-property-archive.v1",
        name=name,
        source_kind=source_kind,
        batch_shape=batch_shape,
        matrix_shape=matrix_shape,
        dtype=str(sample.dtype),
        property_tags=tuple(sorted(set(tags))),
        layout=layout,
        symmetry_error=float(symmetry_error),
        hermitian_error=float(hermitian_error),
        orthogonality_error=float(orthogonality_error),
        lower_bandwidth=int(lower_bandwidth),
        upper_bandwidth=int(upper_bandwidth),
        diagonal_min_abs=float(diagonal_min_abs),
        diagonal_max_abs=float(diagonal_max_abs),
        numerical_rank=int(numerical_rank),
        condition_estimate=float(condition_estimate),
        frobenius_norm=float(frobenius_norm),
        one_norm=float(one_norm),
        infinity_norm=float(infinity_norm),
        diagnostics=tuple(diagnostics),
    )


def workspace_budget_table(
    operation: str,
    matrix: Any,
    *,
    rhs: Any = None,
    strategy: DenseWorkspaceStrategy | str = DenseWorkspaceStrategy.OPTIMAL,
    algorithm: Optional[str] = None,
) -> DenseWorkspaceBudgetTable:
    resolved_strategy = DenseWorkspaceStrategy(strategy)
    array, source_kind = _coerce_dense_input(matrix)
    sample, _, matrix_shape = _matrix_sample(array)
    rows, cols = matrix_shape
    itemsize = max(int(sample.itemsize), 8)

    rhs_array = None
    rhs_shape = None
    nrhs = 0
    rhs_bytes = 0
    if rhs is not None:
        rhs_array, _ = _coerce_dense_input(rhs)
        rhs_shape = _shape_tuple(rhs_array.shape)
        if rhs_array.ndim == 1:
            nrhs = 1
        else:
            nrhs = int(rhs_array.shape[-1])
        rhs_bytes = int(np.asarray(rhs_array).nbytes)

    strategy_codes = {
        DenseWorkspaceStrategy.AUTO: 0,
        DenseWorkspaceStrategy.MINIMAL: 1,
        DenseWorkspaceStrategy.OPTIMAL: 2,
        DenseWorkspaceStrategy.USER_BUFFER: 3,
    }
    native_table = _native_workspace_budget_table(
        operation,
        array,
        rhs=None if rhs_array is None else np.asarray(rhs_array),
        strategy_code=strategy_codes[resolved_strategy],
    )
    if native_table is not None:
        minimal_bytes = int(native_table.minimal_workspace_bytes)
        recommended_bytes = int(native_table.recommended_workspace_bytes)
        result_bytes = int(native_table.result_storage_bytes)
        peak_bytes = int(native_table.peak_workspace_bytes)
        entries = (
            DenseWorkspaceBudgetEntry(
                name="input_matrix",
                category="input",
                bytes=int(native_table.input_matrix_bytes),
                reusable=False,
                shared_allocator_group=None,
            ),
            DenseWorkspaceBudgetEntry(
                name="rhs_payload",
                category="input",
                bytes=int(native_table.rhs_bytes),
                reusable=False,
                shared_allocator_group=None,
            ),
            DenseWorkspaceBudgetEntry(
                name="result_payload",
                category="result",
                bytes=result_bytes,
                reusable=True,
                shared_allocator_group="dense_linalg_results",
            ),
            DenseWorkspaceBudgetEntry(
                name="workspace_minimal",
                category="workspace",
                bytes=minimal_bytes,
                reusable=True,
                shared_allocator_group="dense_linalg_workspace",
            ),
            DenseWorkspaceBudgetEntry(
                name="workspace_recommended",
                category="workspace",
                bytes=recommended_bytes,
                reusable=True,
                shared_allocator_group="dense_linalg_workspace",
            ),
        )
        diagnostics = list(
            _native_workspace_diagnostics(
                int(native_table.diagnostic_flags),
                minimal=minimal_bytes,
                recommended=recommended_bytes,
            )
        )
        if source_kind == "sparse_materialized":
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_LINALG_WORKSPACE_MATERIALIZED_FROM_SPARSE",
                    severity=DiagnosticSeverity.INFO,
                    message="workspace budgeting includes dense materialization of a sparse input",
                    context={"matrix_shape": list(matrix_shape)},
                )
            )
        return DenseWorkspaceBudgetTable(
            version_tag="dense-workspace-budget-table.v1",
            operation=str(operation),
            algorithm=str(algorithm or operation),
            matrix_shape=matrix_shape,
            rhs_shape=rhs_shape,
            strategy=resolved_strategy,
            source_kind=source_kind,
            entries=entries,
            minimal_workspace_bytes=minimal_bytes,
            recommended_workspace_bytes=recommended_bytes,
            peak_workspace_bytes=peak_bytes,
            result_storage_bytes=result_bytes,
            reusable_workspace_bytes=int(native_table.reusable_workspace_bytes),
            diagnostics=tuple(diagnostics),
        )

    minimal_bytes = _workspace_budget_bytes(
        operation,
        rows,
        cols,
        nrhs,
        itemsize,
        DenseWorkspaceStrategy.MINIMAL,
    )
    recommended_bytes = _workspace_budget_bytes(
        operation,
        rows,
        cols,
        nrhs,
        itemsize,
        resolved_strategy,
    )
    result_bytes = _result_storage_bytes(operation, rows, cols, nrhs, itemsize)
    peak_bytes = int(sample.nbytes + rhs_bytes + result_bytes + recommended_bytes)

    entries = (
        DenseWorkspaceBudgetEntry(
            name="input_matrix",
            category="input",
            bytes=int(sample.nbytes),
            reusable=False,
            shared_allocator_group=None,
        ),
        DenseWorkspaceBudgetEntry(
            name="rhs_payload",
            category="input",
            bytes=rhs_bytes,
            reusable=False,
            shared_allocator_group=None,
        ),
        DenseWorkspaceBudgetEntry(
            name="result_payload",
            category="result",
            bytes=result_bytes,
            reusable=True,
            shared_allocator_group="dense_linalg_results",
        ),
        DenseWorkspaceBudgetEntry(
            name="workspace_minimal",
            category="workspace",
            bytes=minimal_bytes,
            reusable=True,
            shared_allocator_group="dense_linalg_workspace",
        ),
        DenseWorkspaceBudgetEntry(
            name="workspace_recommended",
            category="workspace",
            bytes=recommended_bytes,
            reusable=True,
            shared_allocator_group="dense_linalg_workspace",
        ),
    )

    diagnostics = []
    if source_kind == "sparse_materialized":
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_WORKSPACE_MATERIALIZED_FROM_SPARSE",
                severity=DiagnosticSeverity.INFO,
                message="workspace budgeting includes dense materialization of a sparse input",
                context={"matrix_shape": list(matrix_shape)},
            )
        )
    if recommended_bytes > minimal_bytes:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_WORKSPACE_REUSE_RECOMMENDED",
                severity=DiagnosticSeverity.INFO,
                message="recommended dense-linalg workspace exceeds the minimal scratch path",
                context={
                    "minimal_workspace_bytes": minimal_bytes,
                    "recommended_workspace_bytes": recommended_bytes,
                },
            )
        )

    return DenseWorkspaceBudgetTable(
        version_tag="dense-workspace-budget-table.v1",
        operation=str(operation),
        algorithm=str(algorithm or operation),
        matrix_shape=matrix_shape,
        rhs_shape=rhs_shape,
        strategy=resolved_strategy,
        source_kind=source_kind,
        entries=entries,
        minimal_workspace_bytes=minimal_bytes,
        recommended_workspace_bytes=recommended_bytes,
        peak_workspace_bytes=peak_bytes,
        result_storage_bytes=result_bytes,
        reusable_workspace_bytes=recommended_bytes,
        diagnostics=tuple(diagnostics),
    )


def _ensure_array(value: Any) -> np.ndarray:
    array, _ = _coerce_dense_input(value)
    return np.asarray(array)


def _extract_lu(result: Any) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    if hasattr(result, "permutation") and hasattr(result, "lower") and hasattr(result, "upper"):
        return (
            np.asarray(result.permutation),
            np.asarray(result.lower),
            np.asarray(result.upper),
        )
    if isinstance(result, tuple) and len(result) == 3:
        return tuple(_ensure_array(item) for item in result)  # type: ignore[return-value]
    raise TypeError("unable to interpret LU result payload")


def _extract_qr(result: Any) -> tuple[np.ndarray, np.ndarray]:
    if hasattr(result, "q") and hasattr(result, "r"):
        return np.asarray(result.q), np.asarray(result.r)
    if isinstance(result, tuple) and len(result) == 2:
        return _ensure_array(result[0]), _ensure_array(result[1])
    raise TypeError("unable to interpret QR result payload")


def _extract_cholesky(result: Any) -> np.ndarray:
    if hasattr(result, "factor"):
        return np.asarray(result.factor)
    return _ensure_array(result)


def _extract_ldl(result: Any) -> tuple[np.ndarray, np.ndarray]:
    if hasattr(result, "lower") and hasattr(result, "diagonal"):
        return np.asarray(result.lower), np.asarray(result.diagonal)
    if isinstance(result, tuple) and len(result) >= 2:
        return _ensure_array(result[0]), _ensure_array(result[1])
    raise TypeError("unable to interpret LDL result payload")


def _extract_svd(result: Any) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    if hasattr(result, "u") and hasattr(result, "s") and hasattr(result, "vt"):
        return np.asarray(result.u), np.asarray(result.s), np.asarray(result.vt)
    if isinstance(result, tuple) and len(result) == 3:
        return _ensure_array(result[0]), _ensure_array(result[1]), _ensure_array(result[2])
    raise TypeError("unable to interpret SVD result payload")


def _extract_eig(result: Any) -> tuple[np.ndarray, np.ndarray]:
    if hasattr(result, "values") and hasattr(result, "vectors"):
        return np.asarray(result.values), np.asarray(result.vectors)
    if isinstance(result, tuple) and len(result) == 2:
        return _ensure_array(result[0]), _ensure_array(result[1])
    raise TypeError("unable to interpret eigen result payload")


def _extract_solution(result: Any) -> np.ndarray:
    if hasattr(result, "solution"):
        return _ensure_array(result.solution)
    if isinstance(result, tuple) and len(result) >= 1:
        return _ensure_array(result[0])
    return _ensure_array(result)


def _extract_matrix_function_result(result: Any) -> np.ndarray:
    if hasattr(result, "result"):
        return _ensure_array(result.result)
    if hasattr(result, "legacy_result"):
        return _ensure_array(result.legacy_result)
    return _ensure_array(result)


def result_validation_report(
    operation: str,
    matrix: Any,
    result: Any,
    *,
    rhs: Any = None,
    expected: Any = None,
    method: Optional[str] = None,
    thresholds: Optional[Mapping[str, float]] = None,
) -> DenseResultValidationReport:
    operation_name = str(operation)
    matrix_array = _ensure_array(matrix)
    rhs_array = None if rhs is None else _ensure_array(rhs)
    resolved_thresholds = dict(_default_validation_thresholds(operation_name))
    if thresholds is not None:
        resolved_thresholds.update({str(key): float(value) for key, value in thresholds.items()})
    effective_thresholds = dict(resolved_thresholds)
    if expected is not None:
        reference_threshold = effective_thresholds.get("reference_error")
        if reference_threshold is None:
            reference_threshold = effective_thresholds.get("direct_error")
        if reference_threshold is None and effective_thresholds:
            reference_threshold = min(float(value) for value in effective_thresholds.values())
        if reference_threshold is None:
            reference_threshold = 1e-8
        effective_thresholds = {"reference_error": float(reference_threshold)}
    metrics: Dict[str, float] = {}
    diagnostics = []
    validation_mode = DenseValidationMode.RECONSTRUCTION
    native_status = 0
    native_flags = 0
    used_native = False
    computation_error: Optional[Exception] = None

    native_report = _native_validation_report(
        operation_name,
        matrix_array,
        result,
        rhs=rhs_array,
        expected=expected,
    )
    if native_report is not None:
        report_payload, native_status = native_report
        native_flags = int(report_payload.diagnostic_flags)
        used_native = True
        validation_mode = _native_validation_mode(int(report_payload.validation_mode))
        metrics = _native_validation_metrics(
            operation_name,
            report_payload,
            expected=expected,
        )
        diagnostics.extend(
            _native_validation_diagnostics(
                native_flags,
                operation=operation_name,
                metrics=metrics,
                thresholds=effective_thresholds,
                status=native_status,
            )
        )
    else:
        try:
            if operation_name == "lu":
                permutation, lower, upper = _extract_lu(result)
                left = permutation @ matrix_array
                right = lower @ upper
                metrics["reconstruction_error"] = _relative_error(left - right, left)
                metrics["lower_unit_diagonal_error"] = _max_abs(np.diag(lower) - 1.0)
                metrics["upper_triangle_error"] = _max_abs(np.tril(upper, k=-1))
            elif operation_name == "qr":
                q_value, r_value = _extract_qr(result)
                metrics["reconstruction_error"] = _relative_error(
                    q_value @ r_value - matrix_array,
                    matrix_array,
                )
                identity = np.eye(q_value.shape[1], dtype=q_value.dtype)
                metrics["orthogonality_error"] = _relative_error(
                    q_value.conj().T @ q_value - identity,
                    identity,
                )
            elif operation_name == "cholesky":
                factor = _extract_cholesky(result)
                metrics["reconstruction_error"] = _relative_error(
                    factor @ factor.conj().T - matrix_array,
                    matrix_array,
                )
                metrics["triangular_error"] = _max_abs(np.triu(factor, k=1))
            elif operation_name == "ldl":
                lower, diagonal = _extract_ldl(result)
                diagonal_matrix = np.diag(np.asarray(diagonal))
                metrics["reconstruction_error"] = _relative_error(
                    lower @ diagonal_matrix @ lower.conj().T - matrix_array,
                    matrix_array,
                )
                metrics["lower_unit_diagonal_error"] = _max_abs(np.diag(lower) - 1.0)
                metrics["triangular_error"] = _max_abs(np.triu(lower, k=1))
            elif operation_name == "svd":
                u_value, s_value, vt_value = _extract_svd(result)
                sigma = np.diag(np.asarray(s_value))
                metrics["reconstruction_error"] = _relative_error(
                    u_value @ sigma @ vt_value - matrix_array,
                    matrix_array,
                )
                left_identity = np.eye(u_value.shape[1], dtype=u_value.dtype)
                right_identity = np.eye(vt_value.shape[0], dtype=vt_value.dtype)
                metrics["left_orthogonality_error"] = _relative_error(
                    u_value.conj().T @ u_value - left_identity,
                    left_identity,
                )
                metrics["right_orthogonality_error"] = _relative_error(
                    vt_value @ vt_value.conj().T - right_identity,
                    right_identity,
                )
            elif operation_name in {"eig", "eigh"}:
                values, vectors = _extract_eig(result)
                metrics["eigen_residual"] = _relative_error(
                    matrix_array @ vectors - vectors @ np.diag(values),
                    vectors @ np.diag(values),
                )
                validation_mode = DenseValidationMode.RESIDUAL
                if operation_name == "eigh":
                    identity = np.eye(vectors.shape[1], dtype=vectors.dtype)
                    metrics["vector_orthogonality_error"] = _relative_error(
                        vectors.conj().T @ vectors - identity,
                        identity,
                    )
            elif operation_name == "solve":
                solution = _extract_solution(result)
                if rhs_array is None:
                    raise ValueError("solve validation requires rhs")
                residual = matrix_array @ solution - rhs_array
                metrics["residual_norm"] = _relative_error(residual, rhs_array)
                validation_mode = DenseValidationMode.RESIDUAL
            elif operation_name == "lstsq":
                solution = _extract_solution(result)
                if rhs_array is None:
                    raise ValueError("lstsq validation requires rhs")
                residual = matrix_array @ solution - rhs_array
                metrics["residual_norm"] = _relative_error(residual, rhs_array)
                validation_mode = DenseValidationMode.RESIDUAL
            else:
                actual = (
                    _extract_matrix_function_result(result)
                    if operation_name in {"expm", "logm", "sqrtm", "powm", "sinm", "cosm"}
                    else _ensure_array(result)
                )
                reference = matrix_array if expected is None else _ensure_array(expected)
                metrics["direct_error"] = _relative_error(actual - reference, reference)
                validation_mode = DenseValidationMode.DIRECT_REFERENCE

            if expected is not None:
                validation_mode = DenseValidationMode.DIRECT_REFERENCE
                expected_array = _ensure_array(expected)
                actual_array = _native_validation_reference_array(operation_name, result)
                metrics["reference_error"] = _relative_error(actual_array - expected_array, expected_array)
        except Exception as exc:
            computation_error = exc
            validation_mode = (
                DenseValidationMode.RESIDUAL
                if operation_name in {"eig", "eigh", "solve", "lstsq"}
                else (
                    DenseValidationMode.DIRECT_REFERENCE
                    if expected is not None
                    else DenseValidationMode.RECONSTRUCTION
                )
            )
            metrics = {
                str(key): float("inf")
                for key in effective_thresholds
            }
            if not metrics:
                metrics["validation_exception"] = float("inf")

    contract_failure = bool(
        native_flags
        & (
            _NATIVE_DIAGNOSTIC_DIMENSION_MISMATCH
            | _NATIVE_DIAGNOSTIC_UNSUPPORTED_DTYPE
            | _NATIVE_DIAGNOSTIC_NON_MATRIX_INPUT
            | _NATIVE_DIAGNOSTIC_NULL_INPUT
        )
    )
    if computation_error is not None:
        passed = False
    elif effective_thresholds:
        passed = (not contract_failure) and all(
            float(metrics.get(key, float("inf"))) <= float(value)
            for key, value in effective_thresholds.items()
        )
    elif used_native:
        passed = (not contract_failure) and not bool(native_flags & _NATIVE_DIAGNOSTIC_VALIDATION_FAILED)
    else:
        passed = True

    diagnostic_codes = {record.code for record in diagnostics}
    if computation_error is not None and "HALA_LINALG_VALIDATION_FAILED" not in diagnostic_codes:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_VALIDATION_FAILED",
                severity=DiagnosticSeverity.WARNING,
                message=f"{operation_name} validation could not be completed with the frozen dense-linalg contract",
                context={
                    "error": str(computation_error),
                    "thresholds": {key: float(value) for key, value in effective_thresholds.items()},
                },
            )
        )
    elif passed and "HALA_LINALG_VALIDATION_PASSED" not in diagnostic_codes:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_VALIDATION_PASSED",
                severity=DiagnosticSeverity.INFO,
                message=f"{operation_name} validation satisfies the frozen dense-linalg thresholds",
                context={"metrics": {key: float(value) for key, value in metrics.items()}},
            )
        )
    elif not passed and "HALA_LINALG_VALIDATION_FAILED" not in diagnostic_codes:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_VALIDATION_FAILED",
                severity=DiagnosticSeverity.WARNING,
                message=f"{operation_name} validation exceeds the frozen dense-linalg thresholds",
                context={
                    "metrics": {key: float(value) for key, value in metrics.items()},
                    "thresholds": {key: float(value) for key, value in effective_thresholds.items()},
                },
            )
        )

    return DenseResultValidationReport(
        version_tag="dense-result-validation-report.v1",
        operation=operation_name,
        method=str(method or getattr(result, "method", operation_name)),
        validation_mode=validation_mode,
        input_shape=_shape_tuple(matrix_array.shape),
        rhs_shape=None if rhs_array is None else _shape_tuple(rhs_array.shape),
        metrics={key: float(value) for key, value in metrics.items()},
        thresholds={key: float(value) for key, value in effective_thresholds.items()},
        passed=bool(passed),
        diagnostics=tuple(diagnostics),
    )


def _preview_rows(value: Any, *, max_rows: int = 4, max_cols: int = 4) -> Tuple[Tuple[float, ...], ...]:
    array_value = np.asarray(_ensure_array(value))
    if array_value.ndim == 0:
        scalar = array_value.item()
        if isinstance(scalar, complex):
            scalar = abs(scalar)
        return ((float(scalar),),)

    preview = np.asarray(array_value)
    if preview.ndim == 1:
        preview = preview.reshape(1, -1)
    elif preview.ndim > 2:
        preview = preview.reshape(preview.shape[0], -1)

    row_count = min(int(preview.shape[0]), max_rows)
    col_count = min(int(preview.shape[1]), max_cols)
    rows = []
    for row in range(row_count):
        row_items = []
        for col in range(col_count):
            scalar = np.asarray(preview[row, col]).item()
            if isinstance(scalar, complex):
                scalar = abs(scalar)
            row_items.append(float(scalar))
        rows.append(tuple(row_items))
    return tuple(rows)


def _primary_result_name_and_array(operation: str, result: Any) -> Tuple[str, np.ndarray]:
    if operation == "lu":
        return "upper_factor", _extract_lu(result)[2]
    if operation == "qr":
        return "r_factor", _extract_qr(result)[1]
    if operation == "cholesky":
        return "factor", _extract_cholesky(result)
    if operation == "ldl":
        return "diagonal_factor", _extract_ldl(result)[1]
    if operation == "svd":
        return "singular_values", _extract_svd(result)[1]
    if operation in {"eig", "eigh"}:
        return "eigenvalues", _extract_eig(result)[0]
    if operation in {"solve", "lstsq"}:
        return "solution", _extract_solution(result)
    if operation in {"expm", "logm", "sqrtm", "powm", "sinm", "cosm"}:
        return "result_matrix", _extract_matrix_function_result(result)
    return "solution", _ensure_array(result)


def _acceptance_case_by_id(case_id: str) -> DenseAcceptanceCase:
    case = hala_dense_linalg_acceptance_case(case_id)
    if case is None:
        raise KeyError(f"unknown dense-linalg acceptance case: {case_id}")
    return case


def _default_reference_profile(case: DenseAcceptanceCase) -> str:
    if case.reference_profile:
        return case.reference_profile
    if case.operation in {"lu", "qr", "cholesky", "ldl", "svd", "eigh", "solve", "lstsq"}:
        return "eigen_blas_lapack_capability_threshold"
    return "matlab_linear_algebra_workflow_reference"


def _reference_hardware_lane() -> str:
    return "native_dense_reference" if load_dense_linalg_bridge() is not None else "numpy_reference"


def _metric_passes(comparator: str, actual: float, threshold: float) -> bool:
    if comparator == ">=":
        return actual >= threshold
    if comparator == "<=":
        return actual <= threshold
    raise ValueError(f"unsupported comparator: {comparator}")


def _validation_ratio(report: DenseResultValidationReport) -> float:
    ratios = []
    for metric_id, threshold in report.thresholds.items():
        if float(threshold) <= 0.0:
            continue
        ratios.append(float(report.metrics.get(metric_id, 0.0)) / float(threshold))
    return max(ratios, default=0.0)


def _coverage_ratio(required_items: Sequence[str], present_items: Sequence[str]) -> float:
    required = {str(item) for item in required_items}
    if not required:
        return 1.0
    present = {str(item) for item in present_items}
    return float(len(required & present) / len(required))


def _execute_public_operation(operation: str, matrix: Any, rhs: Optional[Any]) -> Any:
    from . import cholesky, eig, eigh, ldl, lstsq, lu, qr, solve, svd

    if operation == "lu":
        return lu(matrix, return_result=True)
    if operation == "qr":
        return qr(matrix, return_result=True)
    if operation == "cholesky":
        return cholesky(matrix, return_result=True)
    if operation == "ldl":
        return ldl(matrix, return_result=True)
    if operation == "svd":
        return svd(matrix, return_result=True)
    if operation == "eig":
        return eig(matrix, return_result=True)
    if operation == "eigh":
        return eigh(matrix, return_result=True)
    if operation == "solve":
        if rhs is None:
            raise ValueError("solve requires rhs")
        return solve(matrix, rhs, return_result=True)
    if operation == "lstsq":
        if rhs is None:
            raise ValueError("lstsq requires rhs")
        return lstsq(matrix, rhs, return_result=True)
    raise ValueError(f"unsupported dense-linalg operation: {operation}")


def _workflow_bundle_from_contract(
    contract: DenseLinalgWorkflowContract,
    operation: str,
    sample_id: str,
    *,
    result_pack: Optional[DenseLinalgResultObjectPack],
    cache_pack: Optional[DenseLinalgWorkspaceCachePack],
    asset_path: Optional[str] = None,
) -> DenseLinalgWorkflowBundle:
    integration_targets = (
        result_pack.workspace_targets
        if result_pack is not None
        else (
            cache_pack.workspace_targets
            if cache_pack is not None
            else tuple(str(item) for item in _foundation_asset().get("integration_targets", ()))
        )
    )
    diagnostics = _merge_unique_diagnostics(
        result_pack.diagnostics if result_pack is not None else (),
        cache_pack.diagnostics if cache_pack is not None else (),
        (
            DiagnosticRecord(
                code="HALA_LINALG_WORKFLOW_BUNDLE_READY",
                severity=DiagnosticSeverity.INFO,
                message=f"{contract.display_name} is served by the frozen dense-linalg workflow bundle",
                context={
                    "workflow_id": contract.workflow_id,
                    "operation": str(operation),
                    "sample_id": sample_id,
                    "required_objects": list(contract.required_objects),
                    "reference_profile": contract.reference_profile,
                    "integration_targets": list(integration_targets),
                },
            ),
        ),
    )
    return DenseLinalgWorkflowBundle(
        workflow_id=contract.workflow_id,
        display_name=contract.display_name,
        operation=str(operation),
        sample_id=sample_id,
        result_object_pack=result_pack,
        workspace_cache_pack=cache_pack,
        integration_targets=integration_targets,
        diagnostics=diagnostics,
        asset_path=str(
            asset_path
            or f"linear_algebra_result_object_package/workflow_bundle/{sample_id}.{contract.workflow_id}"
        ),
    )


def dense_linalg_workflow_bundle(
    workflow_id: str,
    operation: str,
    matrix: Any,
    *,
    result: Any = None,
    rhs: Any = None,
    thresholds: Optional[Mapping[str, float]] = None,
    sample_id: Optional[str] = None,
    strategy: DenseWorkspaceStrategy | str = DenseWorkspaceStrategy.OPTIMAL,
    method: Optional[str] = None,
    asset_path: Optional[str] = None,
) -> DenseLinalgWorkflowBundle:
    contract_map = _workflow_contract_map()
    if workflow_id not in contract_map:
        raise ValueError(f"unsupported workflow_id: {workflow_id}")

    contract = contract_map[workflow_id]
    matrix_input = matrix
    rhs_input = rhs
    identifier = str(sample_id or f"{workflow_id}.{operation}")
    resolved_result = result
    if resolved_result is None:
        resolved_result = _execute_public_operation(str(operation), matrix_input, rhs_input)

    result_pack = None
    cache_pack = None
    if "linear_algebra_result_object_package/result_object_pack" in contract.outputs:
        result_pack = dense_linalg_result_object_pack(
            operation,
            matrix_input,
            resolved_result,
            rhs=rhs_input,
            thresholds=thresholds,
            sample_id=identifier,
            workflow_bindings=(workflow_id,),
            strategy=strategy,
            method=method,
        )
    if "decomposition_workspace_cache_package/workspace_cache_pack" in contract.outputs:
        cache_pack = dense_linalg_workspace_cache_pack(
            operation,
            matrix_input,
            resolved_result,
            rhs=rhs_input,
            thresholds=thresholds,
            sample_id=identifier,
            strategy=strategy,
            method=method,
        )

    return _workflow_bundle_from_contract(
        contract,
        str(operation),
        identifier,
        result_pack=result_pack,
        cache_pack=cache_pack,
        asset_path=asset_path,
    )


def hala_dense_linalg_workflow_bundle(
    workflow_id: str,
    operation: str,
    matrix: Any,
    *,
    result: Any = None,
    rhs: Any = None,
    thresholds: Optional[Mapping[str, float]] = None,
    sample_id: Optional[str] = None,
    strategy: DenseWorkspaceStrategy | str = DenseWorkspaceStrategy.OPTIMAL,
    method: Optional[str] = None,
    asset_path: Optional[str] = None,
) -> DenseLinalgWorkflowBundle:
    return dense_linalg_workflow_bundle(
        workflow_id,
        operation,
        matrix,
        result=result,
        rhs=rhs,
        thresholds=thresholds,
        sample_id=sample_id,
        strategy=strategy,
        method=method,
        asset_path=asset_path,
    )


def dense_linalg_modeling_workflow_bundle(
    operation: str,
    matrix: Any,
    *,
    result: Any = None,
    rhs: Any = None,
    thresholds: Optional[Mapping[str, float]] = None,
    sample_id: Optional[str] = None,
    strategy: DenseWorkspaceStrategy | str = DenseWorkspaceStrategy.OPTIMAL,
    method: Optional[str] = None,
    asset_path: Optional[str] = None,
) -> DenseLinalgWorkflowBundle:
    return dense_linalg_workflow_bundle(
        "matrix_tensor_object_modeling",
        operation,
        matrix,
        result=result,
        rhs=rhs,
        thresholds=thresholds,
        sample_id=sample_id or f"matrix_tensor_object_modeling.{operation}",
        strategy=strategy,
        method=method,
        asset_path=asset_path,
    )


def hala_dense_linalg_modeling_workflow_bundle(
    operation: str,
    matrix: Any,
    *,
    result: Any = None,
    rhs: Any = None,
    thresholds: Optional[Mapping[str, float]] = None,
    sample_id: Optional[str] = None,
    strategy: DenseWorkspaceStrategy | str = DenseWorkspaceStrategy.OPTIMAL,
    method: Optional[str] = None,
    asset_path: Optional[str] = None,
) -> DenseLinalgWorkflowBundle:
    return dense_linalg_modeling_workflow_bundle(
        operation,
        matrix,
        result=result,
        rhs=rhs,
        thresholds=thresholds,
        sample_id=sample_id,
        strategy=strategy,
        method=method,
        asset_path=asset_path,
    )


def dense_linalg_loading_workflow_bundle(
    operation: str,
    matrix: Any,
    *,
    result: Any = None,
    rhs: Any = None,
    thresholds: Optional[Mapping[str, float]] = None,
    sample_id: Optional[str] = None,
    strategy: DenseWorkspaceStrategy | str = DenseWorkspaceStrategy.OPTIMAL,
    method: Optional[str] = None,
    asset_path: Optional[str] = None,
) -> DenseLinalgWorkflowBundle:
    return dense_linalg_workflow_bundle(
        "dense_sparse_preparation_loading",
        operation,
        matrix,
        result=result,
        rhs=rhs,
        thresholds=thresholds,
        sample_id=sample_id or f"dense_sparse_preparation_loading.{operation}",
        strategy=strategy,
        method=method,
        asset_path=asset_path,
    )


def hala_dense_linalg_loading_workflow_bundle(
    operation: str,
    matrix: Any,
    *,
    result: Any = None,
    rhs: Any = None,
    thresholds: Optional[Mapping[str, float]] = None,
    sample_id: Optional[str] = None,
    strategy: DenseWorkspaceStrategy | str = DenseWorkspaceStrategy.OPTIMAL,
    method: Optional[str] = None,
    asset_path: Optional[str] = None,
) -> DenseLinalgWorkflowBundle:
    return dense_linalg_loading_workflow_bundle(
        operation,
        matrix,
        result=result,
        rhs=rhs,
        thresholds=thresholds,
        sample_id=sample_id,
        strategy=strategy,
        method=method,
        asset_path=asset_path,
    )


def dense_linalg_strategy_workflow_bundle(
    operation: str,
    matrix: Any,
    *,
    result: Any = None,
    rhs: Any = None,
    thresholds: Optional[Mapping[str, float]] = None,
    sample_id: Optional[str] = None,
    strategy: DenseWorkspaceStrategy | str = DenseWorkspaceStrategy.OPTIMAL,
    method: Optional[str] = None,
    asset_path: Optional[str] = None,
) -> DenseLinalgWorkflowBundle:
    return dense_linalg_workflow_bundle(
        "decomposition_and_solver_strategy_configuration",
        operation,
        matrix,
        result=result,
        rhs=rhs,
        thresholds=thresholds,
        sample_id=sample_id or f"decomposition_and_solver_strategy_configuration.{operation}",
        strategy=strategy,
        method=method,
        asset_path=asset_path,
    )


def hala_dense_linalg_strategy_workflow_bundle(
    operation: str,
    matrix: Any,
    *,
    result: Any = None,
    rhs: Any = None,
    thresholds: Optional[Mapping[str, float]] = None,
    sample_id: Optional[str] = None,
    strategy: DenseWorkspaceStrategy | str = DenseWorkspaceStrategy.OPTIMAL,
    method: Optional[str] = None,
    asset_path: Optional[str] = None,
) -> DenseLinalgWorkflowBundle:
    return dense_linalg_strategy_workflow_bundle(
        operation,
        matrix,
        result=result,
        rhs=rhs,
        thresholds=thresholds,
        sample_id=sample_id,
        strategy=strategy,
        method=method,
        asset_path=asset_path,
    )


def dense_linalg_result_object_pack(
    operation: str,
    matrix: Any,
    result: Any,
    *,
    rhs: Any = None,
    thresholds: Optional[Mapping[str, float]] = None,
    sample_id: Optional[str] = None,
    workflow_bindings: Sequence[str] = (),
    strategy: DenseWorkspaceStrategy | str = DenseWorkspaceStrategy.OPTIMAL,
    method: Optional[str] = None,
    asset_path: Optional[str] = None,
) -> DenseLinalgResultObjectPack:
    matrix_input = matrix
    rhs_input = rhs
    identifier = str(sample_id or f"{operation}_result")
    layout = layout_descriptor(matrix_input, name=f"{identifier}.matrix")
    archive = matrix_property_archive(matrix_input, name=f"{identifier}.matrix")
    workspace = workspace_budget_table(operation, matrix_input, rhs=rhs_input, strategy=strategy)
    validation = result_validation_report(
        operation,
        matrix_input,
        result,
        rhs=rhs_input,
        method=method,
        thresholds=thresholds,
    )
    result_name, primary_array = _primary_result_name_and_array(operation, result)
    diagnostics = _merge_unique_diagnostics(
        layout.diagnostics,
        archive.diagnostics,
        workspace.diagnostics,
        validation.diagnostics,
        dense_array_diagnostics(
            primary_array,
            name=f"{identifier}.{result_name}",
            empty_code="HALA_LINALG_RESULT_PACK_EMPTY",
            nonfinite_code="HALA_LINALG_RESULT_PACK_NONFINITE",
        ),
        (
            DiagnosticRecord(
                code="HALA_LINALG_RESULT_PACK_READY",
                severity=DiagnosticSeverity.INFO,
                message="dense-linalg result object pack is ready for workspace, scheduler, and project integration",
                context={
                    "sample_id": identifier,
                    "operation": str(operation),
                },
            ),
        ),
    )
    return DenseLinalgResultObjectPack(
        pack_id=f"result_object_pack.{identifier}",
        sample_id=identifier,
        operation=str(operation),
        primary_result_name=result_name,
        primary_result_shape=_shape_tuple(primary_array.shape),
        primary_result_preview=_preview_rows(primary_array),
        layout_descriptor=layout,
        matrix_property_archive=archive,
        workspace_budget_table=workspace,
        result_validation_report=validation,
        workspace_targets=tuple(str(item) for item in _foundation_asset().get("integration_targets", ())),
        workflow_bindings=tuple(str(name) for name in workflow_bindings),
        diagnostics=diagnostics,
        asset_path=str(
            asset_path
            or f"linear_algebra_result_object_package/result_object_pack/{identifier}"
        ),
    )


def dense_linalg_workspace_cache_pack(
    operation: str,
    matrix: Any,
    result: Any,
    *,
    rhs: Any = None,
    thresholds: Optional[Mapping[str, float]] = None,
    sample_id: Optional[str] = None,
    strategy: DenseWorkspaceStrategy | str = DenseWorkspaceStrategy.OPTIMAL,
    method: Optional[str] = None,
    asset_path: Optional[str] = None,
) -> DenseLinalgWorkspaceCachePack:
    resolved_strategy = DenseWorkspaceStrategy(strategy)
    result_pack = dense_linalg_result_object_pack(
        operation,
        matrix,
        result,
        rhs=rhs,
        thresholds=thresholds,
        sample_id=sample_id,
        strategy=resolved_strategy,
        method=method,
    )
    diagnostics = _merge_unique_diagnostics(
        result_pack.layout_descriptor.diagnostics,
        result_pack.matrix_property_archive.diagnostics,
        result_pack.workspace_budget_table.diagnostics,
        result_pack.result_validation_report.diagnostics,
        (
            DiagnosticRecord(
                code="HALA_LINALG_CACHE_PACK_READY",
                severity=DiagnosticSeverity.INFO,
                message="dense-linalg decomposition workspace cache pack is frozen against the shared allocator model",
                context={
                    "sample_id": result_pack.sample_id,
                    "reusable_workspace_bytes": int(result_pack.workspace_budget_table.reusable_workspace_bytes),
                    "hardware_lane": _reference_hardware_lane(),
                },
            ),
        ),
    )
    return DenseLinalgWorkspaceCachePack(
        pack_id=f"workspace_cache_pack.{result_pack.sample_id}",
        sample_id=result_pack.sample_id,
        operation=str(operation),
        strategy=resolved_strategy,
        hardware_lane=_reference_hardware_lane(),
        reusable_allocator_group="dense_linalg_workspace",
        layout_descriptor=result_pack.layout_descriptor,
        matrix_property_archive=result_pack.matrix_property_archive,
        workspace_budget_table=result_pack.workspace_budget_table,
        result_validation_report=result_pack.result_validation_report,
        workspace_targets=tuple(str(item) for item in _foundation_asset().get("integration_targets", ())),
        diagnostics=diagnostics,
        asset_path=str(
            asset_path
            or f"decomposition_workspace_cache_package/workspace_cache_pack/{result_pack.sample_id}"
        ),
    )


def dense_linalg_build_regression_sample_pack(
    case: DenseAcceptanceCase | str,
) -> DenseLinalgRegressionSamplePack:
    acceptance_case = _acceptance_case_by_id(case) if isinstance(case, str) else case
    matrix_input = acceptance_case.matrix_input()
    rhs_input = acceptance_case.rhs_input()
    result = _execute_public_operation(acceptance_case.operation, matrix_input, rhs_input)
    sample_id = acceptance_case.case_id
    workflow_id = (
        acceptance_case.workflow_lanes[-1]
        if acceptance_case.workflow_lanes
        else "decomposition_and_solver_strategy_configuration"
    )
    result_pack = dense_linalg_result_object_pack(
        acceptance_case.operation,
        matrix_input,
        result,
        rhs=rhs_input,
        thresholds=acceptance_case.thresholds,
        sample_id=sample_id,
        workflow_bindings=acceptance_case.workflow_lanes,
    )
    cache_pack = dense_linalg_workspace_cache_pack(
        acceptance_case.operation,
        matrix_input,
        result,
        rhs=rhs_input,
        thresholds=acceptance_case.thresholds,
        sample_id=sample_id,
    )
    workflow_bundles = tuple(
        _workflow_bundle_from_contract(
            _workflow_contract_map()[workflow_id],
            acceptance_case.operation,
            sample_id,
            result_pack=(
                result_pack
                if "linear_algebra_result_object_package/result_object_pack"
                in _workflow_contract_map()[workflow_id].outputs
                else None
            ),
            cache_pack=(
                cache_pack
                if "decomposition_workspace_cache_package/workspace_cache_pack"
                in _workflow_contract_map()[workflow_id].outputs
                else None
            ),
        )
        for workflow_id in acceptance_case.workflow_lanes
        if workflow_id in _workflow_contract_map()
    )
    diagnostics = _merge_unique_diagnostics(
        result_pack.diagnostics,
        cache_pack.diagnostics,
        *(workflow_bundle.diagnostics for workflow_bundle in workflow_bundles),
    )
    return DenseLinalgRegressionSamplePack(
        pack_id=f"dense_linalg_sample_pack.{sample_id}",
        sample_id=sample_id,
        scenario=acceptance_case.scenario,
        workflow_id=workflow_id,
        reference_profile=_default_reference_profile(acceptance_case),
        public=bool(acceptance_case.public),
        workflow_bundles=workflow_bundles,
        result_object_pack=result_pack,
        cache_pack=cache_pack,
        diagnostics=diagnostics,
        asset_path=(
            "sparse_tensor_regression_example_package/"
            f"dense_linalg_sample_pack/{sample_id}"
        ),
    )


def dense_linalg_regression_sample_packs(
    *,
    public_only: bool = True,
) -> Tuple[DenseLinalgRegressionSamplePack, ...]:
    packs = []
    for case in dense_linalg_acceptance_suite():
        if public_only and not case.public:
            continue
        packs.append(dense_linalg_build_regression_sample_pack(case))
    return tuple(packs)


def hala_dense_linalg_regression_samples() -> Tuple[DenseLinalgRegressionSamplePack, ...]:
    return dense_linalg_regression_sample_packs(public_only=False)


def dense_linalg_regression_samples() -> Tuple[DenseLinalgRegressionSamplePack, ...]:
    return hala_dense_linalg_regression_samples()


def hala_dense_linalg_public_regression_samples() -> Tuple[DenseLinalgRegressionSamplePack, ...]:
    return dense_linalg_regression_sample_packs(public_only=True)


def dense_linalg_public_regression_samples() -> Tuple[DenseLinalgRegressionSamplePack, ...]:
    return hala_dense_linalg_public_regression_samples()


@lru_cache(maxsize=1)
def _regression_sample_map() -> Dict[str, DenseLinalgRegressionSamplePack]:
    return {item.sample_id: item for item in hala_dense_linalg_regression_samples()}


def hala_dense_linalg_regression_sample(
    sample_id: str,
) -> Optional[DenseLinalgRegressionSamplePack]:
    return _regression_sample_map().get(str(sample_id))


def dense_linalg_regression_sample(
    sample_id: str,
) -> Optional[DenseLinalgRegressionSamplePack]:
    return hala_dense_linalg_regression_sample(sample_id)


def hala_dense_linalg_regression_sample_formal_object_record_map(
    sample_id: str,
) -> Dict[str, Dict[str, Any]]:
    sample_pack = hala_dense_linalg_regression_sample(sample_id)
    if sample_pack is None:
        return {}
    return sample_pack.formal_object_record_map()


def dense_linalg_regression_sample_formal_object_record_map(
    sample_id: str,
) -> Dict[str, Dict[str, Any]]:
    return hala_dense_linalg_regression_sample_formal_object_record_map(sample_id)


def hala_dense_linalg_regression_sample_formal_object_records(
    sample_id: str,
) -> Tuple[Dict[str, Any], ...]:
    sample_pack = hala_dense_linalg_regression_sample(sample_id)
    if sample_pack is None:
        return ()
    return sample_pack.formal_object_records()


def hala_dense_linalg_regression_sample_formal_object_record(
    sample_id: str,
    object_id: str,
) -> Optional[Dict[str, Any]]:
    sample_pack = hala_dense_linalg_regression_sample(sample_id)
    if sample_pack is None:
        return None
    return sample_pack.formal_object_record(object_id)


def dense_linalg_regression_sample_formal_object_record(
    sample_id: str,
    object_id: str,
) -> Optional[Dict[str, Any]]:
    return hala_dense_linalg_regression_sample_formal_object_record(sample_id, object_id)


def dense_linalg_regression_sample_formal_object_records(
    sample_id: str,
) -> Tuple[Dict[str, Any], ...]:
    return hala_dense_linalg_regression_sample_formal_object_records(sample_id)


def hala_dense_linalg_regression_sample_package_record(
    sample_id: str,
    package_id: str,
) -> Optional[Dict[str, Any]]:
    sample_pack = hala_dense_linalg_regression_sample(sample_id)
    if sample_pack is None:
        return None
    return sample_pack.package_record(package_id)


def dense_linalg_regression_sample_package_record(
    sample_id: str,
    package_id: str,
) -> Optional[Dict[str, Any]]:
    return hala_dense_linalg_regression_sample_package_record(sample_id, package_id)


def hala_dense_linalg_regression_sample_package_record_map(
    sample_id: str,
) -> Dict[str, Dict[str, Any]]:
    sample_pack = hala_dense_linalg_regression_sample(sample_id)
    if sample_pack is None:
        return {}
    return sample_pack.package_record_map()


def dense_linalg_regression_sample_package_record_map(
    sample_id: str,
) -> Dict[str, Dict[str, Any]]:
    return hala_dense_linalg_regression_sample_package_record_map(sample_id)


def hala_dense_linalg_regression_sample_package_records(
    sample_id: str,
) -> Tuple[Dict[str, Any], ...]:
    sample_pack = hala_dense_linalg_regression_sample(sample_id)
    if sample_pack is None:
        return ()
    return sample_pack.package_records()


def dense_linalg_regression_sample_package_records(
    sample_id: str,
) -> Tuple[Dict[str, Any], ...]:
    return hala_dense_linalg_regression_sample_package_records(sample_id)


def _acceptance_metrics(
    evaluations: Sequence[DenseLinalgAcceptanceEvaluation],
) -> Dict[str, float]:
    asset = _foundation_asset()
    public_evaluations = tuple(item for item in evaluations if item.case.public)
    public_template_assets = tuple(item for item in dense_linalg_template_assets() if item.public_example)
    required_entrypoints = tuple(
        str(item)
        for item in asset.get("acceptance_thresholds", {})
        .get("functionality_completeness", {})
        .get("required_public_entrypoints", ())
    )

    required_objects = tuple(
        str(item)
        for item in asset.get("acceptance_thresholds", {})
        .get("functionality_completeness", {})
        .get("required_frozen_objects", ())
    )
    required_workflows = tuple(
        str(item)
        for item in asset.get("acceptance_thresholds", {})
        .get("functionality_completeness", {})
        .get("required_workflow_contracts", ())
    )
    required_public_templates = int(
        asset.get("acceptance_thresholds", {})
        .get("functionality_completeness", {})
        .get("required_public_template_assets", 0)
    )
    required_public_tasks = int(
        asset.get("acceptance_thresholds", {})
        .get("functionality_completeness", {})
        .get("required_public_task_entries", 0)
    )
    public_tasks = tuple(item for item in dense_linalg_task_sheet() if item.status == "public")
    public_template_ratio = (
        float(len(public_template_assets) / max(required_public_templates, 1))
        if required_public_templates
        else 1.0
    )
    public_task_ratio = (
        float(len(public_tasks) / max(required_public_tasks, 1))
        if required_public_tasks
        else 1.0
    )

    return {
        "public_entrypoint_coverage_ratio": _coverage_ratio(
            required_entrypoints,
            hala_dense_linalg_public_capabilities(),
        ),
        "formal_object_coverage_ratio": _coverage_ratio(
            required_objects,
            tuple(item.object_id for item in dense_linalg_formal_objects()),
        ),
        "required_workflow_coverage_ratio": _coverage_ratio(
            required_workflows,
            tuple(item.workflow_id for item in dense_linalg_workflow_contracts()),
        ),
        "public_template_example_ratio": min(public_template_ratio, 1.0),
        "public_task_sheet_ratio": min(public_task_ratio, 1.0),
        "public_acceptance_case_pass_ratio": (
            float(sum(1 for item in public_evaluations if item.passed) / len(public_evaluations))
            if public_evaluations
            else 0.0
        ),
        "max_public_validation_ratio": max(
            (item.validation_ratio for item in public_evaluations),
            default=0.0,
        ),
        "max_public_peak_workspace_bytes": max(
            (
                item.sample_pack.cache_pack.workspace_budget_table.peak_workspace_bytes
                for item in public_evaluations
            ),
            default=0.0,
        ),
        "max_public_recommended_workspace_bytes": max(
            (
                item.sample_pack.cache_pack.workspace_budget_table.recommended_workspace_bytes
                for item in public_evaluations
            ),
            default=0.0,
        ),
    }


def _build_dense_linalg_foundation_readiness(
    acceptance_report: DenseLinalgAcceptanceReport,
) -> DenseLinalgFoundationReadiness:
    asset = _foundation_asset()
    metrics = dict(acceptance_report.metrics)
    external_bridges = dense_linalg_external_bridge_plans()
    bridge_complete_count = sum(
        1
        for item in external_bridges
        if item.replacement_plan.strip() and item.exit_condition.strip()
    )
    bridge_exit_coverage_ratio = (
        float(bridge_complete_count / len(external_bridges))
        if external_bridges
        else 1.0
    )
    missing_bridge_plans = tuple(
        item.bridge_id
        for item in external_bridges
        if not item.replacement_plan.strip() or not item.exit_condition.strip()
    )
    gate_statuses = dict(acceptance_report.gate_statuses)
    blocking_items = [
        gate_id for gate_id, gate_passed in gate_statuses.items() if not gate_passed
    ]
    if bridge_exit_coverage_ratio < 1.0:
        blocking_items.append("external_bridge_exit_plan_coverage")
    blocking_items = tuple(blocking_items)
    diagnostics = []
    if missing_bridge_plans:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_BRIDGE_PLAN_INCOMPLETE",
                severity=DiagnosticSeverity.WARNING,
                message="dense-linalg foundation still has external bridge clauses without a complete replacement plan",
                context={"bridge_ids": list(missing_bridge_plans)},
            )
        )
    if blocking_items:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_FOUNDATION_PROMOTION_BLOCKED",
                severity=DiagnosticSeverity.WARNING,
                message="dense-linalg foundation freeze still has unresolved blockers before first usable capability promotion",
                context={
                    "promotion_target": "first_usable_capability",
                    "blocking_items": list(blocking_items),
                },
            )
        )
    else:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_FOUNDATION_PROMOTION_READY",
                severity=DiagnosticSeverity.INFO,
                message="dense-linalg foundation freeze is ready for first usable capability promotion",
                context={
                    "promotion_target": "first_usable_capability",
                    "bridge_count": len(external_bridges),
                },
            )
        )

    readiness = DenseLinalgFoundationReadiness(
        current_stage=str(asset.get("stage", DENSE_LINALG_FOUNDATION_STAGE)),
        promotion_target="first_usable_capability",
        public_entrypoint_coverage_ratio=float(
            metrics.get("public_entrypoint_coverage_ratio", 0.0)
        ),
        formal_object_coverage_ratio=float(
            metrics.get("formal_object_coverage_ratio", 0.0)
        ),
        required_workflow_coverage_ratio=float(
            metrics.get("required_workflow_coverage_ratio", 0.0)
        ),
        public_template_example_ratio=float(
            metrics.get("public_template_example_ratio", 0.0)
        ),
        public_task_sheet_ratio=float(metrics.get("public_task_sheet_ratio", 0.0)),
        bridge_exit_coverage_ratio=float(bridge_exit_coverage_ratio),
        public_acceptance_case_pass_ratio=float(
            metrics.get("public_acceptance_case_pass_ratio", 0.0)
        ),
        max_public_validation_ratio=float(
            metrics.get("max_public_validation_ratio", 0.0)
        ),
        max_public_peak_workspace_bytes=float(
            metrics.get("max_public_peak_workspace_bytes", 0.0)
        ),
        max_public_recommended_workspace_bytes=float(
            metrics.get("max_public_recommended_workspace_bytes", 0.0)
        ),
        gate_statuses=gate_statuses,
        blocking_items=blocking_items,
        promotion_ready=not blocking_items,
        diagnostics=tuple(diagnostics),
    )
    readiness_asset = _foundation_readiness_asset()
    if not readiness_asset:
        return replace(
            readiness,
            diagnostics=_merge_unique_diagnostics(
                readiness.diagnostics,
                (
                    DiagnosticRecord(
                        code="HALA_LINALG_FOUNDATION_READINESS_ASSET_MISSING",
                        severity=DiagnosticSeverity.WARNING,
                        message="dense-linalg foundation readiness asset is missing from the resource bundle",
                        context={"expected_path": str(_foundation_readiness_path())},
                    ),
                ),
            ),
        )

    drift_fields = tuple(
        key
        for key in sorted(set(readiness.to_dict()) | set(readiness_asset))
        if readiness.to_dict().get(key) != readiness_asset.get(key)
    )
    if not drift_fields:
        return readiness
    return replace(
        readiness,
        diagnostics=_merge_unique_diagnostics(
            readiness.diagnostics,
            (
                DiagnosticRecord(
                    code="HALA_LINALG_FOUNDATION_READINESS_ASSET_DRIFT",
                    severity=DiagnosticSeverity.WARNING,
                    message="dense-linalg foundation readiness asset drifts from the computed freeze state",
                    context={
                        "asset_path": str(_foundation_readiness_path()),
                        "drift_fields": list(drift_fields),
                    },
                ),
            ),
        ),
    )


def _acceptance_report_asset_payload(
    report: DenseLinalgAcceptanceReport,
) -> Dict[str, Any]:
    return {
        "report_id": report.report_id,
        "version_tag": report.version_tag,
        "public_case_count": int(report.public_case_count),
        "passed_case_count": int(report.passed_case_count),
        "failed_case_ids": list(report.failed_case_ids),
        "passed": bool(report.passed),
        "case_results": [
            {
                "case_id": item.case.case_id,
                "operation": item.case.operation,
                "scenario": item.case.scenario,
                "workflow_lanes": list(item.case.workflow_lanes),
                "reference_profile": item.case.reference_profile,
                "public_case": bool(item.case.public),
                "passed": bool(item.passed),
                "result_asset_path": item.sample_pack.result_object_pack.asset_path,
                "cache_asset_path": item.sample_pack.cache_pack.asset_path,
                "regression_asset_path": item.sample_pack.asset_path,
            }
            for item in report.evaluations
        ],
        "gate_evaluations": [
            {
                "gate_id": item.gate.gate_id,
                "metric_id": item.gate.metric_id,
                "measured_value": float(item.measured_value),
                "passed": bool(item.passed),
            }
            for item in report.gate_evaluations
        ],
        "metrics": {str(key): float(value) for key, value in report.metrics.items()},
        "gate_statuses": {
            str(key): bool(value) for key, value in report.gate_statuses.items()
        },
        "diagnostics": [record.to_dict() for record in report.diagnostics],
        "asset_path": report.asset_path,
    }


def dense_linalg_acceptance_report(
    *,
    public_only: bool = True,
) -> DenseLinalgAcceptanceReport:
    evaluations = []
    for case in dense_linalg_acceptance_suite():
        if public_only and not case.public:
            continue
        sample_pack = dense_linalg_build_regression_sample_pack(case)
        observed_tags = set(sample_pack.result_object_pack.matrix_property_archive.property_tags)
        missing_tags = tuple(tag for tag in case.expected_tags if tag not in observed_tags)
        validation_ratio = _validation_ratio(sample_pack.result_object_pack.result_validation_report)
        diagnostics = list(sample_pack.diagnostics)
        if missing_tags:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_LINALG_ACCEPTANCE_PROPERTY_TAG_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message="dense-linalg acceptance case is missing frozen property tags",
                    context={
                        "case_id": case.case_id,
                        "missing_property_tags": list(missing_tags),
                    },
                )
            )
        passed = sample_pack.result_object_pack.result_validation_report.passed and not missing_tags
        evaluations.append(
            DenseLinalgAcceptanceEvaluation(
                case=case,
                sample_pack=sample_pack,
                missing_property_tags=missing_tags,
                validation_ratio=validation_ratio,
                passed=passed,
                diagnostics=_merge_unique_diagnostics(diagnostics),
            )
        )

    metrics = _acceptance_metrics(evaluations)
    gate_evaluations = []
    diagnostics = []
    for gate in dense_linalg_acceptance_gates():
        measured_value = float(metrics.get(gate.metric_id, 0.0))
        passed = _metric_passes(gate.comparator, measured_value, gate.threshold)
        gate_evaluations.append(
            DenseLinalgGateEvaluation(
                gate=gate,
                measured_value=measured_value,
                passed=passed,
            )
        )
        if not passed:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_LINALG_ACCEPTANCE_GATE_FAILED",
                    severity=DiagnosticSeverity.WARNING,
                    message=f"dense-linalg acceptance gate {gate.gate_id} failed",
                    context={
                        "metric_id": gate.metric_id,
                        "measured_value": measured_value,
                        "threshold": gate.threshold,
                        "comparator": gate.comparator,
                    },
                )
            )

    if not diagnostics:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_ACCEPTANCE_GATE_PASSED",
                severity=DiagnosticSeverity.INFO,
                message="dense-linalg foundation acceptance gates are satisfied",
                context={"gate_count": len(gate_evaluations)},
            )
        )

    public_case_count = len(evaluations)
    passed_case_count = sum(1 for item in evaluations if item.passed)
    failed_case_ids = tuple(item.case.case_id for item in evaluations if not item.passed)
    gate_statuses = {item.gate.gate_id: bool(item.passed) for item in gate_evaluations}
    report = DenseLinalgAcceptanceReport(
        report_id="acceptance_report.dense_linalg_foundation",
        evaluations=tuple(evaluations),
        gate_evaluations=tuple(gate_evaluations),
        metrics=metrics,
        public_case_count=int(public_case_count),
        passed_case_count=int(passed_case_count),
        failed_case_ids=failed_case_ids,
        gate_statuses=gate_statuses,
        diagnostics=tuple(diagnostics),
        passed=all(item.passed for item in gate_evaluations),
    )
    acceptance_report_asset = _acceptance_report_asset()
    if not acceptance_report_asset:
        diagnostics = list(report.diagnostics)
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_ACCEPTANCE_REPORT_ASSET_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="dense-linalg frozen acceptance report asset is missing from the resource bundle",
                context={"expected_path": str(_acceptance_report_path())},
            )
        )
        return replace(report, diagnostics=_merge_unique_diagnostics(diagnostics))

    expected_asset = _acceptance_report_asset_payload(report)
    mismatched_fields = tuple(
        key
        for key, expected_value in expected_asset.items()
        if acceptance_report_asset.get(key) != expected_value
    )
    if mismatched_fields:
        diagnostics = list(report.diagnostics)
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_ACCEPTANCE_REPORT_ASSET_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="dense-linalg frozen acceptance report asset diverges from the resolved public acceptance report",
                context={"mismatched_fields": list(mismatched_fields)},
            )
        )
        return replace(report, diagnostics=_merge_unique_diagnostics(diagnostics))

    return report


def hala_dense_linalg_acceptance_report(
    *,
    public_only: bool = True,
) -> DenseLinalgAcceptanceReport:
    return dense_linalg_acceptance_report(public_only=public_only)


def hala_dense_linalg_acceptance_case_results() -> Tuple[DenseLinalgAcceptanceEvaluation, ...]:
    return dense_linalg_acceptance_report(public_only=False).evaluations


def dense_linalg_acceptance_case_results() -> Tuple[DenseLinalgAcceptanceEvaluation, ...]:
    return hala_dense_linalg_acceptance_case_results()


@lru_cache(maxsize=1)
def _acceptance_case_result_map() -> Dict[str, DenseLinalgAcceptanceEvaluation]:
    return {item.case.case_id: item for item in hala_dense_linalg_acceptance_case_results()}


def hala_dense_linalg_acceptance_case_result(
    case_id: str,
) -> Optional[DenseLinalgAcceptanceEvaluation]:
    return _acceptance_case_result_map().get(str(case_id))


def dense_linalg_acceptance_case_result(
    case_id: str,
) -> Optional[DenseLinalgAcceptanceEvaluation]:
    return hala_dense_linalg_acceptance_case_result(case_id)


def hala_dense_linalg_foundation_readiness() -> DenseLinalgFoundationReadiness:
    return _build_dense_linalg_foundation_readiness(
        dense_linalg_acceptance_report(public_only=True)
    )


def dense_linalg_foundation_readiness() -> DenseLinalgFoundationReadiness:
    return hala_dense_linalg_foundation_readiness()


def hala_dense_linalg_foundation_gate_status(gate_id: str) -> Optional[bool]:
    gate_id = str(gate_id).strip()
    if not gate_id:
        return None
    return dense_linalg_foundation_readiness().gate_statuses.get(gate_id)


def dense_linalg_foundation_gate_status(gate_id: str) -> Optional[bool]:
    return hala_dense_linalg_foundation_gate_status(gate_id)


def hala_dense_linalg_foundation_blocking_items() -> Tuple[str, ...]:
    return tuple(dense_linalg_foundation_readiness().blocking_items)


def dense_linalg_foundation_blocking_items() -> Tuple[str, ...]:
    return hala_dense_linalg_foundation_blocking_items()


def hala_dense_linalg_foundation_promotion_ready() -> bool:
    return bool(dense_linalg_foundation_readiness().promotion_ready)


def dense_linalg_foundation_promotion_ready() -> bool:
    return hala_dense_linalg_foundation_promotion_ready()


def _ordered_unique_strings(values: Iterable[Any]) -> Tuple[str, ...]:
    items = []
    seen = set()
    for value in values:
        item = str(value)
        if item in seen:
            continue
        seen.add(item)
        items.append(item)
    return tuple(items)


def _dense_linalg_foundation_freeze_checklist(
    workflow_id: Optional[str] = None,
) -> DenseLinalgFoundationFreezeChecklist:
    workflow_key = str(workflow_id).strip() if workflow_id is not None else ""
    workflow = dense_linalg_workflow_contract(workflow_key) if workflow_key else None
    readiness = dense_linalg_foundation_readiness()
    formal_object_ids = dense_linalg_formal_object_ids()
    frozen_object_ids = dense_linalg_frozen_object_ids()
    asset_statuses = dense_linalg_foundation_asset_statuses()

    if workflow_key and workflow is None:
        required_object_ids: Tuple[str, ...] = ()
        workflow_contracts: Tuple[DenseLinalgWorkflowContract, ...] = ()
        capability_contracts: Tuple[DenseLinalgCapabilityContract, ...] = ()
        stage_deliverables: Tuple[DenseLinalgStageDeliverable, ...] = ()
        shared_writeback_items: Tuple[DenseLinalgSharedWritebackItem, ...] = ()
        task_entries: Tuple[DenseLinalgTaskSheetEntry, ...] = ()
        acceptance_cases: Tuple[DenseAcceptanceCase, ...] = ()
        workspace_routes: Tuple[DenseLinalgWorkspaceRoute, ...] = ()
    elif workflow is not None:
        required_object_ids = tuple(workflow.required_objects)
        workflow_contracts = (workflow,)
        capability_contracts = dense_linalg_capability_contracts_for_workflow_lane(workflow.workflow_id)
        stage_deliverables = tuple(
            item
            for item in dense_linalg_stage_deliverables()
            if workflow.workflow_id in item.workflow_bindings
        )
        shared_writeback_items = dense_linalg_shared_writeback_items_for_workflow_lane(
            workflow.workflow_id
        )
        task_entries = dense_linalg_task_sheet_for_workflow_lane(workflow.workflow_id)
        acceptance_cases = tuple(
            item
            for item in dense_linalg_acceptance_suite()
            if workflow.workflow_id in item.workflow_lanes
        )
        workspace_routes = tuple(
            route
            for route in dense_linalg_workspace_routes()
            if set(route.required_objects).intersection(required_object_ids)
        )
    else:
        required_object_ids = tuple(frozen_object_ids)
        workflow_contracts = dense_linalg_workflow_contracts()
        capability_contracts = dense_linalg_capability_contracts()
        stage_deliverables = dense_linalg_stage_deliverables()
        shared_writeback_items = dense_linalg_shared_writeback_items()
        task_entries = dense_linalg_task_sheet()
        acceptance_cases = dense_linalg_acceptance_suite()
        workspace_routes = dense_linalg_workspace_routes()

    missing_required_objects = tuple(
        object_id for object_id in required_object_ids if object_id not in formal_object_ids
    )
    unavailable_assets = tuple(item.asset_name for item in asset_statuses if not item.available)
    blocking_items = list(readiness.blocking_items)
    blocking_items.extend(f"missing_required_object:{item}" for item in missing_required_objects)
    blocking_items.extend(f"missing_asset:{item}" for item in unavailable_assets)
    if workflow_key and workflow is None:
        blocking_items.append(f"missing_workflow_contract:{workflow_key}")
    if not workspace_routes:
        blocking_items.append("missing_workspace_route")
    if not task_entries:
        blocking_items.append("missing_public_task_sheet_entry")
    if not acceptance_cases:
        blocking_items.append("missing_acceptance_case")
    blocking_tuple = _ordered_unique_strings(blocking_items)
    ready = not blocking_tuple

    diagnostic_code = (
        "HALA_LINALG_FOUNDATION_FREEZE_CHECKLIST_READY"
        if ready
        else "HALA_LINALG_FOUNDATION_FREEZE_CHECKLIST_BLOCKED"
    )
    diagnostics = (
        DiagnosticRecord(
            code=diagnostic_code,
            severity=DiagnosticSeverity.INFO if ready else DiagnosticSeverity.WARNING,
            message=(
                "dense-linalg foundation freeze checklist is complete"
                if ready
                else "dense-linalg foundation freeze checklist has unresolved blockers"
            ),
            context={
                "workflow_id": workflow.workflow_id if workflow is not None else (workflow_key or None),
                "blocking_items": list(blocking_tuple),
                "required_object_count": len(required_object_ids),
                "workspace_route_count": len(workspace_routes),
                "task_count": len(task_entries),
                "acceptance_case_count": len(acceptance_cases),
            },
        ),
    )

    return DenseLinalgFoundationFreezeChecklist(
        workflow_id=workflow.workflow_id if workflow is not None else (workflow_key or None),
        stage=DENSE_LINALG_FOUNDATION_STAGE,
        version_tag=DENSE_LINALG_FOUNDATION_VERSION,
        frozen_object_ids=frozen_object_ids,
        required_object_ids=required_object_ids,
        capability_contract_ids=tuple(item.capability_id for item in capability_contracts),
        public_capability_ids=tuple(
            item.capability_id
            for item in capability_contracts
            if item.commitment == DenseLinalgCommitmentLevel.PUBLIC_MAINLINE
        ),
        internal_validation_capability_ids=tuple(
            item.capability_id
            for item in capability_contracts
            if item.commitment == DenseLinalgCommitmentLevel.INTERNAL_VALIDATION
        ),
        workflow_contract_ids=tuple(item.workflow_id for item in workflow_contracts),
        stage_deliverable_ids=tuple(item.deliverable_id for item in stage_deliverables),
        shared_writeback_item_ids=tuple(item.item_id for item in shared_writeback_items),
        task_ids=tuple(item.task_id for item in task_entries),
        acceptance_case_ids=tuple(item.case_id for item in acceptance_cases),
        acceptance_gate_ids=tuple(gate.gate_id for gate in dense_linalg_acceptance_gates()),
        workspace_route_ids=tuple(route.route_id for route in workspace_routes),
        asset_names=tuple(item.asset_name for item in asset_statuses),
        integration_targets=dense_linalg_integration_targets(),
        blocking_items=blocking_tuple,
        ready=ready,
        diagnostics=diagnostics,
    )


def hala_dense_linalg_foundation_freeze_checklist() -> DenseLinalgFoundationFreezeChecklist:
    return _dense_linalg_foundation_freeze_checklist()


def dense_linalg_foundation_freeze_checklist() -> DenseLinalgFoundationFreezeChecklist:
    return hala_dense_linalg_foundation_freeze_checklist()


def hala_dense_linalg_foundation_freeze_checklist_for_workflow(
    workflow_id: str,
) -> Optional[DenseLinalgFoundationFreezeChecklist]:
    workflow_id = str(workflow_id).strip()
    if not workflow_id:
        return None
    checklist = _dense_linalg_foundation_freeze_checklist(workflow_id)
    if checklist.blocking_items == (f"missing_workflow_contract:{workflow_id}",):
        return None
    if f"missing_workflow_contract:{workflow_id}" in checklist.blocking_items:
        return None
    return checklist


def dense_linalg_foundation_freeze_checklist_for_workflow(
    workflow_id: str,
) -> Optional[DenseLinalgFoundationFreezeChecklist]:
    return hala_dense_linalg_foundation_freeze_checklist_for_workflow(workflow_id)


def hala_dense_linalg_foundation_status_summary() -> DenseLinalgFoundationStatusSummary:
    foundation_packet = dense_linalg_foundation_packet()
    acceptance_report = dense_linalg_acceptance_report(public_only=True)
    readiness = _build_dense_linalg_foundation_readiness(acceptance_report)
    asset_statuses = dense_linalg_foundation_asset_statuses()
    workspace_asset = _workspace_entry_asset()
    workspace_entry_id = str(
        workspace_asset.get("entry_id", foundation_packet.workspace_entry_id)
    )
    workspace_ready = bool(workspace_asset.get("ready", True))
    missing_asset_names = tuple(
        item.asset_name for item in asset_statuses if not item.available
    )
    external_bridges = dense_linalg_external_bridge_plans()
    external_bridge_exit_ready = bool(readiness.bridge_exit_coverage_ratio >= 1.0)
    blocking_items = list(readiness.blocking_items)
    blocking_items.extend(f"missing_asset:{item}" for item in missing_asset_names)
    if not workspace_ready:
        blocking_items.append("workspace_entry_not_ready")
    if not external_bridge_exit_ready:
        blocking_items.append("external_bridge_exit_plan_coverage")
    blocking_tuple = _ordered_unique_strings(blocking_items)
    ready = bool(
        readiness.promotion_ready
        and workspace_ready
        and external_bridge_exit_ready
        and not missing_asset_names
        and not blocking_tuple
    )
    status = "ready" if ready else "blocked"
    diagnostics = list(
        _merge_unique_diagnostics(
            foundation_packet.diagnostics,
            acceptance_report.diagnostics,
            readiness.diagnostics,
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code=(
                "HALA_LINALG_FOUNDATION_STATUS_READY"
                if ready
                else "HALA_LINALG_FOUNDATION_STATUS_BLOCKED"
            ),
            severity=DiagnosticSeverity.INFO if ready else DiagnosticSeverity.WARNING,
            message=(
                "dense-linalg foundation status summary is ready for whole-machine promotion"
                if ready
                else "dense-linalg foundation status summary has unresolved blockers"
            ),
            context={
                "workspace_entry_id": workspace_entry_id,
                "blocking_items": list(blocking_tuple),
                "missing_asset_names": list(missing_asset_names),
                "workspace_ready": workspace_ready,
                "external_bridge_exit_ready": external_bridge_exit_ready,
            },
        )
    )

    return DenseLinalgFoundationStatusSummary(
        stage=foundation_packet.stage,
        version_tag=foundation_packet.version_semantics,
        promotion_target=readiness.promotion_target,
        status=status,
        ready=ready,
        promotion_ready=readiness.promotion_ready,
        workspace_entry_id=workspace_entry_id,
        workspace_ready=workspace_ready,
        frozen_object_ids=foundation_packet.frozen_objects,
        workflow_ids=tuple(item.workflow_id for item in foundation_packet.workflows),
        public_capability_ids=hala_dense_linalg_public_capability_ids(),
        internal_validation_capability_ids=hala_dense_linalg_internal_validation_capability_ids(),
        acceptance_case_ids=tuple(
            item.case.case_id for item in acceptance_report.evaluations
        ),
        public_case_count=acceptance_report.public_case_count,
        passed_case_count=acceptance_report.passed_case_count,
        failed_case_ids=acceptance_report.failed_case_ids,
        gate_statuses=readiness.gate_statuses,
        workspace_route_ids=tuple(
            route.route_id for route in foundation_packet.workspace_entry_routes
        ),
        integration_targets=foundation_packet.integration_targets,
        external_bridge_ids=tuple(item.bridge_id for item in external_bridges),
        external_bridge_exit_ready=external_bridge_exit_ready,
        asset_names=tuple(item.asset_name for item in asset_statuses),
        missing_asset_names=missing_asset_names,
        blocking_items=blocking_tuple,
        max_public_validation_ratio=readiness.max_public_validation_ratio,
        max_public_peak_workspace_bytes=readiness.max_public_peak_workspace_bytes,
        max_public_recommended_workspace_bytes=readiness.max_public_recommended_workspace_bytes,
        diagnostics=tuple(diagnostics),
    )


def dense_linalg_foundation_status_summary() -> DenseLinalgFoundationStatusSummary:
    return hala_dense_linalg_foundation_status_summary()


@lru_cache(maxsize=1)
def hala_dense_linalg_workspace_entry() -> DenseLinalgWorkspaceEntry:
    asset = _foundation_asset()
    workspace_asset = _workspace_entry_asset()
    foundation_packet = dense_linalg_foundation_packet()
    ready = bool(workspace_asset.get("ready", True))
    status = str(workspace_asset.get("status", "ready" if ready else "blocked"))
    route_count = int(workspace_asset.get("route_count", len(dense_linalg_workspace_routes())))
    public_sample_count = int(
        workspace_asset.get("public_sample_count", len(dense_linalg_acceptance_suite()))
    )
    formal_object_ids = tuple(str(item) for item in workspace_asset.get("formal_objects", ()))
    capability_contract_ids = tuple(
        str(item) for item in workspace_asset.get("capability_contract_ids", ())
    )
    shared_writeback_item_ids = tuple(
        str(item) for item in workspace_asset.get("shared_writeback_item_ids", ())
    )
    task_ids = tuple(str(item) for item in workspace_asset.get("task_ids", ()))
    regression_sample_ids = tuple(
        str(item) for item in workspace_asset.get("regression_sample_ids", ())
    )
    acceptance_gate_ids = tuple(
        str(item) for item in workspace_asset.get("acceptance_gate_ids", ())
    )
    acceptance_case_ids = tuple(
        str(item) for item in workspace_asset.get("acceptance_case_ids", ())
    )
    supported_package_kinds = tuple(
        str(item) for item in workspace_asset.get("supported_package_kinds", ())
    )
    formal_object_map = _formal_object_map()
    capability_contract_map = _capability_contract_map()
    shared_writeback_item_map = _shared_writeback_item_map()
    task_sheet_map = _task_sheet_map()
    regression_sample_map = {
        item.sample_id: item for item in dense_linalg_regression_sample_packs(public_only=True)
    }
    acceptance_report = dense_linalg_acceptance_report(public_only=True)
    foundation_readiness = _build_dense_linalg_foundation_readiness(acceptance_report)
    workspace_routes = dense_linalg_workspace_routes()
    diagnostics = list(
        _merge_unique_diagnostics(
            foundation_packet.diagnostics,
            acceptance_report.diagnostics,
            foundation_readiness.diagnostics,
            _diagnostic_tuple(workspace_asset.get("diagnostics", ())),
        )
    )

    def _resolve_declared_items(
        item_ids: Sequence[str],
        lookup: Mapping[str, Any],
        *,
        item_kind: str,
    ) -> Tuple[Any, ...]:
        resolved = []
        missing = []
        for item_id in item_ids:
            item = lookup.get(str(item_id))
            if item is None:
                missing.append(str(item_id))
            else:
                resolved.append(item)
        if missing:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_LINALG_WORKSPACE_ENTRY_DECLARATION_MISSING",
                    severity=DiagnosticSeverity.WARNING,
                    message=(
                        "dense-linalg workspace entry references items that are missing from the "
                        "frozen asset bundle"
                    ),
                    context={
                        "item_kind": item_kind,
                        "missing_ids": missing,
                    },
                )
            )
        return tuple(resolved)

    formal_objects = _resolve_declared_items(
        formal_object_ids,
        formal_object_map,
        item_kind="formal_object",
    )
    capability_contracts = _resolve_declared_items(
        capability_contract_ids,
        capability_contract_map,
        item_kind="capability_contract",
    )
    shared_writeback_items = _resolve_declared_items(
        shared_writeback_item_ids,
        shared_writeback_item_map,
        item_kind="shared_writeback_item",
    )
    task_sheet_entries = _resolve_declared_items(
        task_ids,
        task_sheet_map,
        item_kind="task_sheet_entry",
    )
    regression_samples = _resolve_declared_items(
        regression_sample_ids,
        regression_sample_map,
        item_kind="regression_sample",
    )

    for sample in regression_samples:
        diagnostics.extend(sample.diagnostics)

    if formal_object_ids and formal_object_ids != foundation_packet.frozen_objects:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_WORKSPACE_ENTRY_FORMAL_OBJECT_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="workspace entry formal objects diverge from the frozen dense-linalg foundation packet",
                context={
                    "workspace_entry_formal_objects": list(formal_object_ids),
                    "foundation_packet_formal_objects": list(foundation_packet.frozen_objects),
                },
            )
        )
    if task_ids and task_ids != tuple(item.task_id for item in foundation_packet.task_sheet):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_WORKSPACE_ENTRY_TASK_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="workspace entry task sheet bindings diverge from the frozen dense-linalg task sheet bundle",
                context={
                    "workspace_entry_task_ids": list(task_ids),
                    "foundation_packet_task_ids": [
                        item.task_id for item in foundation_packet.task_sheet
                    ],
                },
            )
        )
    if status == "ready" and not ready:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_WORKSPACE_ENTRY_STATUS_CONFLICT",
                severity=DiagnosticSeverity.WARNING,
                message="workspace entry status claims ready while the ready flag is false",
                context={
                    "entry_id": str(
                        workspace_asset.get("entry_id", "workspace_entry.dense_linalg_core")
                    ),
                    "status": status,
                    "ready": ready,
                },
            )
        )
    workspace_packet_id = str(
        workspace_asset.get("foundation_packet", workspace_asset.get("foundation_packet_id", ""))
    )
    if workspace_packet_id and workspace_packet_id != foundation_packet.packet:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_WORKSPACE_ENTRY_PACKET_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="workspace entry foundation packet id diverges from the frozen dense-linalg packet",
                context={
                    "workspace_entry_packet": workspace_packet_id,
                    "foundation_packet": foundation_packet.packet,
                },
            )
        )
    if route_count != len(workspace_routes):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_WORKSPACE_ENTRY_ROUTE_COUNT_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="workspace entry route count diverges from the resolved dense-linalg route set",
                context={
                    "declared_route_count": int(route_count),
                    "resolved_route_count": len(workspace_routes),
                },
            )
        )
    if public_sample_count != len(regression_samples):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_WORKSPACE_ENTRY_SAMPLE_COUNT_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="workspace entry public sample count diverges from the resolved regression sample pack set",
                context={
                    "declared_public_sample_count": int(public_sample_count),
                    "resolved_public_sample_count": len(regression_samples),
                },
            )
        )
    if acceptance_gate_ids and acceptance_gate_ids != tuple(
        item.gate.gate_id for item in acceptance_report.gate_evaluations
    ):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_WORKSPACE_ENTRY_GATE_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="workspace entry acceptance gate bindings diverge from the frozen public acceptance report",
                context={
                    "workspace_entry_gate_ids": list(acceptance_gate_ids),
                    "acceptance_report_gate_ids": [
                        item.gate.gate_id for item in acceptance_report.gate_evaluations
                    ],
                },
            )
        )
    if acceptance_case_ids and acceptance_case_ids != tuple(
        item.case.case_id for item in acceptance_report.evaluations
    ):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_WORKSPACE_ENTRY_ACCEPTANCE_CASE_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="workspace entry acceptance case bindings diverge from the frozen public acceptance report",
                context={
                    "workspace_entry_case_ids": list(acceptance_case_ids),
                    "acceptance_report_case_ids": [
                        item.case.case_id for item in acceptance_report.evaluations
                    ],
                },
            )
        )
    if regression_sample_ids and regression_sample_ids != tuple(
        item.case.case_id for item in acceptance_report.evaluations
    ):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_WORKSPACE_ENTRY_SAMPLE_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="workspace entry regression samples diverge from the frozen public acceptance report",
                context={
                    "workspace_entry_sample_ids": list(regression_sample_ids),
                    "acceptance_report_sample_ids": [
                        item.case.case_id for item in acceptance_report.evaluations
                    ],
                },
            )
        )
    expected_supported_package_kinds = tuple(route.package_id for route in workspace_routes)
    if supported_package_kinds and supported_package_kinds != expected_supported_package_kinds:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_WORKSPACE_ENTRY_PACKAGE_KIND_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="workspace entry supported package kinds diverge from the resolved dense-linalg route packages",
                context={
                    "workspace_entry_supported_package_kinds": list(supported_package_kinds),
                    "resolved_supported_package_kinds": list(expected_supported_package_kinds),
                },
            )
        )
    resolved_ready = bool(acceptance_report.passed and foundation_readiness.promotion_ready)
    if ready != resolved_ready:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_WORKSPACE_ENTRY_READY_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="workspace entry ready flag diverges from the resolved acceptance and readiness state",
                context={
                    "declared_ready": ready,
                    "resolved_ready": resolved_ready,
                    "acceptance_passed": acceptance_report.passed,
                    "promotion_ready": foundation_readiness.promotion_ready,
                },
            )
        )
    if workspace_asset.get("ready") is False:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_WORKSPACE_ENTRY_NOT_READY",
                severity=DiagnosticSeverity.WARNING,
                message="workspace entry asset is explicitly marked as not ready for whole-machine integration",
                context={
                    "entry_id": str(
                        workspace_asset.get("entry_id", "workspace_entry.dense_linalg_core")
                    )
                },
            )
        )

    diagnostics.append(
        DiagnosticRecord(
            code="HALA_LINALG_WORKSPACE_ENTRY_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message=(
                "dense-linalg workspace entry freezes formal objects, shared writeback items, "
                "task sheets, regression samples, and workspace routes for whole-machine integration"
            ),
            context={
                "formal_object_count": len(formal_objects),
                "capability_contract_count": len(capability_contracts),
                "shared_writeback_count": len(shared_writeback_items),
                "task_count": len(task_sheet_entries),
                "regression_sample_count": len(regression_samples),
                "workspace_route_count": len(workspace_routes),
            },
        )
    )

    return DenseLinalgWorkspaceEntry(
        entry_id=str(
            workspace_asset.get(
                "workspace_entry_id",
                workspace_asset.get("entry_id", "workspace_entry.dense_linalg_core"),
            )
        ),
        foundation_packet=foundation_packet,
        foundation_packet_asset=str(
            workspace_asset.get(
                "foundation_packet_asset",
                "rsrc/hala-linalg/assets/dense_linalg_foundation_freeze.json",
            )
        ),
        task_sheet_asset=str(
            workspace_asset.get(
                "task_sheet_asset",
                "rsrc/hala-linalg/assets/dense_linalg_task_sheet.jsonl",
            )
        ),
        workspace_asset_path=str(
            workspace_asset.get(
                "workspace_asset_path",
                "desktop_shell.workspace/dense_linalg_workspace_entry",
            )
        ),
        status=status,
        ready=ready,
        route_count=int(route_count),
        public_sample_count=int(public_sample_count),
        formal_object_ids=formal_object_ids,
        formal_objects=formal_objects,
        capability_contract_ids=capability_contract_ids,
        capability_contracts=capability_contracts,
        shared_writeback_item_ids=shared_writeback_item_ids,
        shared_writeback_items=shared_writeback_items,
        task_ids=task_ids,
        task_sheet_entries=task_sheet_entries,
        regression_sample_ids=regression_sample_ids,
        regression_samples=regression_samples,
        acceptance_gate_ids=acceptance_gate_ids,
        acceptance_case_ids=acceptance_case_ids,
        supported_package_kinds=(
            supported_package_kinds if supported_package_kinds else expected_supported_package_kinds
        ),
        acceptance_report=acceptance_report,
        acceptance_report_asset=str(
            workspace_asset.get(
                "acceptance_report_asset",
                "sparse_tensor_regression_example_package/acceptance_report",
            )
        ),
        foundation_readiness=foundation_readiness,
        foundation_readiness_asset=str(
            workspace_asset.get(
                "foundation_readiness_asset",
                "foundation_readiness/dense_linalg_foundation_readiness",
            )
        ),
        integration_targets=tuple(
            str(item)
            for item in workspace_asset.get(
                "integration_targets",
                asset.get("integration_targets", ()),
            )
        ),
        workspace_routes=workspace_routes,
        diagnostics=_merge_unique_diagnostics(diagnostics),
        version_tag=str(workspace_asset.get("version_tag", DENSE_LINALG_FOUNDATION_VERSION)),
        resource_asset_path=str(
            workspace_asset.get(
                "resource_asset_path",
                "rsrc/hala-linalg/workspace-entry/dense_linalg_workspace_entry.json",
            )
        ),
        asset_path=str(
            workspace_asset.get(
                "workspace_asset_path",
                "desktop_shell.workspace/dense_linalg_workspace_entry",
            )
        ),
    )


def dense_linalg_workspace_entry() -> DenseLinalgWorkspaceEntry:
    return hala_dense_linalg_workspace_entry()


def hala_dense_linalg_workspace_entry_formal_object_records(
    sample_id: str,
) -> Tuple[Dict[str, Any], ...]:
    return hala_dense_linalg_workspace_entry().formal_object_records_for_sample(sample_id)


def hala_dense_linalg_workspace_entry_formal_object_record_map(
    sample_id: str,
) -> Dict[str, Dict[str, Any]]:
    return hala_dense_linalg_workspace_entry().formal_object_record_map_for_sample(sample_id)


def dense_linalg_workspace_entry_formal_object_record_map(
    sample_id: str,
) -> Dict[str, Dict[str, Any]]:
    return hala_dense_linalg_workspace_entry_formal_object_record_map(sample_id)


def hala_dense_linalg_workspace_entry_formal_object_record(
    sample_id: str,
    object_id: str,
) -> Optional[Dict[str, Any]]:
    return hala_dense_linalg_workspace_entry().formal_object_record_for_sample(
        sample_id,
        object_id,
    )


def dense_linalg_workspace_entry_formal_object_record(
    sample_id: str,
    object_id: str,
) -> Optional[Dict[str, Any]]:
    return hala_dense_linalg_workspace_entry_formal_object_record(sample_id, object_id)


def dense_linalg_workspace_entry_formal_object_records(
    sample_id: str,
) -> Tuple[Dict[str, Any], ...]:
    return hala_dense_linalg_workspace_entry_formal_object_records(sample_id)


def hala_dense_linalg_workspace_entry_package_record(
    sample_id: str,
    package_id: str,
) -> Optional[Dict[str, Any]]:
    return hala_dense_linalg_workspace_entry().package_record_for_sample(
        sample_id,
        package_id,
    )


def dense_linalg_workspace_entry_package_record(
    sample_id: str,
    package_id: str,
) -> Optional[Dict[str, Any]]:
    return hala_dense_linalg_workspace_entry_package_record(sample_id, package_id)


def hala_dense_linalg_workspace_entry_package_record_map(
    sample_id: str,
) -> Dict[str, Dict[str, Any]]:
    return hala_dense_linalg_workspace_entry().package_record_map_for_sample(sample_id)


def dense_linalg_workspace_entry_package_record_map(
    sample_id: str,
) -> Dict[str, Dict[str, Any]]:
    return hala_dense_linalg_workspace_entry_package_record_map(sample_id)


def hala_dense_linalg_workspace_entry_package_records(
    sample_id: str,
) -> Tuple[Dict[str, Any], ...]:
    return hala_dense_linalg_workspace_entry().package_records_for_sample(sample_id)


def dense_linalg_workspace_entry_package_records(
    sample_id: str,
) -> Tuple[Dict[str, Any], ...]:
    return hala_dense_linalg_workspace_entry_package_records(sample_id)


def hala_dense_linalg_workspace_route_payload_for_sample(
    sample_id: str,
    route_id: str,
) -> Optional[Dict[str, Any]]:
    return hala_dense_linalg_workspace_entry().route_payload_for_sample(
        sample_id,
        route_id,
    )


def dense_linalg_workspace_route_payload_for_sample(
    sample_id: str,
    route_id: str,
) -> Optional[Dict[str, Any]]:
    return hala_dense_linalg_workspace_route_payload_for_sample(sample_id, route_id)


def hala_dense_linalg_workspace_route_payload_for_target(
    sample_id: str,
    target: str,
) -> Optional[Dict[str, Any]]:
    return hala_dense_linalg_workspace_entry().route_payload_for_target(
        sample_id,
        target,
    )


def dense_linalg_workspace_route_payload_for_target(
    sample_id: str,
    target: str,
) -> Optional[Dict[str, Any]]:
    return hala_dense_linalg_workspace_route_payload_for_target(sample_id, target)


def hala_dense_linalg_workspace_route_payload_for_package(
    sample_id: str,
    package_id: str,
) -> Optional[Dict[str, Any]]:
    return hala_dense_linalg_workspace_entry().route_payload_for_package(
        sample_id,
        package_id,
    )


def dense_linalg_workspace_route_payload_for_package(
    sample_id: str,
    package_id: str,
) -> Optional[Dict[str, Any]]:
    return hala_dense_linalg_workspace_route_payload_for_package(sample_id, package_id)


def hala_dense_linalg_workspace_route_payload_map_for_sample(
    sample_id: str,
) -> Dict[str, Dict[str, Any]]:
    return hala_dense_linalg_workspace_entry().route_payload_map_for_sample(sample_id)


def dense_linalg_workspace_route_payload_map_for_sample(
    sample_id: str,
) -> Dict[str, Dict[str, Any]]:
    return hala_dense_linalg_workspace_route_payload_map_for_sample(sample_id)


def hala_dense_linalg_workspace_route_payloads_for_sample(
    sample_id: str,
) -> Tuple[Dict[str, Any], ...]:
    return hala_dense_linalg_workspace_entry().route_payloads_for_sample(sample_id)


def dense_linalg_workspace_route_payloads_for_sample(
    sample_id: str,
) -> Tuple[Dict[str, Any], ...]:
    return hala_dense_linalg_workspace_route_payloads_for_sample(sample_id)


def hala_dense_linalg_foundation_packet() -> DenseLinalgFoundationPacket:
    asset = _foundation_asset()
    asset_file = _asset_path()
    formal_objects = dense_linalg_formal_objects()
    capability_contracts = dense_linalg_capability_contracts()
    workflows = dense_linalg_workflow_contracts()
    acceptance_gates = dense_linalg_acceptance_gates()
    template_assets = dense_linalg_template_assets()
    stage_deliverables = dense_linalg_stage_deliverables()
    workspace_routes = dense_linalg_workspace_routes()
    external_bridges = dense_linalg_external_bridge_plans()
    shared_writeback_items = dense_linalg_shared_writeback_items()
    task_sheet = dense_linalg_task_sheet()
    diagnostics = []
    if not asset_file.exists():
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_FOUNDATION_ASSET_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="dense-linalg foundation asset is missing from the resource bundle",
                context={"expected_path": str(asset_file)},
            )
        )

    lib = load_dense_linalg_bridge()
    workspace_symbol = HALA_LINALG_FOUNDATION_NATIVE_SYMBOLS["workspace_budget"]
    if lib is not None and getattr(lib, workspace_symbol, None) is None:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_FOUNDATION_NATIVE_SYMBOL_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="native dense-linalg foundation workspace budgeting symbol is unavailable",
                context={"symbol": workspace_symbol},
            )
        )
    asset_statuses = _dense_linalg_foundation_asset_statuses(lib)
    (
        native_bridge_assets,
        formal_resource_path_assets,
        missing_assets,
        partial_native_bridge,
    ) = _dense_linalg_foundation_asset_status_summary(asset_statuses)
    if missing_assets:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_FOUNDATION_ASSET_BRIDGE_INCOMPLETE",
                severity=DiagnosticSeverity.WARNING,
                message=(
                    "dense-linalg foundation cannot fully serve the frozen asset bundle from either "
                    "the native bridge or the formal resource paths"
                ),
                context={
                    "missing_asset_symbols": [
                        item.asset_name for item in asset_statuses if not item.native_bridge_ready
                    ],
                    "missing_filesystem_assets": [
                        item.asset_name
                        for item in asset_statuses
                        if not item.formal_resource_path_ready
                    ],
                },
            )
        )
    elif partial_native_bridge:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_FOUNDATION_ASSET_FILESYSTEM_BUNDLE_READY",
                severity=DiagnosticSeverity.INFO,
                message=(
                    "dense-linalg foundation serves the frozen asset bundle from formal resource "
                    "paths while native asset exports remain deferred in the current bridge build"
                ),
                context={
                    "filesystem_assets": list(formal_resource_path_assets),
                    "missing_asset_symbols": list(formal_resource_path_assets),
                },
            )
        )
    elif native_bridge_assets:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_FOUNDATION_ASSET_BRIDGE_READY",
                severity=DiagnosticSeverity.INFO,
                message="native dense-linalg bridge exposes the full frozen asset bundle for formal stage assets",
                context={"asset_symbols": list(native_bridge_assets)},
            )
        )
    else:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_FOUNDATION_ASSET_FILESYSTEM_BUNDLE_READY",
                severity=DiagnosticSeverity.INFO,
                message="dense-linalg foundation serves the frozen asset bundle from the formal resource paths",
                context={"filesystem_assets": list(formal_resource_path_assets)},
            )
        )

    diagnostics.append(
        DiagnosticRecord(
            code="HALA_LINALG_FOUNDATION_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="dense-linalg foundation freezes formal objects, capability contracts, shared writeback items, public task sheets, and workspace entry routes",
            context={
                "formal_object_count": len(formal_objects),
                "capability_contract_count": len(capability_contracts),
                "workflow_count": len(workflows),
                "shared_writeback_count": len(shared_writeback_items),
                "task_count": len(task_sheet),
                "workspace_route_count": len(workspace_routes),
            },
        )
    )

    asset_workspace_route_ids = tuple(
        str(item.get("route_id", ""))
        for item in asset.get("workspace_entry_routes", ())
    )
    packet_workspace_route_ids = tuple(item.route_id for item in workspace_routes)
    if asset_workspace_route_ids and asset_workspace_route_ids != packet_workspace_route_ids:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_FOUNDATION_WORKSPACE_ROUTE_DRIFT",
                severity=DiagnosticSeverity.WARNING,
                message="foundation freeze asset and workspace entry asset disagree on dense-linalg workspace routes",
                context={
                    "foundation_asset_route_ids": list(asset_workspace_route_ids),
                    "workspace_entry_route_ids": list(packet_workspace_route_ids),
                },
            )
        )

    for bridge in external_bridges:
        if bridge.bridge_id == "numpy_runtime_fallback_bridge":
            continue
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_LINALG_EXTERNAL_REFERENCE_FROZEN",
                severity=DiagnosticSeverity.INFO,
                message=f"{bridge.reference_project} is frozen as a reference lane instead of an implementation dependency",
                context={
                    "bridge_id": bridge.bridge_id,
                    "scope": list(bridge.scope),
                    "replacement_stage": bridge.replacement_stage,
                    "replacement_plan": bridge.replacement_plan,
                },
            )
        )

    return DenseLinalgFoundationPacket(
        packet=str(asset.get("packet", DENSE_LINALG_FOUNDATION_PACKET)),
        stage=str(asset.get("stage", DENSE_LINALG_FOUNDATION_STAGE)),
        version_semantics=str(asset.get("version_semantics", DENSE_LINALG_FOUNDATION_VERSION)),
        frozen_objects=hala_dense_linalg_frozen_object_ids(),
        public_capabilities=hala_dense_linalg_public_capabilities(),
        internal_validation_only_capabilities=hala_dense_linalg_internal_validation_capabilities(),
        capability_contracts=capability_contracts,
        workflows_served=tuple(asset.get("workflows_served", ())),
        formal_objects=formal_objects,
        workflows=workflows,
        acceptance_gates=acceptance_gates,
        template_assets=template_assets,
        stage_deliverables=stage_deliverables,
        workspace_entry_id=str(asset.get("workspace_entry_id", "workspace_entry.dense_linalg_core")),
        workspace_entry_asset=str(
            asset.get(
                "workspace_entry_asset",
                "rsrc/hala-linalg/workspace-entry/dense_linalg_workspace_entry.json",
            )
        ),
        workspace_entry_routes=workspace_routes,
        external_bridges=external_bridges,
        task_sheet=task_sheet,
        shared_foundation_alignment=hala_dense_linalg_shared_foundation_alignment(),
        shared_writeback_items=shared_writeback_items,
        acceptance_thresholds=dict(asset.get("acceptance_thresholds", {})),
        acceptance_cases=dense_linalg_acceptance_suite(),
        asset_paths=hala_dense_linalg_asset_paths(),
        integration_targets=hala_dense_linalg_integration_targets(),
        hardware_evaluation_lanes=hala_dense_linalg_hardware_evaluation_lanes(),
        external_bridge_policy=dict(asset.get("external_bridge_policy", {})),
        diagnostics=tuple(diagnostics),
    )


def dense_linalg_foundation_packet() -> DenseLinalgFoundationPacket:
    return hala_dense_linalg_foundation_packet()


__all__ = [
    "DENSE_LINALG_FOUNDATION_PACKET",
    "DENSE_LINALG_FOUNDATION_STAGE",
    "DENSE_LINALG_FOUNDATION_VERSION",
    "DenseAcceptanceCase",
    "DenseLinalgAcceptanceEvaluation",
    "DenseLinalgAcceptanceGate",
    "DenseLinalgAcceptanceReport",
    "DenseLinalgCapabilityContract",
    "DenseLinalgCommitmentLevel",
    "DenseLinalgExternalBridgePlan",
    "DenseLinalgExternalBridgePolicy",
    "DenseLinalgFoundationAssetStatus",
    "DenseLinalgFoundationFreezeChecklist",
    "DenseLinalgFoundationReadiness",
    "DenseLinalgFoundationStatusSummary",
    "DenseLayoutDescriptor",
    "DenseLinalgFoundationPacket",
    "DenseLinalgFormalObject",
    "DenseLinalgGateDimension",
    "DenseLinalgGateEvaluation",
    "DenseLinalgRegressionSamplePack",
    "DenseLinalgResultObjectPack",
    "DenseLinalgSharedWritebackItem",
    "DenseLinalgStageDeliverable",
    "DenseLinalgTaskSheetEntry",
    "DenseLinalgTemplateAsset",
    "DenseLinalgWorkflowBundle",
    "DenseLinalgWorkflowContract",
    "DenseLinalgWorkspaceCachePack",
    "DenseLinalgWorkspaceEntry",
    "DenseLinalgWorkspaceRoute",
    "DenseMatrixPropertyArchive",
    "DenseResultValidationReport",
    "DenseValidationMode",
    "DenseWorkspaceBudgetEntry",
    "DenseWorkspaceBudgetTable",
    "DenseWorkspaceStrategy",
    "hala_dense_linalg_acceptance_report",
    "hala_dense_linalg_acceptance_suite",
    "dense_linalg_acceptance_case",
    "dense_linalg_acceptance_case_result",
    "dense_linalg_acceptance_case_results",
    "dense_linalg_acceptance_case_ids",
    "dense_linalg_acceptance_cases",
    "dense_linalg_acceptance_gate",
    "dense_linalg_acceptance_gates",
    "dense_linalg_acceptance_report",
    "dense_linalg_acceptance_suite",
    "dense_linalg_asset",
    "dense_linalg_asset_names",
    "dense_linalg_assets",
    "dense_linalg_asset_paths",
    "dense_linalg_build_regression_sample_pack",
    "dense_linalg_capability_contract",
    "dense_linalg_capability_contract_ids",
    "dense_linalg_capability_contracts_for_promotion_stage",
    "dense_linalg_capability_contracts_for_shared_foundation_dependency",
    "dense_linalg_capability_contracts_for_workflow_lane",
    "dense_linalg_capability_contracts",
    "dense_linalg_external_bridge_ids",
    "dense_linalg_external_bridge_policies",
    "dense_linalg_external_bridge_policy",
    "dense_linalg_external_bridge_plan",
    "dense_linalg_external_bridge_plans",
    "dense_linalg_external_bridge_plans_for_replacement_stage",
    "dense_linalg_external_bridge_plans_for_scope",
    "dense_linalg_formal_object",
    "dense_linalg_formal_object_ids",
    "dense_linalg_formal_objects_for_workflow_lane",
    "dense_linalg_foundation_asset_status",
    "dense_linalg_foundation_asset_statuses",
    "dense_linalg_foundation_blocking_items",
    "dense_linalg_foundation_freeze_checklist",
    "dense_linalg_foundation_freeze_checklist_for_workflow",
    "dense_linalg_foundation_gate_status",
    "dense_linalg_foundation_promotion_ready",
    "dense_linalg_foundation_readiness",
    "dense_linalg_foundation_status_summary",
    "dense_linalg_foundation_packet",
    "dense_linalg_frozen_object_ids",
    "dense_linalg_formal_objects",
    "dense_linalg_hardware_evaluation_lanes",
    "dense_linalg_integration_targets",
    "dense_linalg_internal_validation_capability_ids",
    "dense_linalg_internal_validation_capability_contracts",
    "dense_linalg_internal_validation_capabilities",
    "dense_linalg_loading_workflow_bundle",
    "dense_linalg_public_capability_ids",
    "dense_linalg_public_capability_contracts",
    "dense_linalg_public_capabilities",
    "dense_linalg_public_regression_samples",
    "dense_linalg_reference_profiles",
    "dense_linalg_modeling_workflow_bundle",
    "dense_linalg_regression_sample_formal_object_record",
    "dense_linalg_regression_sample_formal_object_record_map",
    "dense_linalg_regression_sample_formal_object_records",
    "dense_linalg_regression_sample_package_record",
    "dense_linalg_regression_sample_package_record_map",
    "dense_linalg_regression_sample_package_records",
    "dense_linalg_regression_sample",
    "dense_linalg_regression_sample_ids",
    "dense_linalg_regression_samples",
    "dense_linalg_regression_sample_packs",
    "dense_linalg_result_object_pack",
    "dense_linalg_runtime_alignment",
    "dense_linalg_shared_foundation_alignment",
    "dense_linalg_shared_writeback_item",
    "dense_linalg_shared_writeback_item_ids",
    "dense_linalg_shared_writeback_items",
    "dense_linalg_shared_writeback_items_for_shared_foundation_area",
    "dense_linalg_shared_writeback_items_for_workflow_lane",
    "dense_linalg_stage_deliverable",
    "dense_linalg_stage_deliverable_ids",
    "dense_linalg_stage_deliverables",
    "dense_linalg_strategy_workflow_bundle",
    "dense_linalg_task",
    "dense_linalg_task_ids",
    "dense_linalg_public_task_sheet",
    "dense_linalg_task_sheet",
    "dense_linalg_task_sheet_for_operation",
    "dense_linalg_task_sheet_for_required_output",
    "dense_linalg_task_sheet_for_role",
    "dense_linalg_task_sheet_for_workflow_lane",
    "dense_linalg_template_asset",
    "dense_linalg_template_asset_ids",
    "dense_linalg_template_assets",
    "dense_linalg_workflow_contract",
    "dense_linalg_workflow_contracts_for_entrypoint",
    "dense_linalg_workflow_contracts_for_formal_object",
    "dense_linalg_workflow_contracts_for_output",
    "dense_linalg_workflow_bundle",
    "dense_linalg_workflow_contracts",
    "dense_linalg_workflow_ids",
    "dense_linalg_whole_machine_entry_capability_contracts",
    "dense_linalg_workspace_cache_pack",
    "dense_linalg_workspace_entry",
    "dense_linalg_workspace_entry_formal_object_record",
    "dense_linalg_workspace_entry_formal_object_record_map",
    "dense_linalg_workspace_entry_formal_object_records",
    "dense_linalg_workspace_entry_package_record",
    "dense_linalg_workspace_entry_package_record_map",
    "dense_linalg_workspace_entry_package_records",
    "dense_linalg_workspace_route_ids",
    "dense_linalg_workspace_route",
    "dense_linalg_workspace_route_for_package",
    "dense_linalg_workspace_route_payload_for_package",
    "dense_linalg_workspace_route_payload_for_sample",
    "dense_linalg_workspace_route_payload_for_target",
    "dense_linalg_workspace_route_payload_map_for_sample",
    "dense_linalg_workspace_route_payloads_for_sample",
    "dense_linalg_workspace_routes_for_required_object",
    "dense_linalg_workspace_route_for_target",
    "dense_linalg_workspace_routes",
    "hala_dense_linalg_acceptance_case",
    "hala_dense_linalg_acceptance_case_result",
    "hala_dense_linalg_acceptance_case_results",
    "hala_dense_linalg_acceptance_case_ids",
    "hala_dense_linalg_acceptance_cases",
    "hala_dense_linalg_acceptance_gate",
    "hala_dense_linalg_acceptance_gates",
    "hala_dense_linalg_asset",
    "hala_dense_linalg_asset_names",
    "hala_dense_linalg_assets",
    "hala_dense_linalg_asset_paths",
    "hala_dense_linalg_capability_contracts",
    "hala_dense_linalg_capability_contract",
    "hala_dense_linalg_capability_contract_ids",
    "hala_dense_linalg_capability_contracts_for_promotion_stage",
    "hala_dense_linalg_capability_contracts_for_shared_foundation_dependency",
    "hala_dense_linalg_capability_contracts_for_workflow_lane",
    "hala_dense_linalg_external_bridge_ids",
    "hala_dense_linalg_external_bridge_policies",
    "hala_dense_linalg_external_bridge_policy",
    "hala_dense_linalg_external_bridge_plans",
    "hala_dense_linalg_external_bridge_plan",
    "hala_dense_linalg_external_bridge_plans_for_replacement_stage",
    "hala_dense_linalg_external_bridge_plans_for_scope",
    "hala_dense_linalg_foundation_asset_status",
    "hala_dense_linalg_foundation_asset_statuses",
    "hala_dense_linalg_foundation_blocking_items",
    "hala_dense_linalg_foundation_freeze_checklist",
    "hala_dense_linalg_foundation_freeze_checklist_for_workflow",
    "hala_dense_linalg_foundation_gate_status",
    "hala_dense_linalg_foundation_packet",
    "hala_dense_linalg_foundation_promotion_ready",
    "hala_dense_linalg_foundation_readiness",
    "hala_dense_linalg_foundation_status_summary",
    "hala_dense_linalg_formal_objects",
    "hala_dense_linalg_formal_object",
    "hala_dense_linalg_formal_object_ids",
    "hala_dense_linalg_formal_objects_for_workflow_lane",
    "hala_dense_linalg_frozen_object_ids",
    "hala_dense_linalg_hardware_evaluation_lanes",
    "hala_dense_linalg_integration_targets",
    "hala_dense_linalg_internal_validation_capability_ids",
    "hala_dense_linalg_internal_validation_capability_contracts",
    "hala_dense_linalg_internal_validation_capabilities",
    "hala_dense_linalg_loading_workflow_bundle",
    "hala_dense_linalg_modeling_workflow_bundle",
    "hala_dense_linalg_public_capability_ids",
    "hala_dense_linalg_public_capability_contracts",
    "hala_dense_linalg_public_capabilities",
    "hala_dense_linalg_public_regression_samples",
    "hala_dense_linalg_reference_profiles",
    "hala_dense_linalg_regression_sample_formal_object_record",
    "hala_dense_linalg_regression_sample_formal_object_record_map",
    "hala_dense_linalg_regression_sample_formal_object_records",
    "hala_dense_linalg_regression_sample_package_record",
    "hala_dense_linalg_regression_sample_package_record_map",
    "hala_dense_linalg_regression_sample_package_records",
    "hala_dense_linalg_regression_sample",
    "hala_dense_linalg_regression_sample_ids",
    "hala_dense_linalg_regression_samples",
    "hala_dense_linalg_runtime_alignment",
    "hala_dense_linalg_shared_foundation_alignment",
    "hala_dense_linalg_shared_writeback_items",
    "hala_dense_linalg_shared_writeback_item",
    "hala_dense_linalg_shared_writeback_item_ids",
    "hala_dense_linalg_shared_writeback_items_for_shared_foundation_area",
    "hala_dense_linalg_shared_writeback_items_for_workflow_lane",
    "hala_dense_linalg_stage_deliverables",
    "hala_dense_linalg_stage_deliverable",
    "hala_dense_linalg_stage_deliverable_ids",
    "hala_dense_linalg_task_sheet",
    "hala_dense_linalg_task",
    "hala_dense_linalg_task_ids",
    "hala_dense_linalg_public_task_sheet",
    "hala_dense_linalg_task_sheet_for_operation",
    "hala_dense_linalg_task_sheet_for_required_output",
    "hala_dense_linalg_task_sheet_for_role",
    "hala_dense_linalg_task_sheet_for_workflow_lane",
    "hala_dense_linalg_template_assets",
    "hala_dense_linalg_template_asset",
    "hala_dense_linalg_template_asset_ids",
    "hala_dense_linalg_workflow_contracts",
    "hala_dense_linalg_workflow_contract",
    "hala_dense_linalg_workflow_contracts_for_entrypoint",
    "hala_dense_linalg_workflow_contracts_for_formal_object",
    "hala_dense_linalg_workflow_contracts_for_output",
    "hala_dense_linalg_workflow_ids",
    "hala_dense_linalg_workflow_bundle",
    "hala_dense_linalg_strategy_workflow_bundle",
    "hala_dense_linalg_whole_machine_entry_capability_contracts",
    "hala_dense_linalg_workspace_entry",
    "hala_dense_linalg_workspace_entry_formal_object_record",
    "hala_dense_linalg_workspace_entry_formal_object_record_map",
    "hala_dense_linalg_workspace_entry_formal_object_records",
    "hala_dense_linalg_workspace_entry_package_record",
    "hala_dense_linalg_workspace_entry_package_record_map",
    "hala_dense_linalg_workspace_entry_package_records",
    "hala_dense_linalg_workspace_route_ids",
    "hala_dense_linalg_workspace_routes",
    "hala_dense_linalg_workspace_route",
    "hala_dense_linalg_workspace_route_for_package",
    "hala_dense_linalg_workspace_route_payload_for_package",
    "hala_dense_linalg_workspace_route_payload_for_sample",
    "hala_dense_linalg_workspace_route_payload_for_target",
    "hala_dense_linalg_workspace_route_payload_map_for_sample",
    "hala_dense_linalg_workspace_route_payloads_for_sample",
    "hala_dense_linalg_workspace_routes_for_required_object",
    "hala_dense_linalg_workspace_route_for_target",
    "layout_descriptor",
    "matrix_property_archive",
    "result_validation_report",
    "workspace_budget_table",
]
