"""Numeric format bridge facade for Topic 14 shared I/O and codec surfaces."""

from __future__ import annotations

import ctypes as _ct
from dataclasses import dataclass
from typing import Iterable

import numpy as _np

from hala.numeric._surface import get_c_library

_HALA_OK = 0
_HALA_ERR_NULL_PTR = -1
_HALA_ERR_SHAPE = -3
_HALA_ERR_INVALID_ARG = -8

_MATRIX_BINARY_HEADER_BYTES = 16
_VECTOR_BINARY_HEADER_BYTES = 8
_INT32_MAX = (1 << 31) - 1


@dataclass(frozen=True)
class FormatBridgeHeader:
    rows: int
    cols: int
    label: str = ""


def _raise_status(operation: str, status: int) -> None:
    if status == _HALA_ERR_NULL_PTR:
        raise ValueError(f"{operation} received a null or missing input")
    if status == _HALA_ERR_SHAPE:
        raise ValueError(f"{operation} rejected the requested shape")
    if status == _HALA_ERR_INVALID_ARG:
        raise ValueError(f"{operation} rejected the provided payload")
    raise RuntimeError(f"{operation} failed with native status {status}")


def _as_matrix(data) -> _np.ndarray:
    matrix = _np.asarray(data, dtype=_np.float64)
    if matrix.ndim == 1:
        matrix = matrix.reshape(1, -1)
    if matrix.ndim != 2:
        raise ValueError("matrix payload must be one-dimensional or two-dimensional")
    return _np.ascontiguousarray(matrix, dtype=_np.float64)


def _as_vector(data) -> _np.ndarray:
    vector = _np.asarray(data, dtype=_np.float64)
    if vector.ndim != 1:
        raise ValueError("vector payload must be one-dimensional")
    return _np.ascontiguousarray(vector, dtype=_np.float64)


def _matrix_binary_size_py(rows: int, cols: int) -> int:
    rows = int(rows)
    cols = int(cols)
    if rows < 0 or cols < 0:
        raise ValueError("rows and cols must be non-negative")
    element_count = rows * cols
    size = _MATRIX_BINARY_HEADER_BYTES + element_count * 8
    if size < _MATRIX_BINARY_HEADER_BYTES or size > _INT32_MAX:
        raise ValueError("matrix binary payload overflow")
    return size


def _vector_binary_size_py(n: int) -> int:
    n = int(n)
    if n < 0:
        raise ValueError("vector length must be non-negative")
    size = _VECTOR_BINARY_HEADER_BYTES + n * 8
    if size < _VECTOR_BINARY_HEADER_BYTES or size > _INT32_MAX:
        raise ValueError("vector binary payload overflow")
    return size


def _strip_bom(text: str) -> str:
    return text[1:] if text.startswith("\ufeff") else text


def _iter_data_lines(text: str) -> Iterable[str]:
    payload = _strip_bom(str(text))
    for raw_line in payload.splitlines():
        stripped = raw_line.lstrip(" \t\f\v")
        if not stripped or stripped.startswith("#"):
            continue
        yield raw_line


def _parse_delimited_shape(text: str, delimiter: str) -> tuple[int, int]:
    rows = 0
    cols = 0
    for raw_line in _iter_data_lines(text):
        fields = raw_line.split(delimiter)
        if any(not field.strip() for field in fields):
            raise ValueError("delimited payload contains an empty field")
        if cols == 0:
            cols = len(fields)
        elif len(fields) != cols:
            raise ValueError("delimited payload has ragged row widths")
        for field in fields:
            float(field.strip())
        rows += 1
    return rows, cols


def _read_delimited_py(text: str, delimiter: str, shape: tuple[int, int] | None) -> _np.ndarray:
    if shape is None:
        shape = _parse_delimited_shape(text, delimiter)
    rows, cols = shape
    rows = int(rows)
    cols = int(cols)
    if rows < 0 or cols < 0:
        raise ValueError("requested shape must be non-negative")
    if rows == 0 and cols == 0:
        return _np.zeros((0, 0), dtype=_np.float64)

    values = []
    actual_rows = 0
    for raw_line in _iter_data_lines(text):
        fields = raw_line.split(delimiter)
        if len(fields) != cols:
            raise ValueError("delimited payload does not match the requested shape")
        values.extend(float(field.strip()) for field in fields)
        actual_rows += 1

    if actual_rows != rows:
        raise ValueError("delimited payload does not match the requested shape")
    return _np.asarray(values, dtype=_np.float64).reshape(rows, cols)


