"""Symbolic-native ctypes capability probing for the HaLa symbolic surface."""

from __future__ import annotations

import ctypes
import os
import sys
from dataclasses import dataclass, fields
from functools import lru_cache
from pathlib import Path
from typing import Any, Optional, Tuple


_LEGACY_EXPR_EXPORTS = (
    "hala_sym_number",
    "hala_sym_variable",
    "hala_sym_add",
    "hala_sym_mul",
    "hala_sym_pow",
    "hala_sym_sin",
    "hala_sym_cos",
    "hala_sym_exp",
    "hala_sym_log",
    "hala_sym_diff",
    "hala_sym_simplify",
    "hala_sym_eval",
    "hala_sym_to_string",
    "hala_sym_free_all",
)

_FOUNDATION_EXPORTS = (
    "hala_sym_context_create",
    "hala_sym_context_destroy",
    "hala_sym_parse",
    "hala_sym_parse_result_free",
    "hala_sym_to_string",
    "hala_symbolic_expression_object_init",
    "hala_symbolic_shared_subexpression_index_init",
    "hala_symbolic_shared_subexpression_index_build",
    "hala_symbolic_shared_subexpression_index_destroy",
    "hala_symbolic_ir_version_descriptor_get",
    "hala_symbolic_status_descriptor_count",
    "hala_symbolic_status_descriptor_get",
    "hala_symbolic_status_descriptor_find",
    "hala_symbolic_status_name",
    "hala_symbolic_status_diagnostic_tag",
    "hala_symbolic_status_message",
    "hala_symbolic_node_tag_table_count",
    "hala_symbolic_node_tag_table_get",
    "hala_symbolic_workflow_contract_count",
    "hala_symbolic_workflow_contract_get",
    "hala_symbolic_workflow_contract_find",
    "hala_symbolic_asset_package_count",
    "hala_symbolic_asset_package_get",
    "hala_symbolic_frozen_object_count",
    "hala_symbolic_frozen_object_get",
    "hala_symbolic_public_capability_count",
    "hala_symbolic_public_capability_get",
    "hala_symbolic_internal_validation_capability_count",
    "hala_symbolic_internal_validation_capability_get",
    "hala_symbolic_runtime_alignment_count",
    "hala_symbolic_runtime_alignment_get",
    "hala_symbolic_integration_target_count",
    "hala_symbolic_integration_target_get",
    "hala_symbolic_reference_profile_count",
    "hala_symbolic_reference_profile_get",
    "hala_symbolic_formal_object_count",
    "hala_symbolic_formal_object_get",
    "hala_symbolic_formal_object_find",
    "hala_symbolic_formal_asset_pack_count",
    "hala_symbolic_formal_asset_pack_get",
    "hala_symbolic_formal_asset_pack_find",
    "hala_symbolic_acceptance_sample_count",
    "hala_symbolic_acceptance_sample_get",
    "hala_symbolic_acceptance_sample_find",
    "hala_symbolic_acceptance_gate_default",
    "hala_symbolic_acceptance_report_build",
    "hala_symbolic_acceptance_report_build_for_sample",
    "hala_symbolic_hardware_path_count",
    "hala_symbolic_hardware_path_get",
    "hala_symbolic_template_asset_count",
    "hala_symbolic_template_asset_get",
    "hala_symbolic_external_bridge_count",
    "hala_symbolic_external_bridge_get",
    "hala_symbolic_capability_commitment_count",
    "hala_symbolic_capability_commitment_get",
    "hala_symbolic_capability_commitment_find",
    "hala_symbolic_stage_milestone_count",
    "hala_symbolic_stage_milestone_get",
    "hala_symbolic_stage_milestone_find",
    "hala_symbolic_first_usable_workflow_profile_count",
    "hala_symbolic_first_usable_workflow_profile_get",
    "hala_symbolic_first_usable_workflow_profile_find",
    "hala_symbolic_first_usable_workflow_profile_find_by_workflow",
    "hala_symbolic_first_usable_packet_asset_path",
    "hala_symbolic_cross_module_packet_asset_path",
    "hala_symbolic_performance_closure_packet_asset_path",
    "hala_symbolic_workspace_target_count",
    "hala_symbolic_workspace_target_get",
    "hala_symbolic_foundation_delivery_audit_asset_path",
    "hala_symbolic_first_usable_workflow_capability_init",
    "hala_symbolic_first_usable_workflow_capability_build",
    "hala_symbolic_first_usable_workflow_capability_build_by_workflow",
    "hala_symbolic_first_usable_workflow_capability_destroy",
    "hala_symbolic_result_object_package_init",
    "hala_symbolic_foundation_packet_get",
    "hala_symbolic_result_object_package_build",
    "hala_symbolic_result_object_package_destroy",
    "hala_symbolic_rule_rewrite_cache_package_init",
    "hala_symbolic_rule_rewrite_cache_package_build",
    "hala_symbolic_rule_rewrite_cache_package_destroy",
    "hala_symbolic_hybrid_sample_package_init",
    "hala_symbolic_hybrid_sample_package_build",
    "hala_symbolic_hybrid_sample_package_destroy",
    "hala_symbolic_workspace_entry_init",
    "hala_symbolic_workspace_entry_build",
    "hala_symbolic_workspace_entry_build_for_sample",
    "hala_symbolic_workspace_entry_destroy",
    "hala_symbolic_performance_closure_packet_init",
    "hala_symbolic_performance_closure_packet_build",
    "hala_symbolic_performance_closure_packet_destroy",
)

