"""Matrix Market exchange helpers for HaLa sparse and dense matrices."""

from __future__ import annotations

from dataclasses import dataclass, fields, is_dataclass
from enum import Enum
from pathlib import Path
from typing import Any, Iterable, Optional, TextIO

import numpy as np

from hala.core.foundation import (
    DenseDescriptor,
    DiagnosticRecord,
    DiagnosticSeverity,
    SparseDescriptor,
    describe_dense,
    describe_sparse,
)

from .formats import COOMatrix, CSCMatrix, CSRMatrix, SparseMatrix


MatrixMarketDescriptor = DenseDescriptor | SparseDescriptor

_VALID_STORAGE = {"array", "coordinate"}
_VALID_FIELD = {"real", "integer", "complex", "pattern"}
_VALID_SYMMETRY = {"general", "symmetric", "skew-symmetric", "hermitian"}
_VALID_RETURN_FORMAT = {"auto", "dense", "coo", "csr", "csc"}


@dataclass(frozen=True)
class MatrixMarketReport:
    source: Optional[str]
    object_kind: str
    storage: str
    field: str
    symmetry: str
    shape: tuple[int, int]
    nnz: int
    comment_lines: tuple[str, ...]
    returned_format: str
    descriptor: MatrixMarketDescriptor
    diagnostics: tuple[DiagnosticRecord, ...]

    def to_dict(self) -> dict[str, Any]:
        return {field.name: _plain_value(getattr(self, field.name)) for field in fields(self)}

    @property
    def object_type(self) -> str:
        return "matrix"

    @property
    def format(self) -> str:
        return self.storage

    @property
    def entries(self) -> int:
        return self.nnz

    @property
    def comments(self) -> tuple[str, ...]:
        return self.comment_lines


class MatrixMarketError(ValueError):
    """Raised when a Matrix Market payload cannot be parsed or emitted."""


MatrixMarketInfo = MatrixMarketReport


def _plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
    if hasattr(value, "to_dict"):
        return value.to_dict()
    if is_dataclass(value):
        return {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}
    if isinstance(value, tuple):
        return [_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_plain_value(item) for item in value]
    if isinstance(value, dict):
        return {key: _plain_value(item) for key, item in value.items()}
    return value


def _normalize_comment_lines(comment: str | Iterable[str] | None) -> list[str]:
    if comment is None:
        return []
    if isinstance(comment, str):
        lines = comment.splitlines() or [comment]
    else:
        lines = []
        for item in comment:
            lines.extend(str(item).splitlines() or [str(item)])
    return [line.lstrip("% ").rstrip() for line in lines]


def _read_text_payload(source: str | Path | TextIO) -> tuple[str, Optional[str]]:
    if hasattr(source, "read"):
        handle = source
        return str(handle.read()), getattr(handle, "name", None)

    if isinstance(source, Path):
        return source.read_text(encoding="utf-8"), str(source)

    payload = str(source)
    stripped = payload.lstrip()
    if "\n" in payload or stripped.startswith("%%MatrixMarket"):
        return payload, None

    path = Path(payload)
    if path.exists():
        return path.read_text(encoding="utf-8"), str(path)
    return payload, None


def _write_text_payload(target: str | Path | TextIO | None, payload: str) -> str | Path | TextIO:
    if target is None:
        return payload
    if hasattr(target, "write"):
        target.write(payload)
        return target
    if isinstance(target, Path):
        target.write_text(payload, encoding="utf-8")
        return target
    path = Path(str(target))
    path.write_text(payload, encoding="utf-8")
    return path


def _value_from_tokens(tokens: list[str], field: str, *, line_no: int) -> complex | float | int:
    if field == "pattern":
        if len(tokens) != 2:
            raise ValueError(f"Matrix Market pattern entry at line {line_no} must have 2 columns")
        return 1.0
    if field in {"real", "integer"}:
        if len(tokens) != 3:
            raise ValueError(f"Matrix Market {field} entry at line {line_no} must have 3 columns")
        return int(tokens[2]) if field == "integer" else float(tokens[2])
    if field == "complex":
        if len(tokens) != 4:
            raise ValueError(f"Matrix Market complex entry at line {line_no} must have 4 columns")
        return complex(float(tokens[2]), float(tokens[3]))
    raise ValueError(f"unsupported Matrix Market field: {field}")