def _write_delimited_py(matrix: _np.ndarray, delimiter: str) -> str:
    rows = []
    for row in matrix:
        rows.append(delimiter.join(f"{float(value):.15e}" for value in row))
    return "".join(f"{row}\n" for row in rows)


def _parse_header_py(text: str) -> FormatBridgeHeader:
    rows = None
    cols = None
    label = ""
    payload = _strip_bom(str(text))

    for raw_line in payload.splitlines():
        stripped = raw_line.lstrip(" \t\f\v")
        if not stripped:
            continue
        if not stripped.startswith("#"):
            break

        content = stripped[1:].strip()
        if content.startswith("rows:"):
            rows = int(content[5:].strip())
        elif content.startswith("cols:"):
            cols = int(content[5:].strip())
        elif content.startswith("label:"):
            label = content[6:].strip()

    if rows is None or cols is None:
        raise ValueError("header must define both rows and cols")
    if rows < 0 or cols < 0:
        raise ValueError("header shape must be non-negative")
    return FormatBridgeHeader(rows=rows, cols=cols, label=label)


def _write_header_py(rows: int, cols: int, label: str | None = None) -> str:
    rows = int(rows)
    cols = int(cols)
    if rows < 0 or cols < 0:
        raise ValueError("rows and cols must be non-negative")
    label_text = "unnamed" if label is None else str(label)
    return (
        "# HaLa numeric data\n"
        f"# rows: {rows}\n"
        f"# cols: {cols}\n"
        f"# label: {label_text}\n"
    )


def _buffer_ptr(buffer) -> int:
    return _ct.addressof(buffer)


def _configure_native_exports():
    lib = get_c_library()
    if lib is None:
        return None
    if getattr(lib, "_hala_formatbridge_ready", False):
        return lib

    mutable_char_buffer = _ct.c_void_p
    int_ptr = _ct.POINTER(_ct.c_int32)
    double_ptr = _ct.POINTER(_ct.c_double)
    u8_ptr = _ct.POINTER(_ct.c_uint8)

    required = (
        "hala_fmt_matrix_binary_size",
        "hala_fmt_vector_binary_size",
        "hala_fmt_write_csv",
        "hala_fmt_write_tsv",
        "hala_fmt_write_header",
        "hala_fmt_probe_csv_shape",
        "hala_fmt_probe_tsv_shape",
        "hala_fmt_read_csv",
        "hala_fmt_read_tsv",
        "hala_fmt_parse_header",
        "hala_fmt_write_binary",
        "hala_fmt_read_binary",
        "hala_fmt_write_vec",
        "hala_fmt_read_vec",
    )
    for name in required:
        if getattr(lib, name, None) is None:
            return None

    lib.hala_fmt_matrix_binary_size.argtypes = (_ct.c_int32, _ct.c_int32)
    lib.hala_fmt_matrix_binary_size.restype = _ct.c_int32
    lib.hala_fmt_vector_binary_size.argtypes = (_ct.c_int32,)
    lib.hala_fmt_vector_binary_size.restype = _ct.c_int32
    lib.hala_fmt_write_csv.argtypes = (double_ptr, _ct.c_int32, _ct.c_int32, mutable_char_buffer, _ct.c_int32, int_ptr)
    lib.hala_fmt_write_csv.restype = _ct.c_int32
    lib.hala_fmt_write_tsv.argtypes = (double_ptr, _ct.c_int32, _ct.c_int32, mutable_char_buffer, _ct.c_int32, int_ptr)
    lib.hala_fmt_write_tsv.restype = _ct.c_int32
    lib.hala_fmt_write_header.argtypes = (_ct.c_int32, _ct.c_int32, _ct.c_char_p, mutable_char_buffer, _ct.c_int32, int_ptr)
    lib.hala_fmt_write_header.restype = _ct.c_int32
    lib.hala_fmt_probe_csv_shape.argtypes = (_ct.c_char_p, int_ptr, int_ptr)
    lib.hala_fmt_probe_csv_shape.restype = _ct.c_int32
    lib.hala_fmt_probe_tsv_shape.argtypes = (_ct.c_char_p, int_ptr, int_ptr)
    lib.hala_fmt_probe_tsv_shape.restype = _ct.c_int32
    lib.hala_fmt_read_csv.argtypes = (_ct.c_char_p, double_ptr, _ct.c_int32, _ct.c_int32)
    lib.hala_fmt_read_csv.restype = _ct.c_int32
    lib.hala_fmt_read_tsv.argtypes = (_ct.c_char_p, double_ptr, _ct.c_int32, _ct.c_int32)
    lib.hala_fmt_read_tsv.restype = _ct.c_int32
    lib.hala_fmt_parse_header.argtypes = (_ct.c_char_p, int_ptr, int_ptr, mutable_char_buffer, _ct.c_int32)
    lib.hala_fmt_parse_header.restype = _ct.c_int32
    lib.hala_fmt_write_binary.argtypes = (double_ptr, _ct.c_int32, _ct.c_int32, u8_ptr, _ct.c_int32, int_ptr)
    lib.hala_fmt_write_binary.restype = _ct.c_int32
    lib.hala_fmt_read_binary.argtypes = (u8_ptr, _ct.c_int32, double_ptr, int_ptr, int_ptr)
    lib.hala_fmt_read_binary.restype = _ct.c_int32
    lib.hala_fmt_write_vec.argtypes = (double_ptr, _ct.c_int32, u8_ptr, _ct.c_int32, int_ptr)
    lib.hala_fmt_write_vec.restype = _ct.c_int32
    lib.hala_fmt_read_vec.argtypes = (u8_ptr, _ct.c_int32, double_ptr, int_ptr)
    lib.hala_fmt_read_vec.restype = _ct.c_int32
    setattr(lib, "_hala_formatbridge_ready", True)
    return lib