_DLL_DIRECTORIES = []


@dataclass(frozen=True)
class SymbolicNativeProbe:
    library_loaded: bool
    legacy_expr_ready: bool
    foundation_ready: bool
    missing_legacy_expr_exports: Tuple[str, ...]
    missing_foundation_exports: Tuple[str, ...]
    legacy_library_path: Optional[str] = None
    foundation_library_path: Optional[str] = None
    foundation_contract_diagnostic: str = "not_assessed"

    def to_dict(self) -> dict[str, Any]:
        return {
            field.name: getattr(self, field.name)
            for field in fields(self)
        }


@dataclass(frozen=True)
class _LoadedLibrary:
    lib: Any
    path: str


@dataclass(frozen=True)
class _LibraryAssessment:
    lib: Any
    path: str
    missing_legacy: Tuple[str, ...]
    missing_foundation: Tuple[str, ...]
    foundation_contract_ready: bool
    foundation_contract_diagnostic: str


class _SmokeParseResult(ctypes.Structure):
    _fields_ = [
        ("expr", ctypes.c_void_p),
        ("errors", ctypes.c_void_p),
        ("error_count", ctypes.c_uint32),
        ("error_capacity", ctypes.c_uint32),
    ]


class _SmokeExpressionObject(ctypes.Structure):
    _fields_ = [
        ("root", ctypes.c_void_p),
        ("root_tag", ctypes.c_int32),
        ("ir_version", ctypes.c_uint32),
        ("structural_hash", ctypes.c_uint32),
        ("node_count", ctypes.c_uint32),
        ("edge_count", ctypes.c_uint32),
        ("max_depth", ctypes.c_uint32),
        ("symbol_node_count", ctypes.c_uint32),
        ("numeric_leaf_count", ctypes.c_uint32),
        ("function_node_count", ctypes.c_uint32),
        ("validation_issue_count", ctypes.c_uint32),
        ("undefined_node_count", ctypes.c_uint32),
        ("nonfinite_numeric_count", ctypes.c_uint32),
        ("repeated_subexpression_count", ctypes.c_uint32),
        ("repeated_occurrence_count", ctypes.c_uint32),
        ("accumulated_flags", ctypes.c_uint32),
        ("status", ctypes.c_int32),
        ("object_name", ctypes.c_char_p),
        ("node_tag_table_name", ctypes.c_char_p),
        ("shared_subexpression_index_name", ctypes.c_char_p),
        ("ir_version_name", ctypes.c_char_p),
    ]


class _SmokeSharedSubexpressionEntry(ctypes.Structure):
    _fields_ = [
        ("expr", ctypes.c_void_p),
        ("structural_hash", ctypes.c_uint32),
        ("occurrence_count", ctypes.c_uint32),
        ("subtree_node_count", ctypes.c_uint32),
        ("first_postorder_index", ctypes.c_uint32),
    ]


class _SmokeSharedSubexpressionIndex(ctypes.Structure):
    _fields_ = [
        ("entries", ctypes.POINTER(_SmokeSharedSubexpressionEntry)),
        ("bucket_to_entry", ctypes.POINTER(ctypes.c_int32)),
        ("entry_count", ctypes.c_uint32),
        ("entry_capacity", ctypes.c_uint32),
        ("bucket_capacity", ctypes.c_uint32),
        ("shared_entry_count", ctypes.c_uint32),
        ("total_occurrences", ctypes.c_uint32),
        ("max_probe_distance", ctypes.c_uint32),
        ("status", ctypes.c_int32),
    ]


class _SmokeAcceptanceGate(ctypes.Structure):
    _fields_ = [
        ("gate_name", ctypes.c_char_p),
        ("functionality_floor", ctypes.c_double),
        ("stability_floor", ctypes.c_double),
        ("performance_floor", ctypes.c_double),
        ("long_regression_window", ctypes.c_uint32),
        ("requires_engineer_workflow", ctypes.c_uint32),
        ("requires_researcher_workflow", ctypes.c_uint32),
    ]