def _array_value_from_tokens(tokens: list[str], field: str, *, line_no: int) -> complex | float | int:
    if field == "pattern":
        raise ValueError("Matrix Market array payload does not support pattern fields")
    if field == "complex":
        if len(tokens) != 2:
            raise ValueError(f"Matrix Market complex array entry at line {line_no} must have 2 columns")
        return complex(float(tokens[0]), float(tokens[1]))
    if field == "integer":
        if len(tokens) != 1:
            raise ValueError(f"Matrix Market integer array entry at line {line_no} must have 1 column")
        return int(tokens[0])
    if field == "real":
        if len(tokens) != 1:
            raise ValueError(f"Matrix Market real array entry at line {line_no} must have 1 column")
        return float(tokens[0])
    raise ValueError(f"unsupported Matrix Market field: {field}")


def _field_dtype(field: str) -> np.dtype:
    if field == "integer":
        return np.dtype(np.int64)
    if field == "complex":
        return np.dtype(np.complex128)
    return np.dtype(np.float64)


def _expand_symmetric_entry(
    row: int,
    col: int,
    value: complex | float | int,
    symmetry: str,
) -> tuple[list[int], list[int], list[complex | float | int]]:
    rows = [row]
    cols = [col]
    values = [value]
    if row == col or symmetry == "general":
        return rows, cols, values
    if symmetry == "symmetric":
        mirror = value
    elif symmetry == "skew-symmetric":
        mirror = -value
    elif symmetry == "hermitian":
        mirror = np.conjugate(value)
    else:
        raise ValueError(f"unsupported Matrix Market symmetry: {symmetry}")
    rows.append(col)
    cols.append(row)
    values.append(mirror)
    return rows, cols, values


def _is_symmetric_dense(array: np.ndarray, symmetry: str) -> bool:
    if array.ndim != 2 or array.shape[0] != array.shape[1]:
        return symmetry == "general"
    if symmetry == "general":
        return True
    if symmetry == "symmetric":
        return bool(np.allclose(array, array.T))
    if symmetry == "skew-symmetric":
        return bool(np.allclose(array, -array.T))
    if symmetry == "hermitian":
        return bool(np.allclose(array, array.conj().T))
    return False


def _auto_symmetry(array: np.ndarray) -> str:
    if array.ndim != 2 or array.shape[0] != array.shape[1]:
        return "general"
    if np.iscomplexobj(array):
        if np.allclose(array, array.conj().T):
            return "hermitian"
    else:
        if np.allclose(array, array.T):
            return "symmetric"
        if np.allclose(array, -array.T):
            return "skew-symmetric"
    return "general"


def _infer_field(array: np.ndarray) -> str:
    if np.iscomplexobj(array):
        return "complex"
    if np.issubdtype(array.dtype, np.integer) or np.issubdtype(array.dtype, np.bool_):
        return "integer"
    return "real"


def _descriptor_for_value(value: Any) -> MatrixMarketDescriptor:
    if getattr(value, "_is_sparse", False):
        return describe_sparse(value, name="matrix_market_object")
    return describe_dense(value, name="matrix_market_object")


def _coerce_return_value(
    value: COOMatrix | np.ndarray,
    *,
    storage: str,
    requested_format: str,
) -> tuple[Any, str]:
    if storage == "array":
        if requested_format in {"auto", "dense"}:
            return value, "dense"
        dense = np.asarray(value)
        if requested_format == "coo":
            return CSRMatrix.from_dense(dense).tocoo(), "coo"
        if requested_format == "csr":
            return CSRMatrix.from_dense(dense), "csr"
        if requested_format == "csc":
            return CSRMatrix.from_dense(dense).tocsc(), "csc"
        raise ValueError(f"unsupported Matrix Market return format: {requested_format}")

    coo = value if isinstance(value, COOMatrix) else CSRMatrix.from_dense(np.asarray(value)).tocoo()
    if requested_format == "auto":
        requested_format = "csr"
    if requested_format == "coo":
        return coo, "coo"
    if requested_format == "csr":
        return coo.tocsr(), "csr"
    if requested_format == "csc":
        return coo.tocsc(), "csc"
    if requested_format == "dense":
        return coo.toarray(), "dense"
    raise ValueError(f"unsupported Matrix Market return format: {requested_format}")