def formatbridge_native_available() -> bool:
    return _configure_native_exports() is not None


def formatbridge_matrix_binary_size(rows: int, cols: int) -> int:
    lib = _configure_native_exports()
    if lib is None:
        return _matrix_binary_size_py(rows, cols)
    size = int(lib.hala_fmt_matrix_binary_size(int(rows), int(cols)))
    if size < 0:
        raise ValueError("matrix binary size request is invalid")
    return size


def formatbridge_vector_binary_size(n: int) -> int:
    lib = _configure_native_exports()
    if lib is None:
        return _vector_binary_size_py(n)
    size = int(lib.hala_fmt_vector_binary_size(int(n)))
    if size < 0:
        raise ValueError("vector binary size request is invalid")
    return size


def formatbridge_write_csv(data) -> str:
    matrix = _as_matrix(data)
    lib = _configure_native_exports()
    if lib is None:
        return _write_delimited_py(matrix, ",")

    estimated_bytes = max(int(matrix.size * 32 + matrix.shape[0] + 1), 64)
    buffer = _ct.create_string_buffer(estimated_bytes)
    written = _ct.c_int32()
    status = int(
        lib.hala_fmt_write_csv(
            matrix.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            int(matrix.shape[0]),
            int(matrix.shape[1]),
            _buffer_ptr(buffer),
            len(buffer),
            _ct.byref(written),
        )
    )
    if status != _HALA_OK:
        _raise_status("hala_fmt_write_csv", status)
    return _ct.string_at(buffer, int(written.value)).decode("utf-8")


def formatbridge_write_tsv(data) -> str:
    matrix = _as_matrix(data)
    lib = _configure_native_exports()
    if lib is None:
        return _write_delimited_py(matrix, "\t")

    estimated_bytes = max(int(matrix.size * 32 + matrix.shape[0] + 1), 64)
    buffer = _ct.create_string_buffer(estimated_bytes)
    written = _ct.c_int32()
    status = int(
        lib.hala_fmt_write_tsv(
            matrix.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            int(matrix.shape[0]),
            int(matrix.shape[1]),
            _buffer_ptr(buffer),
            len(buffer),
            _ct.byref(written),
        )
    )
    if status != _HALA_OK:
        _raise_status("hala_fmt_write_tsv", status)
    return _ct.string_at(buffer, int(written.value)).decode("utf-8")


def formatbridge_write_header(rows: int, cols: int, label: str | None = None) -> str:
    lib = _configure_native_exports()
    if lib is None:
        return _write_header_py(rows, cols, label)

    label_bytes = None if label is None else str(label).encode("utf-8")
    buffer_size = max(256, 64 + (0 if label_bytes is None else len(label_bytes)))
    buffer = _ct.create_string_buffer(buffer_size)
    written = _ct.c_int32()
    status = int(
        lib.hala_fmt_write_header(
            int(rows),
            int(cols),
            label_bytes,
            _buffer_ptr(buffer),
            buffer_size,
            _ct.byref(written),
        )
    )
    if status != _HALA_OK:
        _raise_status("hala_fmt_write_header", status)
    return _ct.string_at(buffer, int(written.value)).decode("utf-8")