class _SmokeAcceptanceReport(ctypes.Structure):
    _fields_ = [
        ("functionality_score", ctypes.c_double),
        ("stability_score", ctypes.c_double),
        ("performance_score", ctypes.c_double),
        ("functionality_pass", ctypes.c_uint32),
        ("stability_pass", ctypes.c_uint32),
        ("performance_pass", ctypes.c_uint32),
        ("status", ctypes.c_int32),
    ]


class _SmokeResultObjectPackage(ctypes.Structure):
    _fields_ = [
        ("package_kind", ctypes.c_int32),
        ("package_name", ctypes.c_char_p),
        ("asset_path", ctypes.c_char_p),
        ("frozen_objects", ctypes.POINTER(ctypes.c_char_p)),
        ("frozen_object_count", ctypes.c_uint32),
        ("expression_text", ctypes.c_char_p),
        ("normalized_expression_text", ctypes.c_char_p),
        ("expression_object", _SmokeExpressionObject),
        ("node_tag_table", ctypes.c_void_p),
        ("node_tag_table_count", ctypes.c_uint32),
        ("shared_subexpression_index", _SmokeSharedSubexpressionIndex),
        ("ir_version_descriptor", ctypes.c_void_p),
        ("asset_package", ctypes.c_void_p),
        ("formal_asset_pack", ctypes.c_void_p),
        ("workspace_targets", ctypes.POINTER(ctypes.c_char_p)),
        ("workspace_target_count", ctypes.c_uint32),
        ("status", ctypes.c_int32),
    ]


class _SmokeWorkspaceEntry(ctypes.Structure):
    _fields_ = [
        ("expression_object", _SmokeExpressionObject),
        ("node_tag_table", ctypes.c_void_p),
        ("node_tag_table_count", ctypes.c_uint32),
        ("shared_subexpression_index", _SmokeSharedSubexpressionIndex),
        ("ir_version_descriptor", ctypes.c_void_p),
        ("frozen_objects", ctypes.POINTER(ctypes.c_char_p)),
        ("frozen_object_count", ctypes.c_uint32),
        ("acceptance_gate", _SmokeAcceptanceGate),
        ("acceptance_report", _SmokeAcceptanceReport),
        ("acceptance_sample", ctypes.c_void_p),
        ("acceptance_sample_name", ctypes.c_char_p),
        ("workflow_contract", ctypes.c_void_p),
        ("primary_asset_package", ctypes.c_void_p),
        ("primary_formal_asset_pack", ctypes.c_void_p),
        ("foundation_packet", ctypes.c_void_p),
        ("desktop_shell_entry", ctypes.c_char_p),
        ("scheduler_entry", ctypes.c_char_p),
        ("project_space_entry", ctypes.c_char_p),
        ("workspace_targets", ctypes.POINTER(ctypes.c_char_p)),
        ("workspace_target_count", ctypes.c_uint32),
        ("status", ctypes.c_int32),
    ]


_FOUNDATION_SMOKE_VALID_EXPR = b"((x + 1)^2) + ((x + 1)^2)"
_FOUNDATION_SMOKE_INVALID_EXPR = b"Undefined"
_FOUNDATION_SMOKE_MODELING_WORKFLOW = 0
_FOUNDATION_SMOKE_RESULT_OBJECT_PACKAGE = 0
_FOUNDATION_REQUIRED_STATUS_DESCRIPTORS = (
    ("ok", "HALA_SYMBOLIC_STATUS_OK", "info"),
    ("null_pointer", "HALA_RUNTIME_NULL_PTR", "error"),
    ("invalid_argument", "HALA_RUNTIME_INVALID_ARGUMENT", "error"),
    ("allocation_failed", "HALA_RUNTIME_ALLOCATION_FAILED", "error"),
    ("null_tree", "HALA_SYMBOLIC_NULL_TREE", "error"),
    ("invalid_tree", "HALA_SYMBOLIC_INVALID_TREE", "error"),
    ("index_build_failed", "HALA_SYMBOLIC_INDEX_BUILD_FAILED", "error"),
    ("index_lookup_failed", "HALA_SYMBOLIC_INDEX_LOOKUP_FAILED", "error"),
    ("workflow_error", "HALA_SYMBOLIC_WORKFLOW_ERROR", "error"),
    ("asset_package_error", "HALA_SYMBOLIC_ASSET_PACKAGE_ERROR", "error"),
    ("acceptance_sample_error", "HALA_SYMBOLIC_ACCEPTANCE_SAMPLE_ERROR", "error"),
)