def _parse_header_and_body(payload: str) -> tuple[str, str, str, list[str], list[tuple[int, str]]]:
    logical_lines: list[tuple[int, str]] = [
        (index + 1, raw.rstrip())
        for index, raw in enumerate(payload.splitlines())
        if raw.strip()
    ]
    if not logical_lines:
        raise ValueError("empty Matrix Market payload")

    header_line_no, header = logical_lines[0]
    header_tokens = header.split()
    if len(header_tokens) != 5 or header_tokens[0] != "%%MatrixMarket" or header_tokens[1].lower() != "matrix":
        raise ValueError(f"invalid Matrix Market header at line {header_line_no}")

    storage = header_tokens[2].lower()
    field = header_tokens[3].lower()
    symmetry = header_tokens[4].lower()
    if storage not in _VALID_STORAGE:
        raise ValueError(f"unsupported Matrix Market storage: {storage}")
    if field not in _VALID_FIELD:
        raise ValueError(f"unsupported Matrix Market field: {field}")
    if symmetry not in _VALID_SYMMETRY:
        raise ValueError(f"unsupported Matrix Market symmetry: {symmetry}")

    comments: list[str] = []
    body_lines: list[tuple[int, str]] = []
    for line_no, line in logical_lines[1:]:
        stripped = line.strip()
        if stripped.startswith("%"):
            comments.append(stripped[1:].lstrip())
        else:
            body_lines.append((line_no, stripped))

    if not body_lines:
        raise ValueError("Matrix Market payload is missing the size line")
    return storage, field, symmetry, comments, body_lines


def _parse_coordinate_body(
    field: str,
    symmetry: str,
    body_lines: list[tuple[int, str]],
) -> tuple[COOMatrix, tuple[DiagnosticRecord, ...]]:
    size_line_no, size_line = body_lines[0]
    size_tokens = size_line.split()
    if len(size_tokens) != 3:
        raise ValueError(f"Matrix Market coordinate size line at {size_line_no} must have 3 columns")

    rows_count, cols_count, nnz_count = (int(token) for token in size_tokens)
    entry_lines = body_lines[1:]
    if len(entry_lines) != nnz_count:
        raise ValueError(
            "Matrix Market coordinate body entry count does not match the declared nnz"
        )

    expanded_rows: list[int] = []
    expanded_cols: list[int] = []
    expanded_values: list[complex | float | int] = []
    diagnostics: list[DiagnosticRecord] = []

    for line_no, line in entry_lines:
        tokens = line.split()
        value = _value_from_tokens(tokens, field, line_no=line_no)
        row = int(tokens[0]) - 1
        col = int(tokens[1]) - 1
        if row < 0 or row >= rows_count or col < 0 or col >= cols_count:
            raise ValueError(f"Matrix Market coordinate entry at line {line_no} is out of bounds")
        if symmetry == "skew-symmetric" and row == col and value != 0:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_MATRIX_MARKET_SKEW_DIAGONAL_NONZERO",
                    severity=DiagnosticSeverity.WARNING,
                    message="skew-symmetric Matrix Market input had a non-zero diagonal entry",
                    context={"line": line_no, "row": row, "col": col},
                )
            )
        row_items, col_items, value_items = _expand_symmetric_entry(row, col, value, symmetry)
        expanded_rows.extend(row_items)
        expanded_cols.extend(col_items)
        expanded_values.extend(value_items)

    dtype = _field_dtype(field)
    coo = COOMatrix(
        np.asarray(expanded_values, dtype=dtype),
        np.asarray(expanded_rows, dtype=np.int64),
        np.asarray(expanded_cols, dtype=np.int64),
        shape=(rows_count, cols_count),
    ).sum_duplicates()
    return coo, tuple(diagnostics)


