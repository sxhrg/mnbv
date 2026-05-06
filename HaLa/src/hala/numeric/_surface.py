"""Python facade 共享 backend/fallback 探测工具。"""

from __future__ import annotations

from dataclasses import dataclass, fields
from enum import Enum
from typing import Any, Dict, Mapping, Sequence, Tuple

from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity


_NATIVE_BACKEND_KEYS = ("c_ctypes", "c_pybind", "rust", "zig")


@dataclass(frozen=True)
class PythonSurfaceBackendPacket:
    """描述 Python facade 当前选中的调度后端。"""

    surface: str
    selected_backend: str
    fallback_backend: str
    native_library_loaded: bool
    available_backends: Mapping[str, bool]
    operations: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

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


def available_native_backends() -> Dict[str, bool]:
    """返回 facade 关心的原生后端探测结果。"""
    try:
        from hala._bindings import available_backends

        discovered = dict(available_backends())
    except Exception:
        discovered = {}

    return {name: bool(discovered.get(name, False)) for name in _NATIVE_BACKEND_KEYS}


def get_c_library():
    """返回 ctypes C bridge 的句柄；不可用时返回 None。"""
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


def python_surface_backend_packet(
    surface: str,
    operations: Sequence[str],
    *,
    preferred_backend: str = "c_ctypes",
    fallback_backend: str = "python",
) -> PythonSurfaceBackendPacket:
    """为 facade 包生成统一的 backend/fallback 视图。"""
    backends = available_native_backends()
    c_library = get_c_library()
    selected_backend = preferred_backend if preferred_backend == "c_ctypes" and c_library is not None else fallback_backend

    surface_code = surface.upper().replace("-", "_")
    diagnostics = []

    if selected_backend == preferred_backend:
        diagnostics.append(
            DiagnosticRecord(
                code=f"HALA_{surface_code}_CTYPES_ACTIVE",
                severity=DiagnosticSeverity.INFO,
                message=f"{surface} surface is dispatching through the ctypes native bridge",
                context={"backend": preferred_backend},
            )
        )
    elif any(backends.values()):
        enabled = sorted(name for name, is_enabled in backends.items() if is_enabled)
        diagnostics.append(
            DiagnosticRecord(
                code=f"HALA_{surface_code}_PYTHON_FALLBACK",
                severity=DiagnosticSeverity.INFO,
                message=f"{surface} surface is using the Python fallback because the ctypes bridge is unavailable",
                context={
                    "preferred_backend": preferred_backend,
                    "available_native_backends": enabled,
                },
            )
        )
    else:
        diagnostics.append(
            DiagnosticRecord(
                code=f"HALA_{surface_code}_PYTHON_FALLBACK",
                severity=DiagnosticSeverity.WARNING,
                message=f"{surface} surface is using the Python fallback because no native backend is currently available",
                context={"preferred_backend": preferred_backend},
            )
        )

    return PythonSurfaceBackendPacket(
        surface=surface,
        selected_backend=selected_backend,
        fallback_backend=fallback_backend,
        native_library_loaded=bool(c_library is not None),
        available_backends=backends,
        operations=tuple(operations),
        diagnostics=tuple(diagnostics),
    )


__all__ = [
    "PythonSurfaceBackendPacket",
    "available_native_backends",
    "get_c_library",
    "python_surface_backend_packet",
]