class _SmokeStatusDescriptor(ctypes.Structure):
    _fields_ = [
        ("status_code", ctypes.c_int32),
        ("status_name", ctypes.c_char_p),
        ("diagnostic_tag", ctypes.c_char_p),
        ("severity_name", ctypes.c_char_p),
        ("default_message", ctypes.c_char_p),
    ]


def _decode_c_string(value: Any) -> str:
    if not value:
        return ""
    if isinstance(value, bytes):
        return value.decode("utf-8", errors="replace")
    return str(value)


def _foundation_status_catalog_smoke(lib: Any) -> Tuple[bool, str]:
    lib.hala_symbolic_status_descriptor_count.restype = ctypes.c_int32
    lib.hala_symbolic_status_descriptor_count.argtypes = []
    lib.hala_symbolic_status_descriptor_get.restype = ctypes.POINTER(
        _SmokeStatusDescriptor
    )
    lib.hala_symbolic_status_descriptor_get.argtypes = [ctypes.c_int32]
    lib.hala_symbolic_status_descriptor_find.restype = ctypes.POINTER(
        _SmokeStatusDescriptor
    )
    lib.hala_symbolic_status_descriptor_find.argtypes = [ctypes.c_int32]
    lib.hala_symbolic_status_name.restype = ctypes.c_char_p
    lib.hala_symbolic_status_name.argtypes = [ctypes.c_int32]
    lib.hala_symbolic_status_diagnostic_tag.restype = ctypes.c_char_p
    lib.hala_symbolic_status_diagnostic_tag.argtypes = [ctypes.c_int32]
    lib.hala_symbolic_status_message.restype = ctypes.c_char_p
    lib.hala_symbolic_status_message.argtypes = [ctypes.c_int32]

    count = int(lib.hala_symbolic_status_descriptor_count())
    required_count = len(_FOUNDATION_REQUIRED_STATUS_DESCRIPTORS)
    if count < required_count:
        return (
            False,
            "status_catalog_count_mismatch: "
            f"count={count} required_count={required_count}",
        )

    descriptors = {}
    seen_codes = set()
    for index in range(count):
        pointer = lib.hala_symbolic_status_descriptor_get(index)
        if not pointer:
            return False, f"status_catalog_null_descriptor: index={index}"
        descriptor = pointer.contents
        status_code = int(descriptor.status_code)
        status_name = _decode_c_string(descriptor.status_name)
        diagnostic_tag = _decode_c_string(descriptor.diagnostic_tag)
        severity_name = _decode_c_string(descriptor.severity_name)
        default_message = _decode_c_string(descriptor.default_message)

        if status_code in seen_codes:
            return (
                False,
                "status_catalog_duplicate_code: "
                f"status_code={status_code} status_name={status_name}",
            )
        seen_codes.add(status_code)

        if not all((status_name, diagnostic_tag, severity_name, default_message)):
            return (
                False,
                "status_catalog_empty_field: "
                f"index={index} status_name={status_name!r} "
                f"diagnostic_tag={diagnostic_tag!r} "
                f"severity_name={severity_name!r}",
            )

        descriptors[status_name] = (
            status_code,
            diagnostic_tag,
            severity_name,
            default_message,
        )

    missing = tuple(
        status_name
        for status_name, _diagnostic_tag, _severity_name in (
            _FOUNDATION_REQUIRED_STATUS_DESCRIPTORS
        )
        if status_name not in descriptors
    )
    if missing:
        return (
            False,
            "status_catalog_missing_descriptors: "
            f"status_names={','.join(missing)}",
        )

    mismatches = []
    for status_name, expected_tag, expected_severity in (
        _FOUNDATION_REQUIRED_STATUS_DESCRIPTORS
    ):
        status_code, diagnostic_tag, severity_name, _message = descriptors[status_name]
        if diagnostic_tag != expected_tag or severity_name != expected_severity:
            mismatches.append(
                f"{status_name}:{diagnostic_tag}/{severity_name}"
                f" expected={expected_tag}/{expected_severity}"
            )

        native_name = _decode_c_string(lib.hala_symbolic_status_name(status_code))
        native_tag = _decode_c_string(
            lib.hala_symbolic_status_diagnostic_tag(status_code)
        )
        native_message = _decode_c_string(lib.hala_symbolic_status_message(status_code))
        found_pointer = lib.hala_symbolic_status_descriptor_find(status_code)
        if not found_pointer:
            mismatches.append(f"{status_name}:find returned null")
            continue
        found_descriptor = found_pointer.contents
        found_name = _decode_c_string(found_descriptor.status_name)
        found_tag = _decode_c_string(found_descriptor.diagnostic_tag)

        if (
            native_name != status_name
            or native_tag != expected_tag
            or found_name != status_name
            or found_tag != expected_tag
            or not native_message
        ):
            mismatches.append(
                f"{status_name}:helpers name={native_name!r} "
                f"tag={native_tag!r} find_name={found_name!r} "
                f"find_tag={found_tag!r} message_present={bool(native_message)}"
            )

    if mismatches:
        return (
            False,
            "status_catalog_descriptor_mismatch: "
            f"mismatches={'; '.join(mismatches)}",
        )

    return True, "ok"