def _parse_array_body(
    field: str,
    symmetry: str,
    body_lines: list[tuple[int, str]],
) -> tuple[np.ndarray, tuple[DiagnosticRecord, ...]]:
    size_line_no, size_line = body_lines[0]
    size_tokens = size_line.split()
    if len(size_tokens) != 2:
        raise ValueError(f"Matrix Market array size line at {size_line_no} must have 2 columns")

    rows_count, cols_count = (int(token) for token in size_tokens)
    if symmetry != "general" and rows_count != cols_count:
        raise ValueError("Matrix Market symmetric array payload must be square")

    entry_lines = body_lines[1:]
    values = [
        _array_value_from_tokens(line.split(), field, line_no=line_no)
        for line_no, line in entry_lines
    ]
    dtype = _field_dtype(field)
    diagnostics: list[DiagnosticRecord] = []

    if symmetry == "general":
        expected = rows_count * cols_count
        if len(values) != expected:
            raise ValueError("Matrix Market array body entry count does not match the matrix shape")
        array = np.asarray(values, dtype=dtype).reshape((rows_count, cols_count), order="F")
        return array, tuple(diagnostics)

    expected = cols_count * (cols_count + 1) // 2
    if len(values) != expected:
        raise ValueError("Matrix Market symmetric array body entry count does not match the lower triangle")

    array = np.zeros((rows_count, cols_count), dtype=dtype)
    index = 0
    for col in range(cols_count):
        for row in range(col, rows_count):
            value = values[index]
            index += 1
            array[row, col] = value
            if row == col:
                continue
            if symmetry == "symmetric":
                array[col, row] = value
            elif symmetry == "skew-symmetric":
                array[col, row] = -value
            elif symmetry == "hermitian":
                array[col, row] = np.conjugate(value)
    return array, tuple(diagnostics)


def _build_report(
    value: Any,
    *,
    source: Optional[str],
    storage: str,
    field: str,
    symmetry: str,
    comment_lines: list[str],
    returned_format: str,
    diagnostics: tuple[DiagnosticRecord, ...],
) -> MatrixMarketReport:
    descriptor = _descriptor_for_value(value)
    merged_diagnostics = list(getattr(descriptor, "diagnostics", ()))
    merged_diagnostics.extend(diagnostics)
    if field == "integer" and getattr(value, "_is_sparse", False) and getattr(descriptor, "dtype", "") != "int64":
        merged_diagnostics.append(
            DiagnosticRecord(
                code="HALA_MATRIX_MARKET_INTEGER_COERCED_TO_FLOAT",
                severity=DiagnosticSeverity.INFO,
                message="integer Matrix Market sparse payload was normalized to HaLa sparse float storage",
                context={"returned_dtype": getattr(descriptor, "dtype", "unknown")},
            )
        )
    if symmetry != "general":
        merged_diagnostics.append(
            DiagnosticRecord(
                code="HALA_MATRIX_MARKET_SYMMETRY_CONTRACT",
                severity=DiagnosticSeverity.INFO,
                message="Matrix Market symmetry contract was applied during parse or write",
                context={"symmetry": symmetry},
            )
        )
    return MatrixMarketReport(
        source=source,
        object_kind="sparse" if getattr(value, "_is_sparse", False) else "dense",
        storage=storage,
        field=field,
        symmetry=symmetry,
        shape=tuple(int(dim) for dim in descriptor.shape),  # type: ignore[arg-type]
        nnz=int(getattr(descriptor, "nnz", np.count_nonzero(np.asarray(value)))),
        comment_lines=tuple(comment_lines),
        returned_format=returned_format,
        descriptor=descriptor,
        diagnostics=tuple(merged_diagnostics),
    )


def mmread(
    source: str | Path | TextIO,
    *,
    format: str = "auto",
    return_report: bool = False,
    return_info: bool = False,
) -> Any:
    """Read a Matrix Market payload into a dense or sparse HaLa object."""

    if format not in _VALID_RETURN_FORMAT:
        raise ValueError(f"unsupported Matrix Market return format: {format}")
    if return_info:
        return_report = True

    try:
        payload, source_label = _read_text_payload(source)
        storage, field, symmetry, comments, body_lines = _parse_header_and_body(payload)

        if storage == "coordinate":
            parsed_value, diagnostics = _parse_coordinate_body(field, symmetry, body_lines)
        else:
            parsed_value, diagnostics = _parse_array_body(field, symmetry, body_lines)

        value, returned_format = _coerce_return_value(parsed_value, storage=storage, requested_format=format)
        report = _build_report(
            value,
            source=source_label,
            storage=storage,
            field=field,
            symmetry=symmetry,
            comment_lines=comments,
            returned_format=returned_format,
            diagnostics=diagnostics,
        )
        if return_report:
            return value, report
        return value
    except ValueError as exc:
        raise MatrixMarketError(str(exc)) from exc


def matrix_market_inspect(source: str | Path | TextIO) -> MatrixMarketReport:
    """Inspect a Matrix Market payload and return its normalized report."""

    _, report = mmread(source, return_report=True)
    return report