def formatbridge_probe_csv_shape(text: str) -> tuple[int, int]:
    lib = _configure_native_exports()
    if lib is None:
        return _parse_delimited_shape(text, ",")
    rows = _ct.c_int32()
    cols = _ct.c_int32()
    status = int(lib.hala_fmt_probe_csv_shape(str(text).encode("utf-8"), _ct.byref(rows), _ct.byref(cols)))
    if status != _HALA_OK:
        _raise_status("hala_fmt_probe_csv_shape", status)
    return int(rows.value), int(cols.value)


def formatbridge_probe_tsv_shape(text: str) -> tuple[int, int]:
    lib = _configure_native_exports()
    if lib is None:
        return _parse_delimited_shape(text, "\t")
    rows = _ct.c_int32()
    cols = _ct.c_int32()
    status = int(lib.hala_fmt_probe_tsv_shape(str(text).encode("utf-8"), _ct.byref(rows), _ct.byref(cols)))
    if status != _HALA_OK:
        _raise_status("hala_fmt_probe_tsv_shape", status)
    return int(rows.value), int(cols.value)


def formatbridge_read_csv(text: str, *, shape: tuple[int, int] | None = None) -> _np.ndarray:
    lib = _configure_native_exports()
    if lib is None:
        return _read_delimited_py(text, ",", shape)
    rows, cols = formatbridge_probe_csv_shape(text) if shape is None else (int(shape[0]), int(shape[1]))
    if rows == 0 and cols == 0:
        return _np.zeros((0, 0), dtype=_np.float64)
    matrix = _np.empty(rows * cols, dtype=_np.float64)
    status = int(
        lib.hala_fmt_read_csv(
            str(text).encode("utf-8"),
            matrix.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            rows,
            cols,
        )
    )
    if status != _HALA_OK:
        _raise_status("hala_fmt_read_csv", status)
    return matrix.reshape(rows, cols)


def formatbridge_read_tsv(text: str, *, shape: tuple[int, int] | None = None) -> _np.ndarray:
    lib = _configure_native_exports()
    if lib is None:
        return _read_delimited_py(text, "\t", shape)
    rows, cols = formatbridge_probe_tsv_shape(text) if shape is None else (int(shape[0]), int(shape[1]))
    if rows == 0 and cols == 0:
        return _np.zeros((0, 0), dtype=_np.float64)
    matrix = _np.empty(rows * cols, dtype=_np.float64)
    status = int(
        lib.hala_fmt_read_tsv(
            str(text).encode("utf-8"),
            matrix.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            rows,
            cols,
        )
    )
    if status != _HALA_OK:
        _raise_status("hala_fmt_read_tsv", status)
    return matrix.reshape(rows, cols)


def formatbridge_parse_header(text: str) -> FormatBridgeHeader:
    lib = _configure_native_exports()
    if lib is None:
        return _parse_header_py(text)
    rows = _ct.c_int32()
    cols = _ct.c_int32()
    label_buffer = _ct.create_string_buffer(4096)
    status = int(
        lib.hala_fmt_parse_header(
            str(text).encode("utf-8"),
            _ct.byref(rows),
            _ct.byref(cols),
            _buffer_ptr(label_buffer),
            4096,
        )
    )
    if status != _HALA_OK:
        _raise_status("hala_fmt_parse_header", status)
    return FormatBridgeHeader(
        rows=int(rows.value),
        cols=int(cols.value),
        label=label_buffer.value.decode("utf-8"),
    )


def formatbridge_write_binary_matrix(data) -> bytes:
    matrix = _as_matrix(data)
    lib = _configure_native_exports()
    if lib is None:
        header = int(matrix.shape[0]).to_bytes(8, "little", signed=False)
        header += int(matrix.shape[1]).to_bytes(8, "little", signed=False)
        return header + matrix.astype(_np.float64, copy=False).tobytes(order="C")

    buffer = (_ct.c_uint8 * formatbridge_matrix_binary_size(*matrix.shape))()
    written = _ct.c_int32()
    status = int(
        lib.hala_fmt_write_binary(
            matrix.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            int(matrix.shape[0]),
            int(matrix.shape[1]),
            buffer,
            len(buffer),
            _ct.byref(written),
        )
    )
    if status != _HALA_OK:
        _raise_status("hala_fmt_write_binary", status)
    return bytes(buffer[: int(written.value)])