def _symbolic_library_names() -> Tuple[str, ...]:
    if sys.platform == "win32":
        return ("libhala_symbolic.dll", "hala_symbolic.dll")
    if sys.platform == "darwin":
        return ("libhala_symbolic.dylib",)
    return ("libhala_symbolic.so",)


def _project_root() -> Path:
    return Path(__file__).resolve().parent.parents[2]


def _generic_library_path(lib: Any) -> Optional[str]:
    candidates = [getattr(item, "_name", None) for item in getattr(lib, "_libraries", ())]
    if not candidates:
        candidates = [getattr(lib, "_name", None)]
    candidates = [str(candidate) for candidate in candidates if candidate]
    if not candidates:
        return None
    return " | ".join(candidates)


def _candidate_symbolic_libraries() -> Tuple[Path, ...]:
    here = Path(__file__).resolve().parent
    root = _project_root()
    names = _symbolic_library_names()
    candidates = []
    seen = set()

    env_path = os.environ.get("HALA_SYMBOLIC_LIB_PATH")
    if env_path:
        env_candidate = Path(env_path)
        if env_candidate.suffix:
            path_candidates = (env_candidate,)
        else:
            path_candidates = tuple(env_candidate / name for name in names)
        for candidate in path_candidates:
            key = str(candidate.resolve()) if candidate.exists() else str(candidate)
            if key not in seen:
                seen.add(key)
                candidates.append(candidate)

    # Prefer freshly built development artifacts before falling back to the
    # checked-in package copy under src/.
    search_dirs = (
        root / "build",
        root / "build" / "Release",
        root / "build" / "Debug",
        root / "build" / "symbolic",
        here / "native",
        here,
        root / "src" / "hala" / "symbolic",
        # Keep the checked-in C-side copy as a fallback only. The build script
        # emits the package-local DLL under src/ and mirrors that artifact here.
        root / "csrc" / "symbolic",
    )
    for directory in search_dirs:
        for name in names:
            candidate = directory / name
            key = str(candidate)
            if key in seen:
                continue
            seen.add(key)
            candidates.append(candidate)

    return tuple(candidates)


def _register_dll_directory(directory: Path) -> None:
    if os.name != "nt" or not hasattr(os, "add_dll_directory"):
        return
    try:
        handle = os.add_dll_directory(str(directory))
    except (FileNotFoundError, OSError):
        return
    _DLL_DIRECTORIES.append(handle)


@lru_cache(maxsize=1)
def _load_dedicated_library() -> Optional[_LoadedLibrary]:
    for candidate in _candidate_symbolic_libraries():
        if not candidate.exists():
            continue
        _register_dll_directory(candidate.parent)
        try:
            return _LoadedLibrary(ctypes.CDLL(str(candidate)), str(candidate))
        except OSError:
            continue
    return None


@lru_cache(maxsize=1)
def _load_generic_library() -> Optional[_LoadedLibrary]:
    try:
        from hala._c_bridge import _get_lib

        lib = _get_lib()
    except Exception:
        return None

    if lib is None:
        return None
    return _LoadedLibrary(lib, _generic_library_path(lib) or "hala._c_bridge")


def _missing_exports(lib: Any, export_names: Tuple[str, ...]) -> Tuple[str, ...]:
    return tuple(name for name in export_names if not hasattr(lib, name))