def _coordinate_entries_from_sparse(matrix: SparseMatrix, symmetry: str) -> list[tuple[int, int, Any]]:
    coo = matrix.tocoo().sum_duplicates()
    entries: list[tuple[int, int, Any]] = []
    for row, col, value in zip(coo.row.tolist(), coo.col.tolist(), coo.data.tolist()):
        if symmetry != "general" and row < col:
            continue
        entries.append((int(row), int(col), value))
    return entries


def _format_scalar(value: Any, field: str, *, precision: int) -> str:
    if field == "complex":
        complex_value = complex(value)
        return f"{complex_value.real:.{precision}g} {complex_value.imag:.{precision}g}"
    if field == "integer":
        return str(int(round(float(value))))
    return f"{float(value):.{precision}g}"


def mmwrite(
    target: str | Path | TextIO | None,
    matrix: Any,
    *,
    comment: str | Iterable[str] | None = None,
    symmetry: str = "auto",
    precision: int = 17,
    return_report: bool = False,
    return_info: bool = False,
) -> Any:
    """Write a dense or sparse matrix into Matrix Market text or a target handle."""

    try:
        if return_info:
            return_report = True
        if symmetry not in _VALID_SYMMETRY | {"auto"}:
            raise ValueError(f"unsupported Matrix Market symmetry option: {symmetry}")

        is_sparse = getattr(matrix, "_is_sparse", False)
        dense = matrix.toarray() if is_sparse else np.asarray(getattr(matrix, "data", matrix))
        if dense.ndim != 2:
            raise ValueError("Matrix Market exchange only supports rank-2 matrices")

        resolved_symmetry = _auto_symmetry(dense) if symmetry == "auto" else symmetry
        if resolved_symmetry != "general" and not _is_symmetric_dense(dense, resolved_symmetry):
            raise ValueError(
                f"matrix does not satisfy the requested Matrix Market symmetry: {resolved_symmetry}"
            )

        field = _infer_field(np.asarray(dense))
        storage = "coordinate" if is_sparse else "array"
        comment_lines = _normalize_comment_lines(comment)
        lines = [f"%%MatrixMarket matrix {storage} {field} {resolved_symmetry}"]
        lines.extend(f"% {line}" if line else "%" for line in comment_lines)

        if storage == "coordinate":
            sparse = matrix if isinstance(matrix, SparseMatrix) else CSRMatrix.from_dense(dense)
            entries = _coordinate_entries_from_sparse(sparse, resolved_symmetry)
            lines.append(f"{sparse.shape[0]} {sparse.shape[1]} {len(entries)}")
            for row, col, value in entries:
                scalar = _format_scalar(value, field, precision=precision)
                lines.append(f"{row + 1} {col + 1} {scalar}")
            returned_value = _write_text_payload(target, "\n".join(lines) + "\n")
            report_value = sparse.tocsr() if not isinstance(sparse, CSRMatrix) else sparse
            returned_format = "path" if target is not None else "text"
        else:
            rows, cols = dense.shape
            lines.append(f"{rows} {cols}")
            if resolved_symmetry == "general":
                iterable = dense.reshape(-1, order="F")
            else:
                lower_triangle: list[Any] = []
                for col in range(cols):
                    for row in range(col, rows):
                        lower_triangle.append(dense[row, col])
                iterable = lower_triangle
            for value in iterable:
                lines.append(_format_scalar(value, field, precision=precision))
            returned_value = _write_text_payload(target, "\n".join(lines) + "\n")
            report_value = dense
            returned_format = "path" if target is not None else "text"

        report = _build_report(
            report_value,
            source=str(target) if target is not None and not hasattr(target, "write") else getattr(target, "name", None),
            storage=storage,
            field=field,
            symmetry=resolved_symmetry,
            comment_lines=comment_lines,
            returned_format=returned_format,
            diagnostics=(),
        )
        if return_report:
            return returned_value, report
        return returned_value
    except ValueError as exc:
        raise MatrixMarketError(str(exc)) from exc


matrix_market_read = mmread
matrix_market_write = mmwrite
mminfo = matrix_market_inspect
read_matrix_market = mmread
write_matrix_market = mmwrite


__all__ = [
    "MatrixMarketError",
    "MatrixMarketInfo",
    "MatrixMarketReport",
    "mminfo",
    "matrix_market_inspect",
    "matrix_market_read",
    "matrix_market_write",
    "mmread",
    "mmwrite",
    "read_matrix_market",
    "write_matrix_market",
]
