"""Shared diagnostic records for numeric foundation modules.

These modules must stay importable even when the wider Python numeric stack
is unavailable. When ``hala.core.foundation`` cannot be imported, fall back to
lightweight local diagnostic records so foundation packets and frozen assets
remain reachable.
"""

from __future__ import annotations

from dataclasses import dataclass, fields, is_dataclass
from enum import Enum
from typing import Any, Dict, Mapping


try:
    from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
except Exception:
    class DiagnosticSeverity(str, Enum):
        INFO = "info"
        WARNING = "warning"


    def _plain_value(value: Any) -> Any:
        if isinstance(value, Enum):
            return value.value
        if hasattr(value, "to_dict"):
            return value.to_dict()
        if is_dataclass(value):
            return {
                field.name: _plain_value(getattr(value, field.name))
                for field in fields(value)
            }
        if isinstance(value, tuple):
            return [_plain_value(item) for item in value]
        if isinstance(value, list):
            return [_plain_value(item) for item in value]
        if isinstance(value, dict):
            return {key: _plain_value(item) for key, item in value.items()}
        return value


    @dataclass(frozen=True)
    class DiagnosticRecord:
        code: str
        severity: DiagnosticSeverity
        message: str
        context: Mapping[str, Any]

        def to_dict(self) -> Dict[str, Any]:
            return {
                field.name: _plain_value(getattr(self, field.name))
                for field in fields(self)
            }


__all__ = [
    "DiagnosticRecord",
    "DiagnosticSeverity",
]