def _foundation_contract_smoke(lib: Any) -> Tuple[bool, str]:
    try:
        lib.hala_sym_context_create.restype = ctypes.c_void_p
        lib.hala_sym_context_destroy.restype = None
        lib.hala_sym_context_destroy.argtypes = [ctypes.c_void_p]
        lib.hala_sym_parse.restype = _SmokeParseResult
        lib.hala_sym_parse.argtypes = [ctypes.c_void_p, ctypes.c_char_p]
        lib.hala_sym_parse_result_free.restype = None
        lib.hala_sym_parse_result_free.argtypes = [
            ctypes.c_void_p,
            ctypes.POINTER(_SmokeParseResult),
        ]
        lib.hala_symbolic_expression_object_init.restype = ctypes.c_int32
        lib.hala_symbolic_expression_object_init.argtypes = [
            ctypes.POINTER(_SmokeExpressionObject),
            ctypes.c_void_p,
        ]
        lib.hala_symbolic_shared_subexpression_index_build.restype = ctypes.c_int32
        lib.hala_symbolic_shared_subexpression_index_build.argtypes = [
            ctypes.POINTER(_SmokeSharedSubexpressionIndex),
            ctypes.c_void_p,
        ]
        lib.hala_symbolic_shared_subexpression_index_destroy.restype = None
        lib.hala_symbolic_shared_subexpression_index_destroy.argtypes = [
            ctypes.POINTER(_SmokeSharedSubexpressionIndex),
        ]
        lib.hala_symbolic_result_object_package_build.restype = ctypes.c_int32
        lib.hala_symbolic_result_object_package_build.argtypes = [
            ctypes.POINTER(_SmokeResultObjectPackage),
            ctypes.c_void_p,
            ctypes.c_char_p,
        ]
        lib.hala_symbolic_result_object_package_destroy.restype = None
        lib.hala_symbolic_result_object_package_destroy.argtypes = [
            ctypes.POINTER(_SmokeResultObjectPackage),
        ]
        lib.hala_symbolic_workspace_entry_build.restype = ctypes.c_int32
        lib.hala_symbolic_workspace_entry_build.argtypes = [
            ctypes.POINTER(_SmokeWorkspaceEntry),
            ctypes.c_void_p,
            ctypes.c_int32,
            ctypes.c_int32,
        ]
        lib.hala_symbolic_workspace_entry_destroy.restype = None
        lib.hala_symbolic_workspace_entry_destroy.argtypes = [
            ctypes.POINTER(_SmokeWorkspaceEntry),
        ]
        lib.hala_symbolic_foundation_packet_get.restype = ctypes.c_void_p

        status_ready, status_diagnostic = _foundation_status_catalog_smoke(lib)
        if not status_ready:
            return False, status_diagnostic

        ctx = lib.hala_sym_context_create()
        if not ctx:
            return False, "context_create_failed"

        valid_parse_result = _SmokeParseResult()
        invalid_parse_result = _SmokeParseResult()
        result_object_package = _SmokeResultObjectPackage()
        workspace_entry = _SmokeWorkspaceEntry()
        shared_index = _SmokeSharedSubexpressionIndex()
        should_free_valid_parse_result = False
        should_free_invalid_parse_result = False
        try:
            valid_parse_result = lib.hala_sym_parse(ctx, _FOUNDATION_SMOKE_VALID_EXPR)
            should_free_valid_parse_result = True
            if not valid_parse_result.expr or int(valid_parse_result.error_count) != 0:
                return (
                    False,
                    "carrier_success_path_parse_failed: "
                    f"expr={bool(valid_parse_result.expr)} "
                    f"error_count={int(valid_parse_result.error_count)}",
                )

            foundation_packet = lib.hala_symbolic_foundation_packet_get()
            result_object_status = int(
                lib.hala_symbolic_result_object_package_build(
                    ctypes.byref(result_object_package),
                    valid_parse_result.expr,
                    _FOUNDATION_SMOKE_VALID_EXPR,
                )
            )
            workspace_status = int(
                lib.hala_symbolic_workspace_entry_build(
                    ctypes.byref(workspace_entry),
                    valid_parse_result.expr,
                    _FOUNDATION_SMOKE_MODELING_WORKFLOW,
                    _FOUNDATION_SMOKE_RESULT_OBJECT_PACKAGE,
                )
            )

            carrier_ready = (
                bool(foundation_packet)
                and result_object_status == 0
                and int(result_object_package.status) == 0
                and int(result_object_package.expression_object.status) == 0
                and bool(result_object_package.node_tag_table)
                and int(result_object_package.node_tag_table_count) > 0
                and int(result_object_package.shared_subexpression_index.status) == 0
                and int(result_object_package.shared_subexpression_index.shared_entry_count) > 0
                and bool(result_object_package.ir_version_descriptor)
                and bool(result_object_package.asset_package)
                and bool(result_object_package.formal_asset_pack)
                and int(result_object_package.frozen_object_count) >= 4
                and int(result_object_package.workspace_target_count) >= 3
                and workspace_status == 0
                and int(workspace_entry.status) == 0
                and int(workspace_entry.expression_object.status) == 0
                and bool(workspace_entry.node_tag_table)
                and int(workspace_entry.node_tag_table_count) > 0
                and int(workspace_entry.shared_subexpression_index.status) == 0
                and int(workspace_entry.shared_subexpression_index.shared_entry_count) > 0
                and bool(workspace_entry.ir_version_descriptor)
                and int(workspace_entry.acceptance_report.status) == 0
                and bool(workspace_entry.workflow_contract)
                and bool(workspace_entry.primary_asset_package)
                and bool(workspace_entry.primary_formal_asset_pack)
                and bool(workspace_entry.foundation_packet)
                and int(workspace_entry.frozen_object_count) >= 4
                and int(workspace_entry.workspace_target_count) >= 3
            )
            if not carrier_ready:
                return (
                    False,
                    "carrier_success_path_mismatch: "
                    f"foundation_packet={bool(foundation_packet)} "
                    f"result_object_status={result_object_status} "
                    f"result_object_field_status={int(result_object_package.status)} "
                    f"result_object_expr_status={int(result_object_package.expression_object.status)} "
                    f"result_object_shared_status={int(result_object_package.shared_subexpression_index.status)} "
                    f"result_object_shared_count={int(result_object_package.shared_subexpression_index.shared_entry_count)} "
                    f"result_object_tag_table_count={int(result_object_package.node_tag_table_count)} "
                    f"result_object_frozen_count={int(result_object_package.frozen_object_count)} "
                    f"result_object_workspace_target_count={int(result_object_package.workspace_target_count)} "
                    f"workspace_status={workspace_status} "
                    f"workspace_field_status={int(workspace_entry.status)} "
                    f"workspace_expr_status={int(workspace_entry.expression_object.status)} "
                    f"workspace_shared_status={int(workspace_entry.shared_subexpression_index.status)} "
                    f"workspace_shared_count={int(workspace_entry.shared_subexpression_index.shared_entry_count)} "
                    f"workspace_acceptance_status={int(workspace_entry.acceptance_report.status)} "
                    f"workspace_tag_table_count={int(workspace_entry.node_tag_table_count)} "
                    f"workspace_frozen_count={int(workspace_entry.frozen_object_count)} "
                    f"workspace_target_count={int(workspace_entry.workspace_target_count)} "
                    f"workspace_has_contract={bool(workspace_entry.workflow_contract)} "
                    f"workspace_has_primary_asset={bool(workspace_entry.primary_asset_package)} "
                    f"workspace_has_formal_pack={bool(workspace_entry.primary_formal_asset_pack)} "
                    f"workspace_has_foundation_packet={bool(workspace_entry.foundation_packet)}",
                )

            invalid_parse_result = lib.hala_sym_parse(ctx, _FOUNDATION_SMOKE_INVALID_EXPR)
            should_free_invalid_parse_result = True
            if not invalid_parse_result.expr or int(invalid_parse_result.error_count) != 0:
                return (
                    False,
                    "undefined_parse_failed: "
                    f"expr={bool(invalid_parse_result.expr)} "
                    f"error_count={int(invalid_parse_result.error_count)}",
                )

            expression_object = _SmokeExpressionObject()
            object_status = int(
                lib.hala_symbolic_expression_object_init(
                    ctypes.byref(expression_object),
                    invalid_parse_result.expr,
                )
            )
            index_status = int(
                lib.hala_symbolic_shared_subexpression_index_build(
                    ctypes.byref(shared_index),
                    invalid_parse_result.expr,
                )
            )
            invalid_ready = (
                object_status != 0
                and int(expression_object.status) != 0
                and int(expression_object.undefined_node_count) == 1
                and index_status != 0
                and int(shared_index.status) != 0
            )
            if invalid_ready:
                return True, "ok"
            return (
                False,
                "undefined_contract_mismatch: "
                f"object_status={object_status} "
                f"object_field_status={int(expression_object.status)} "
                f"undefined_node_count={int(expression_object.undefined_node_count)} "
                f"index_status={index_status} "
                f"index_field_status={int(shared_index.status)}",
            )
        finally:
            lib.hala_symbolic_workspace_entry_destroy(
                ctypes.byref(workspace_entry)
            )
            lib.hala_symbolic_result_object_package_destroy(
                ctypes.byref(result_object_package)
            )
            lib.hala_symbolic_shared_subexpression_index_destroy(
                ctypes.byref(shared_index)
            )
            if should_free_invalid_parse_result:
                lib.hala_sym_parse_result_free(ctx, ctypes.byref(invalid_parse_result))
            if should_free_valid_parse_result:
                lib.hala_sym_parse_result_free(ctx, ctypes.byref(valid_parse_result))
            lib.hala_sym_context_destroy(ctx)
    except AttributeError as exc:
        detail = exc.args[0] if exc.args else type(exc).__name__
        return False, f"export_configuration_failed: {detail}"
    except Exception as exc:
        return False, f"exception: {type(exc).__name__}"


