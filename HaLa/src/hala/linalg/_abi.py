"""Dense linalg shared ABI helpers."""

from __future__ import annotations

import ctypes
from typing import Any

import numpy as np

DENSE_LINALG_BRIDGE_ENTRYPOINT = "hala._c_bridge._get_lib"
HALA_EIG_NATIVE_CONTRACT = "symmetric_real_only"
HALA_QR_NATIVE_CONTRACT = {
    "complete": "Q:(m,m), R:(m,n)",
    "reduced": "Q:(m,k), R:(k,n), k=min(m,n)",
    "native_mode": "complete",
    "wide_input_supported": True,
    "header_macros": (
        "HALA_EIG_NATIVE_CONTRACT_SYMMETRIC_REAL_ONLY",
        "HALA_QR_NATIVE_MODE_COMPLETE_ONLY",
        "HALA_QR_NATIVE_WIDE_MATRIX_SUPPORTED",
    ),
}
HALA_LINALG_FOUNDATION_NATIVE_SYMBOLS = {
    "workspace_budget": "hala_linalg_workspace_budget_bytes",
    "result_storage": "hala_linalg_result_storage_bytes",
    "foundation_version": "hala_linalg_foundation_version",
    "validation_max_abs_diff": "hala_linalg_validation_max_abs_diff",
    "validation_relative_diff": "hala_linalg_validation_relative_diff",
    "layout_descriptor": "hala_linalg_layout_descriptor_init",
    "matrix_property_archive": "hala_linalg_matrix_property_archive_init",
    "workspace_budget_table": "hala_linalg_workspace_budget_table_init",
    "validation_reference": "hala_linalg_validation_report_reference_init",
    "validation_lu": "hala_linalg_validation_report_lu_init",
    "validation_qr": "hala_linalg_validation_report_qr_init",
    "validation_cholesky": "hala_linalg_validation_report_cholesky_init",
    "validation_ldl": "hala_linalg_validation_report_ldl_init",
    "validation_svd": "hala_linalg_validation_report_svd_init",
    "validation_eig": "hala_linalg_validation_report_eig_init",
    "validation_eigh": "hala_linalg_validation_report_eigh_init",
    "validation_solve": "hala_linalg_validation_report_solve_init",
    "validation_lstsq": "hala_linalg_validation_report_lstsq_init",
}
HALA_LINALG_FROZEN_ASSET_NATIVE_SYMBOLS = {
    "foundation_packet": "hala_linalg_dense_foundation_packet_json",
    "task_sheet": "hala_linalg_dense_task_sheet_jsonl",
    "acceptance_report": "hala_linalg_dense_acceptance_report_json",
    "foundation_readiness": "hala_linalg_dense_foundation_readiness_json",
    "workspace_entry": "hala_linalg_dense_workspace_entry_json",
}
HALA_LINALG_FROZEN_ASSET_BUNDLE_NATIVE_SYMBOLS = {
    "count": "hala_linalg_dense_asset_count",
    "name_at": "hala_linalg_dense_asset_name_at",
    "path": "hala_linalg_dense_asset_path",
    "text": "hala_linalg_dense_asset_text",
}

_HALA_MAX_NDIM = 32
_HALA_LINALG_TAG_CAPACITY = 48
_HALA_F32 = 0
_HALA_F64 = 1
_HALA_C64 = 2
_HALA_C128 = 3
_HALA_I32 = 4
_HALA_I64 = 5
_HALA_U8 = 6
_HALA_BOOL = 7


class _HalaArray(ctypes.Structure):
    _fields_ = [
        ("data", ctypes.c_void_p),
        ("shape", ctypes.c_int64 * _HALA_MAX_NDIM),
        ("strides", ctypes.c_int64 * _HALA_MAX_NDIM),
        ("ndim", ctypes.c_int32),
        ("size", ctypes.c_int64),
        ("dtype", ctypes.c_int32),
        ("refcount", ctypes.c_int32),
        ("flags", ctypes.c_uint32),
        ("base", ctypes.c_void_p),
    ]


class _HalaLinalgLayoutDescriptor(ctypes.Structure):
    _fields_ = [
        ("version_tag", ctypes.c_char * _HALA_LINALG_TAG_CAPACITY),
        ("ndim", ctypes.c_int32),
        ("batch_ndim", ctypes.c_int32),
        ("batch_shape", ctypes.c_int64 * _HALA_MAX_NDIM),
        ("rows", ctypes.c_int64),
        ("cols", ctypes.c_int64),
        ("size", ctypes.c_int64),
        ("dtype", ctypes.c_int32),
        ("layout_kind", ctypes.c_int32),
        ("device_kind", ctypes.c_int32),
        ("device_id", ctypes.c_int32),
        ("transpose_ready", ctypes.c_int32),
        ("leading_dimension", ctypes.c_int64),
        ("element_stride_bytes", ctypes.c_uint64),
        ("row_stride_bytes", ctypes.c_uint64),
        ("column_stride_bytes", ctypes.c_uint64),
        ("nbytes", ctypes.c_uint64),
        ("array_flags", ctypes.c_uint32),
        ("diagnostic_flags", ctypes.c_uint32),
    ]