def formatbridge_read_binary_matrix(payload: bytes | bytearray | memoryview) -> _np.ndarray:
    raw = bytes(payload)
    lib = _configure_native_exports()
    if lib is None:
        if len(raw) < _MATRIX_BINARY_HEADER_BYTES:
            raise ValueError("matrix binary payload is too small")
        rows = int.from_bytes(raw[:8], "little", signed=False)
        cols = int.from_bytes(raw[8:16], "little", signed=False)
        expected = _matrix_binary_size_py(rows, cols)
        if len(raw) < expected:
            raise ValueError("matrix binary payload is truncated")
        data = _np.frombuffer(raw[_MATRIX_BINARY_HEADER_BYTES:expected], dtype="<f8").copy()
        return data.reshape(rows, cols)

    rows = _ct.c_int32()
    cols = _ct.c_int32()
    buffer = (_ct.c_uint8 * len(raw)).from_buffer_copy(raw)
    status = int(lib.hala_fmt_read_binary(buffer, len(raw), None, _ct.byref(rows), _ct.byref(cols)))
    if status != _HALA_OK:
        _raise_status("hala_fmt_read_binary", status)
    if rows.value == 0 and cols.value == 0:
        return _np.zeros((0, 0), dtype=_np.float64)
    matrix = _np.empty(int(rows.value) * int(cols.value), dtype=_np.float64)
    status = int(
        lib.hala_fmt_read_binary(
            buffer,
            len(raw),
            matrix.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            _ct.byref(rows),
            _ct.byref(cols),
        )
    )
    if status != _HALA_OK:
        _raise_status("hala_fmt_read_binary", status)
    return matrix.reshape(int(rows.value), int(cols.value))


def formatbridge_write_binary_vector(data) -> bytes:
    vector = _as_vector(data)
    lib = _configure_native_exports()
    if lib is None:
        header = int(vector.shape[0]).to_bytes(8, "little", signed=False)
        return header + vector.astype(_np.float64, copy=False).tobytes(order="C")

    buffer = (_ct.c_uint8 * formatbridge_vector_binary_size(vector.shape[0]))()
    written = _ct.c_int32()
    status = int(
        lib.hala_fmt_write_vec(
            vector.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            int(vector.shape[0]),
            buffer,
            len(buffer),
            _ct.byref(written),
        )
    )
    if status != _HALA_OK:
        _raise_status("hala_fmt_write_vec", status)
    return bytes(buffer[: int(written.value)])


def formatbridge_read_binary_vector(payload: bytes | bytearray | memoryview) -> _np.ndarray:
    raw = bytes(payload)
    lib = _configure_native_exports()
    if lib is None:
        if len(raw) < _VECTOR_BINARY_HEADER_BYTES:
            raise ValueError("vector binary payload is too small")
        count = int.from_bytes(raw[:8], "little", signed=False)
        expected = _vector_binary_size_py(count)
        if len(raw) < expected:
            raise ValueError("vector binary payload is truncated")
        return _np.frombuffer(raw[_VECTOR_BINARY_HEADER_BYTES:expected], dtype="<f8").copy()

    count = _ct.c_int32()
    buffer = (_ct.c_uint8 * len(raw)).from_buffer_copy(raw)
    status = int(lib.hala_fmt_read_vec(buffer, len(raw), None, _ct.byref(count)))
    if status != _HALA_OK:
        _raise_status("hala_fmt_read_vec", status)
    if count.value == 0:
        return _np.zeros((0,), dtype=_np.float64)
    vector = _np.empty(int(count.value), dtype=_np.float64)
    status = int(
        lib.hala_fmt_read_vec(
            buffer,
            len(raw),
            vector.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            _ct.byref(count),
        )
    )
    if status != _HALA_OK:
        _raise_status("hala_fmt_read_vec", status)
    return vector


__all__ = [
    "FormatBridgeHeader",
    "formatbridge_native_available",
    "formatbridge_matrix_binary_size",
    "formatbridge_vector_binary_size",
    "formatbridge_write_csv",
    "formatbridge_write_tsv",
    "formatbridge_write_header",
    "formatbridge_probe_csv_shape",
    "formatbridge_probe_tsv_shape",
    "formatbridge_read_csv",
    "formatbridge_read_tsv",
    "formatbridge_parse_header",
    "formatbridge_write_binary_matrix",
    "formatbridge_read_binary_matrix",
    "formatbridge_write_binary_vector",
    "formatbridge_read_binary_vector",
]