def _foundation_contract_ready(lib: Any) -> bool:
    return _foundation_contract_smoke(lib)[0]


@lru_cache(maxsize=1)
def _assessed_libraries() -> Tuple[_LibraryAssessment, ...]:
    assessments = []
    seen_paths = set()
    for loader in (_load_dedicated_library, _load_generic_library):
        loaded = loader()
        if loaded is None:
            continue
        if loaded.path in seen_paths:
            continue
        seen_paths.add(loaded.path)
        missing_legacy = _missing_exports(loaded.lib, _LEGACY_EXPR_EXPORTS)
        missing_foundation = _missing_exports(loaded.lib, _FOUNDATION_EXPORTS)
        if missing_foundation:
            foundation_contract_ready = False
            foundation_contract_diagnostic = "missing_foundation_exports"
        else:
            foundation_contract_ready, foundation_contract_diagnostic = (
                _foundation_contract_smoke(loaded.lib)
            )
        assessments.append(
            _LibraryAssessment(
                lib=loaded.lib,
                path=loaded.path,
                missing_legacy=missing_legacy,
                missing_foundation=missing_foundation,
                foundation_contract_ready=foundation_contract_ready,
                foundation_contract_diagnostic=foundation_contract_diagnostic,
            )
        )
    return tuple(assessments)