class _HalaLinalgMatrixPropertyArchive(ctypes.Structure):
    _fields_ = [
        ("version_tag", ctypes.c_char * _HALA_LINALG_TAG_CAPACITY),
        ("layout", _HalaLinalgLayoutDescriptor),
        ("property_flags", ctypes.c_uint64),
        ("diagnostic_flags", ctypes.c_uint32),
        ("numerical_rank", ctypes.c_int64),
        ("lower_bandwidth", ctypes.c_int32),
        ("upper_bandwidth", ctypes.c_int32),
        ("symmetry_error", ctypes.c_double),
        ("hermitian_error", ctypes.c_double),
        ("orthogonality_error", ctypes.c_double),
        ("diagonal_min_abs", ctypes.c_double),
        ("diagonal_max_abs", ctypes.c_double),
        ("condition_estimate", ctypes.c_double),
        ("frobenius_norm", ctypes.c_double),
        ("one_norm", ctypes.c_double),
        ("infinity_norm", ctypes.c_double),
    ]


class _HalaLinalgWorkspaceBudgetTable(ctypes.Structure):
    _fields_ = [
        ("version_tag", ctypes.c_char * _HALA_LINALG_TAG_CAPACITY),
        ("operation", ctypes.c_int32),
        ("strategy", ctypes.c_int32),
        ("rows", ctypes.c_int64),
        ("cols", ctypes.c_int64),
        ("nrhs", ctypes.c_int64),
        ("input_matrix_bytes", ctypes.c_uint64),
        ("rhs_bytes", ctypes.c_uint64),
        ("result_storage_bytes", ctypes.c_uint64),
        ("minimal_workspace_bytes", ctypes.c_uint64),
        ("recommended_workspace_bytes", ctypes.c_uint64),
        ("peak_workspace_bytes", ctypes.c_uint64),
        ("reusable_workspace_bytes", ctypes.c_uint64),
        ("diagnostic_flags", ctypes.c_uint32),
    ]


class _HalaLinalgResultValidationReport(ctypes.Structure):
    _fields_ = [
        ("version_tag", ctypes.c_char * _HALA_LINALG_TAG_CAPACITY),
        ("operation", ctypes.c_int32),
        ("validation_mode", ctypes.c_int32),
        ("diagnostic_flags", ctypes.c_uint32),
        ("passed", ctypes.c_int32),
        ("input_rows", ctypes.c_int64),
        ("input_cols", ctypes.c_int64),
        ("rhs_cols", ctypes.c_int64),
        ("max_abs_diff", ctypes.c_double),
        ("relative_diff", ctypes.c_double),
        ("reconstruction_error", ctypes.c_double),
        ("residual_norm", ctypes.c_double),
        ("reference_error", ctypes.c_double),
        ("eigen_residual", ctypes.c_double),
        ("orthogonality_error", ctypes.c_double),
        ("left_orthogonality_error", ctypes.c_double),
        ("right_orthogonality_error", ctypes.c_double),
        ("vector_orthogonality_error", ctypes.c_double),
        ("triangular_error", ctypes.c_double),
        ("lower_unit_diagonal_error", ctypes.c_double),
        ("upper_triangle_error", ctypes.c_double),
    ]


def _numpy_to_hala_dtype(dtype: np.dtype) -> int:
    if dtype == np.dtype(np.float32):
        return _HALA_F32
    if dtype == np.dtype(np.float64):
        return _HALA_F64
    if dtype == np.dtype(np.complex64):
        return _HALA_C64
    if dtype == np.dtype(np.complex128):
        return _HALA_C128
    if dtype == np.dtype(np.int32):
        return _HALA_I32
    if dtype == np.dtype(np.int64):
        return _HALA_I64
    if dtype == np.dtype(np.uint8):
        return _HALA_U8
    if dtype == np.dtype(np.bool_):
        return _HALA_BOOL
    raise TypeError(f"unsupported native dtype for dense-linalg bridge: {dtype}")