def _select_assessment(require: str) -> Optional[_LibraryAssessment]:
    assessments = _assessed_libraries()
    if not assessments:
        return None

    if require == "legacy_expr":
        missing_attr = "missing_legacy"
    elif require == "foundation":
        missing_attr = "missing_foundation"
    else:
        raise ValueError(f"unknown symbolic native requirement: {require!r}")

    for assessment in assessments:
        if require == "foundation":
            if not assessment.missing_foundation and assessment.foundation_contract_ready:
                return assessment
            continue
        if not getattr(assessment, missing_attr):
            return assessment

    return min(
        assessments,
        key=lambda item: (
            0
            if require != "foundation" or item.foundation_contract_ready
            else 1,
            len(getattr(item, missing_attr)),
            0 if "hala_symbolic" in item.path.lower() else 1,
            item.path,
        ),
    )


@lru_cache(maxsize=1)
def symbolic_native_probe() -> SymbolicNativeProbe:
    assessments = _assessed_libraries()
    legacy_assessment = _select_assessment("legacy_expr")
    foundation_assessment = _select_assessment("foundation")

    if not assessments:
        return SymbolicNativeProbe(
            library_loaded=False,
            legacy_expr_ready=False,
            foundation_ready=False,
            missing_legacy_expr_exports=_LEGACY_EXPR_EXPORTS,
            missing_foundation_exports=_FOUNDATION_EXPORTS,
            foundation_contract_diagnostic="library_unavailable",
        )

    missing_legacy = (
        legacy_assessment.missing_legacy
        if legacy_assessment is not None
        else _LEGACY_EXPR_EXPORTS
    )
    missing_foundation = (
        foundation_assessment.missing_foundation
        if foundation_assessment is not None
        else _FOUNDATION_EXPORTS
    )
    return SymbolicNativeProbe(
        library_loaded=True,
        legacy_expr_ready=not missing_legacy,
        foundation_ready=(
            not missing_foundation
            and foundation_assessment is not None
            and foundation_assessment.foundation_contract_ready
        ),
        missing_legacy_expr_exports=missing_legacy,
        missing_foundation_exports=missing_foundation,
        legacy_library_path=legacy_assessment.path if legacy_assessment is not None else None,
        foundation_library_path=(
            foundation_assessment.path if foundation_assessment is not None else None
        ),
        foundation_contract_diagnostic=(
            foundation_assessment.foundation_contract_diagnostic
            if foundation_assessment is not None
            else "library_unavailable"
        ),
    )


def symbolic_native_available(*, require: str = "legacy_expr") -> bool:
    probe = symbolic_native_probe()
    if require == "legacy_expr":
        return probe.legacy_expr_ready
    if require == "foundation":
        return probe.foundation_ready
    raise ValueError(f"unknown symbolic native requirement: {require!r}")


def symbolic_native_library(*, require: str = "legacy_expr"):
    assessment = _select_assessment(require)
    if assessment is None:
        return None
    missing = assessment.missing_legacy if require == "legacy_expr" else assessment.missing_foundation
    if missing:
        return None
    if require == "foundation" and not assessment.foundation_contract_ready:
        return None
    return assessment.lib


__all__ = [
    "SymbolicNativeProbe",
    "symbolic_native_available",
    "symbolic_native_library",
    "symbolic_native_probe",
]