def native_array_from_numpy(lib, value: Any):
    array_value = np.ascontiguousarray(np.asarray(value))
    shape = (ctypes.c_int64 * max(array_value.ndim, 1))(
        *([int(dim) for dim in array_value.shape] or [0])
    )
    lib.hala_array_from_data.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int32,
        ctypes.POINTER(ctypes.c_int64),
        ctypes.c_int32,
    ]
    lib.hala_array_from_data.restype = ctypes.POINTER(_HalaArray)
    handle = lib.hala_array_from_data(
        array_value.ctypes.data_as(ctypes.c_void_p),
        ctypes.c_int32(array_value.ndim),
        shape,
        ctypes.c_int32(_numpy_to_hala_dtype(array_value.dtype)),
    )
    return handle, array_value


def native_array_decref(lib, handle) -> None:
    if lib is None or not handle:
        return
    lib.hala_array_decref.argtypes = [ctypes.POINTER(_HalaArray)]
    lib.hala_array_decref.restype = None
    lib.hala_array_decref(handle)


def load_dense_linalg_bridge():
    """Load the shared dense-linalg bridge if available."""
    try:
        from hala._c_bridge import _get_lib

        return _get_lib()
    except Exception:
        return None


def _decode_native_c_string(payload) -> str | None:
    if payload is None:
        return None
    if isinstance(payload, bytes):
        return payload.decode("utf-8")
    decoded = ctypes.cast(payload, ctypes.c_char_p).value
    if decoded is None:
        return None
    return decoded.decode("utf-8")


def load_dense_linalg_frozen_asset_names() -> tuple[str, ...] | None:
    """Enumerate frozen dense-linalg asset names from the native bridge when available."""
    lib = load_dense_linalg_bridge()
    if lib is None:
        return None
    count_fn = getattr(
        lib,
        HALA_LINALG_FROZEN_ASSET_BUNDLE_NATIVE_SYMBOLS["count"],
        None,
    )
    name_at_fn = getattr(
        lib,
        HALA_LINALG_FROZEN_ASSET_BUNDLE_NATIVE_SYMBOLS["name_at"],
        None,
    )
    if count_fn is None or name_at_fn is None:
        return None
    count_fn.argtypes = []
    count_fn.restype = ctypes.c_int32
    name_at_fn.argtypes = [ctypes.c_int32]
    name_at_fn.restype = ctypes.c_char_p
    count = int(count_fn())
    if count <= 0:
        return ()
    names = []
    for index in range(count):
        name = _decode_native_c_string(name_at_fn(ctypes.c_int32(index)))
        if name:
            names.append(name)
    return tuple(names)


def load_dense_linalg_frozen_asset_path(asset_name: str) -> str | None:
    """Resolve a frozen dense-linalg asset path from the native bridge when available."""
    lib = load_dense_linalg_bridge()
    if lib is None:
        return None
    function = getattr(
        lib,
        HALA_LINALG_FROZEN_ASSET_BUNDLE_NATIVE_SYMBOLS["path"],
        None,
    )
    if function is None:
        return None
    function.argtypes = [ctypes.c_char_p]
    function.restype = ctypes.c_char_p
    return _decode_native_c_string(function(str(asset_name).encode("utf-8")))


def load_dense_linalg_frozen_asset_text(asset_name: str) -> str | None:
    """Return frozen dense-linalg asset text from the native bridge when available."""
    lib = load_dense_linalg_bridge()
    if lib is None:
        return None

    bundle_function = getattr(
        lib,
        HALA_LINALG_FROZEN_ASSET_BUNDLE_NATIVE_SYMBOLS["text"],
        None,
    )
    if bundle_function is not None:
        bundle_function.argtypes = [ctypes.c_char_p]
        bundle_function.restype = ctypes.c_char_p
        payload = _decode_native_c_string(bundle_function(str(asset_name).encode("utf-8")))
        if payload is not None:
            return payload

    symbol = HALA_LINALG_FROZEN_ASSET_NATIVE_SYMBOLS.get(str(asset_name))
    if symbol is None:
        return None
    function = getattr(lib, symbol, None)
    if function is None:
        return None
    function.argtypes = []
    function.restype = ctypes.c_char_p
    return _decode_native_c_string(function())


def expected_native_qr_shapes(matrix: Any) -> tuple[tuple[int, int], tuple[int, int]]:
    """Return the ABI-level complete QR shapes for the input matrix."""
    array_value = np.asarray(matrix)
    if array_value.ndim != 2:
        raise ValueError("QR shape contract requires a rank-2 matrix")
    rows, cols = int(array_value.shape[0]), int(array_value.shape[1])
    return (rows, rows), (rows, cols)


def is_real_symmetric_matrix(matrix: Any, *, atol: float = 1e-12) -> bool:
    """Check whether a matrix satisfies the native symmetric-real eig contract."""
    array_value = np.asarray(matrix)
    if array_value.ndim != 2 or array_value.shape[0] != array_value.shape[1]:
        return False
    if np.iscomplexobj(array_value):
        return False
    return bool(np.allclose(array_value, array_value.T, atol=atol, rtol=atol))
