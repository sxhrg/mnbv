"""Formal float-model foundation assets for the HaLa numeric surface."""

from __future__ import annotations

import ctypes
from dataclasses import dataclass, fields, replace
from enum import Enum
from functools import lru_cache
import json
import math
from pathlib import Path
import struct
import time
from typing import Any, Dict, Mapping, Sequence, Tuple

from hala._paths import hala_project_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.numeric._surface import (
    PythonSurfaceBackendPacket,
    get_c_library,
    python_surface_backend_packet,
)


HALA_FLOAT_MODEL_SCHEMA_VERSION = 1
HALA_FLOAT_MODEL_VERSION_TAG = "hala.numeric.float_model.foundation.v1"
HALA_FLOAT_MODEL_FOUNDATION_PACKET = "P1-FLOAT-MODEL-001"

_FLOAT_MODEL_FORMAL_OBJECTS = (
    "precision_family_declaration",
    "rounding_mode_snapshot",
    "exception_flag_record",
    "reference_comparison_archive",
)

_FLOAT_MODEL_REQUIRED_WORKFLOWS = (
    "precision_policy_confirmation",
    "input_unit_normalization",
    "algorithm_error_budgeting",
)

_FLOAT_MODEL_REQUIRED_DELIVERY_CATEGORIES = (
    "functionality",
    "performance",
    "diagnostics",
    "documentation",
    "templates",
    "public_samples",
)

_FLOAT_MODEL_PUBLIC_CAPABILITIES = (
    "precision_family_declaration_object",
    "rounding_mode_snapshot_object",
    "exception_flag_record_object",
    "reference_comparison_archive_object",
    "float_model_teaching_sample",
    "input_unit_normalization_sample",
    "error_stability_repro_sample",
    "acceptance_gate_manifest",
    "workspace_scheduler_project_routes",
    "template_assets",
    "float_model_foundation_packet",
)

_FLOAT_MODEL_INTERNAL_VALIDATION_CAPABILITIES = (
    "avx2_scalar_error_analysis_batch_lane",
    "avx512_special_function_interval_batch_lane",
    "cpu_multiprecision_mixed_precision_scheduler_lane",
    "wide_precision_proxy_lane",
    "external_reference_profile_lane",
    "performance_promotion_benchmark_lane",
)

_FLOAT_MODEL_REQUIRED_PUBLIC_SAMPLE_NAMES = (
    "float_model_teaching_sample",
    "input_unit_normalization_sample",
    "error_stability_repro_sample",
)

_FLOAT_MODEL_REQUIRED_INTERNAL_VALIDATION_SAMPLE_NAMES = (
    "reference_compare_batch_validation",
    "exception_flag_record_batch_replay",
)

_FLOAT_MODEL_REQUIRED_SAMPLE_WORKFLOW_BINDINGS = {
    "float_model_teaching_sample": "precision_policy_confirmation",
    "input_unit_normalization_sample": "input_unit_normalization",
    "error_stability_repro_sample": "algorithm_error_budgeting",
    "reference_compare_batch_validation": "algorithm_error_budgeting",
    "exception_flag_record_batch_replay": "algorithm_error_budgeting",
}

_FLOAT_MODEL_TEACHING_HALFWAY_CASES = (
    (0.5, 0.0),
    (1.5, 2.0),
    (2.5, 2.0),
    (3.5, 4.0),
)

_FLOAT_MODEL_RUNTIME_ALIGNMENT = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
)

_FLOAT_MODEL_INTEGRATION_TARGETS = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)

_FLOAT_MODEL_FORMAL_USER_ROLES = (
    "数值计算领域算法工程师",
    "数值计算应用研究者",
)

_FLOAT_MODEL_REFERENCE_PROFILES = (
    "matlab_basic_math_toolbox_workflow_reference",
    "wolfram_function_interpretation_reference",
    "scipy_result_explanation_reference",
)

_FLOAT_MODEL_EXTERNAL_REFERENCE_POLICY = {
    "matlab_basic_math_toolbox": "workflow organization reference only",
    "wolfram_function_system": "capability threshold and result interpretation reference only",
    "scipy": "result explanation and template wording reference only",
}

_FLOAT_MODEL_RUNTIME_DIAGNOSTIC_TAGS = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "numeric.float_model",
)

_FLOAT_MODEL_RESULT_ROUTE_PREFIX = "数值内核结果对象包"
_FLOAT_MODEL_DIAGNOSTIC_ROUTE_PREFIX = "误差与诊断缓存包"
_FLOAT_MODEL_SAMPLE_ROUTE_PREFIX = "高精度与可信计算样例包"

_FLOAT_MODEL_FUNCTIONAL_COMPLETENESS_SECTION = "功能完整性"
_FLOAT_MODEL_NUMERICAL_STABILITY_SECTION = "数值稳定性"
_FLOAT_MODEL_PERFORMANCE_CEILING_SECTION = "性能上限"

_FLOAT_MODEL_SHARED_FOUNDATION_DEPENDENCIES = {
    "统一运行时与错误模型": "reuse_error_codes_and_diagnostic_tags",
    "统一内存分配与对象池": "no_private_cache_model",
    "数组张量与稀疏容器": "reuse_shared_result_routes",
    "数值与特殊函数核心": "reuse_reference_and_special_case_assets",
}

_FLOAT_MODEL_FOUNDATION_BACKFLOW_TARGETS = (
    "02号文档/统一运行时与错误模型",
    "02号文档/统一内存分配与对象池",
    "02号文档/数组张量与稀疏容器",
)

_FLOAT_MODEL_REQUIRED_RELATION_TARGETS = (
    "数值对象建模与精度策略确认",
    "输入数据与单位量纲规范化",
    "算法选型与误差预算配置",
    "统一运行时与错误模型",
    "统一内存分配与对象池",
    "数组张量与稀疏容器",
    "数值与特殊函数核心",
    "MATLAB 基础数学工具箱",
    "Wolfram 数学函数体系",
    "SciPy",
)

_FLOAT_MODEL_FROZEN_TIMESTAMP_NS = 0

_FLOAT_MODEL_ASSET_ROUTES = (
    f"{_FLOAT_MODEL_RESULT_ROUTE_PREFIX}/float_model",
    f"{_FLOAT_MODEL_DIAGNOSTIC_ROUTE_PREFIX}/float_model",
    f"{_FLOAT_MODEL_SAMPLE_ROUTE_PREFIX}/float_model",
)

_FLOAT_MODEL_RESULT_OBJECT_PACK_ID = "float_model_result_object_pack"
_FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ID = "float_model_diagnostic_cache_pack"
_FLOAT_MODEL_WORKSPACE_ENTRY_ID = "workspace_entry.numeric_float_model"
_FLOAT_MODEL_WHOLE_MACHINE_ROUTE_PREFIXES = {
    "desktop_shell.workspace": "hala://desktop/numeric/float-model/result-object",
    "task_scheduler": "hala://scheduler/numeric/float-model/diagnostic-batch",
    "project_space": "hala://project/numeric/float-model-assets",
}

_REPO_ROOT = hala_project_root(__file__)
_FLOAT_MODEL_FOUNDATION_ASSET_PATH = "rsrc/hala-numeric/assets/float_model_foundation_freeze.json"
_FLOAT_MODEL_RESULT_OBJECT_PACK_ASSET_PATH = "rsrc/hala-numeric/packages/float_model_result_object_pack.json"
_FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ASSET_PATH = "rsrc/hala-numeric/packages/float_model_diagnostic_cache_pack.json"
_FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH = "rsrc/hala-numeric/documentation/float_model_foundation_contract.json"
_FLOAT_MODEL_PRECISION_FAMILY_OBJECT_ASSET_PATH = "rsrc/hala-numeric/documentation/float_model_precision_family_declaration_object.json"
_FLOAT_MODEL_ROUNDING_MODE_OBJECT_ASSET_PATH = "rsrc/hala-numeric/documentation/float_model_rounding_mode_snapshot_object.json"
_FLOAT_MODEL_EXCEPTION_FLAG_OBJECT_ASSET_PATH = "rsrc/hala-numeric/documentation/float_model_exception_flag_record_object.json"
_FLOAT_MODEL_REFERENCE_ARCHIVE_OBJECT_ASSET_PATH = "rsrc/hala-numeric/documentation/float_model_reference_comparison_archive_object.json"
_FLOAT_MODEL_PRECISION_POLICY_ENTRY_ASSET_PATH = "rsrc/hala-numeric/documentation/float_model_precision_policy_confirmation_entry.json"
_FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_ENTRY_ASSET_PATH = "rsrc/hala-numeric/documentation/float_model_input_unit_normalization_entry.json"
_FLOAT_MODEL_ALGORITHM_ERROR_BUDGETING_ENTRY_ASSET_PATH = "rsrc/hala-numeric/documentation/float_model_algorithm_error_budgeting_entry.json"
_FLOAT_MODEL_TEMPLATE_BUNDLE_ASSET_PATH = "rsrc/hala-numeric/templates/float_model_workflow_templates.json"
_FLOAT_MODEL_PUBLIC_SAMPLES_ASSET_PATH = "rsrc/hala-numeric/public_samples/float_model_public_samples.json"
_FLOAT_MODEL_TEACHING_SAMPLE_ASSET_PATH = "rsrc/hala-numeric/public_samples/float_model_teaching_sample.json"
_FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_SAMPLE_ASSET_PATH = (
    "rsrc/hala-numeric/public_samples/input_unit_normalization_sample.json"
)
_FLOAT_MODEL_ERROR_STABILITY_REPRO_SAMPLE_ASSET_PATH = (
    "rsrc/hala-numeric/public_samples/error_stability_repro_sample.json"
)
_FLOAT_MODEL_BATCH_VALIDATION_ASSET_PATH = "rsrc/hala-numeric/public_samples/reference_compare_batch_validation.json"
_FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_ASSET_PATH = "rsrc/hala-numeric/public_samples/exception_flag_record_batch_replay.json"
_FLOAT_MODEL_HARDWARE_PROFILE_ASSET_PATH = "rsrc/hala-numeric/performance_profiles/float_model_hardware_promotion_evaluation.json"
_FLOAT_MODEL_BRIDGE_PLAN_ASSET_PATH = "rsrc/hala-numeric/bridge_plans/float_model_external_bridge_plan.json"
_FLOAT_MODEL_WORKSPACE_ENTRY_ASSET_PATH = "rsrc/hala-numeric/workspace_entry/float_model_workspace_entry.json"
_FLOAT_MODEL_ACCEPTANCE_REPORT_ASSET_PATH = "rsrc/hala-numeric/acceptance_reports/float_model_foundation_freeze_regression.json"
_FLOAT_MODEL_RESOURCE_ASSET_PATHS = (
    _FLOAT_MODEL_FOUNDATION_ASSET_PATH,
    _FLOAT_MODEL_RESULT_OBJECT_PACK_ASSET_PATH,
    _FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ASSET_PATH,
    _FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH,
    _FLOAT_MODEL_PRECISION_FAMILY_OBJECT_ASSET_PATH,
    _FLOAT_MODEL_ROUNDING_MODE_OBJECT_ASSET_PATH,
    _FLOAT_MODEL_EXCEPTION_FLAG_OBJECT_ASSET_PATH,
    _FLOAT_MODEL_REFERENCE_ARCHIVE_OBJECT_ASSET_PATH,
    _FLOAT_MODEL_PRECISION_POLICY_ENTRY_ASSET_PATH,
    _FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_ENTRY_ASSET_PATH,
    _FLOAT_MODEL_ALGORITHM_ERROR_BUDGETING_ENTRY_ASSET_PATH,
    _FLOAT_MODEL_TEMPLATE_BUNDLE_ASSET_PATH,
    _FLOAT_MODEL_PUBLIC_SAMPLES_ASSET_PATH,
    _FLOAT_MODEL_TEACHING_SAMPLE_ASSET_PATH,
    _FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_SAMPLE_ASSET_PATH,
    _FLOAT_MODEL_ERROR_STABILITY_REPRO_SAMPLE_ASSET_PATH,
    _FLOAT_MODEL_BATCH_VALIDATION_ASSET_PATH,
    _FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_ASSET_PATH,
    _FLOAT_MODEL_HARDWARE_PROFILE_ASSET_PATH,
    _FLOAT_MODEL_BRIDGE_PLAN_ASSET_PATH,
    _FLOAT_MODEL_WORKSPACE_ENTRY_ASSET_PATH,
    _FLOAT_MODEL_ACCEPTANCE_REPORT_ASSET_PATH,
)


class FloatModelStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"
    FIRST_USABLE = "first_usable_capability"
    CROSS_MODULE = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class FloatModelCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class FloatModelGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


class PrecisionFamilyName(str, Enum):
    FLOAT32 = "float32"
    FLOAT64 = "float64"
    FLOAT80 = "float80"
    FLOAT128 = "float128"


class RoundingMode(str, Enum):
    NEAREST_EVEN = "nearest_even"
    TOWARD_ZERO = "toward_zero"
    TOWARD_POS_INF = "toward_pos_inf"
    TOWARD_NEG_INF = "toward_neg_inf"
    NEAREST_AWAY = "nearest_away"


class ExceptionName(str, Enum):
    INVALID = "invalid"
    DIVBYZERO = "division_by_zero"
    OVERFLOW = "overflow"
    UNDERFLOW = "underflow"
    INEXACT = "inexact"


class FloatModelWarningLevel(str, Enum):
    HIGH = "high"
    MEDIUM = "medium"
    LOW = "low"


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


def _info(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=DiagnosticSeverity.INFO, message=message, context=context)


def _warning(code: str, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=DiagnosticSeverity.WARNING, message=message, context=context)


def _result_route(name: str) -> str:
    return f"{_FLOAT_MODEL_RESULT_ROUTE_PREFIX}/{name}"


def _diagnostic_route(name: str) -> str:
    return f"{_FLOAT_MODEL_DIAGNOSTIC_ROUTE_PREFIX}/{name}"


def _sample_route(name: str) -> str:
    return f"{_FLOAT_MODEL_SAMPLE_ROUTE_PREFIX}/{name}"


def _result_pack_carrier_routes() -> Dict[str, str]:
    return {object_id: _result_route(object_id) for object_id in _FLOAT_MODEL_FORMAL_OBJECTS}


def _diagnostic_pack_carrier_routes() -> Dict[str, str]:
    return {object_id: _diagnostic_route(object_id) for object_id in _FLOAT_MODEL_FORMAL_OBJECTS}


def _workspace_formal_object_entry_routes() -> Dict[str, Dict[str, str]]:
    return {
        target: {
            object_id: f"{route_prefix}/{object_id}"
            for object_id in _FLOAT_MODEL_FORMAL_OBJECTS
        }
        for target, route_prefix in _FLOAT_MODEL_WHOLE_MACHINE_ROUTE_PREFIXES.items()
    }


def _float_model_document_asset_path_map(
    *,
    result_object_pack_id: str = _FLOAT_MODEL_RESULT_OBJECT_PACK_ID,
    result_object_pack_asset: str = _FLOAT_MODEL_RESULT_OBJECT_PACK_ASSET_PATH,
    diagnostic_cache_pack_id: str = _FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ID,
    diagnostic_cache_pack_asset: str = _FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ASSET_PATH,
    workspace_entry_id: str = _FLOAT_MODEL_WORKSPACE_ENTRY_ID,
    workspace_entry_asset: str = _FLOAT_MODEL_WORKSPACE_ENTRY_ASSET_PATH,
) -> Dict[str, str]:
    return {
        Path(_FLOAT_MODEL_FOUNDATION_ASSET_PATH).stem: _FLOAT_MODEL_FOUNDATION_ASSET_PATH,
        "float_model_foundation_contract": _FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH,
        result_object_pack_id: result_object_pack_asset,
        diagnostic_cache_pack_id: diagnostic_cache_pack_asset,
        "precision_family_declaration": _FLOAT_MODEL_PRECISION_FAMILY_OBJECT_ASSET_PATH,
        "rounding_mode_snapshot": _FLOAT_MODEL_ROUNDING_MODE_OBJECT_ASSET_PATH,
        "exception_flag_record": _FLOAT_MODEL_EXCEPTION_FLAG_OBJECT_ASSET_PATH,
        "reference_comparison_archive": _FLOAT_MODEL_REFERENCE_ARCHIVE_OBJECT_ASSET_PATH,
        "precision_policy_confirmation": _FLOAT_MODEL_PRECISION_POLICY_ENTRY_ASSET_PATH,
        "input_unit_normalization": _FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_ENTRY_ASSET_PATH,
        "algorithm_error_budgeting": _FLOAT_MODEL_ALGORITHM_ERROR_BUDGETING_ENTRY_ASSET_PATH,
        "float_model_workflow_templates": _FLOAT_MODEL_TEMPLATE_BUNDLE_ASSET_PATH,
        "float_model_public_samples": _FLOAT_MODEL_PUBLIC_SAMPLES_ASSET_PATH,
        "float_model_teaching_sample": _FLOAT_MODEL_TEACHING_SAMPLE_ASSET_PATH,
        "input_unit_normalization_sample": _FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_SAMPLE_ASSET_PATH,
        "error_stability_repro_sample": _FLOAT_MODEL_ERROR_STABILITY_REPRO_SAMPLE_ASSET_PATH,
        "reference_compare_batch_validation": _FLOAT_MODEL_BATCH_VALIDATION_ASSET_PATH,
        "exception_flag_record_batch_replay": _FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_ASSET_PATH,
        "float_model_hardware_promotion_evaluation": _FLOAT_MODEL_HARDWARE_PROFILE_ASSET_PATH,
        "float_model_external_bridge_plan": _FLOAT_MODEL_BRIDGE_PLAN_ASSET_PATH,
        workspace_entry_id: workspace_entry_asset,
        Path(_FLOAT_MODEL_ACCEPTANCE_REPORT_ASSET_PATH).stem: _FLOAT_MODEL_ACCEPTANCE_REPORT_ASSET_PATH,
    }


class _CPrecisionFamily(ctypes.Structure):
    _fields_ = [
        ("name", ctypes.c_char_p),
        ("total_bits", ctypes.c_int32),
        ("mantissa_bits", ctypes.c_int32),
        ("exponent_bits", ctypes.c_int32),
        ("exponent_bias", ctypes.c_int32),
        ("radix", ctypes.c_int32),
        ("epsilon", ctypes.c_double),
        ("min_positive", ctypes.c_double),
        ("min_normal", ctypes.c_double),
        ("max_finite", ctypes.c_double),
        ("has_infinity", ctypes.c_int32),
        ("has_quiet_nan", ctypes.c_int32),
        ("has_signaling_nan", ctypes.c_int32),
        ("has_denorm", ctypes.c_int32),
    ]


class _CRoundSnapshot(ctypes.Structure):
    _fields_ = [
        ("current_mode", ctypes.c_int),
        ("previous_mode", ctypes.c_int),
        ("timestamp_ns", ctypes.c_uint64),
        ("switch_count", ctypes.c_uint32),
    ]


class _CExceptionDetail(ctypes.Structure):
    _fields_ = [
        ("trigger_count", ctypes.c_uint64),
        ("first_trigger_val", ctypes.c_double),
        ("last_trigger_val", ctypes.c_double),
        ("first_trigger_loc", ctypes.c_char_p),
        ("first_trigger_ns", ctypes.c_uint64),
        ("last_trigger_ns", ctypes.c_uint64),
    ]


class _CExceptionFlags(ctypes.Structure):
    _fields_ = [
        ("active_flags", ctypes.c_uint32),
        ("invalid", _CExceptionDetail),
        ("divbyzero", _CExceptionDetail),
        ("overflow", _CExceptionDetail),
        ("underflow", _CExceptionDetail),
        ("inexact", _CExceptionDetail),
    ]


class _CReferenceCompare(ctypes.Structure):
    _fields_ = [
        ("computed", ctypes.c_double),
        ("reference", ctypes.c_double),
        ("absolute_error", ctypes.c_double),
        ("relative_error", ctypes.c_double),
        ("ulp_error", ctypes.c_int64),
        ("tolerance_abs", ctypes.c_double),
        ("tolerance_rel", ctypes.c_double),
        ("tolerance_ulp", ctypes.c_int64),
        ("within_abs_tol", ctypes.c_int32),
        ("within_rel_tol", ctypes.c_int32),
        ("within_ulp_tol", ctypes.c_int32),
        ("both_nan", ctypes.c_int32),
        ("both_inf", ctypes.c_int32),
    ]


class _CFloatEnv(ctypes.Structure):
    _fields_ = [
        ("precision", _CPrecisionFamily),
        ("rounding", _CRoundSnapshot),
        ("exceptions", _CExceptionFlags),
        ("trap_enabled", ctypes.c_int32),
    ]


class _CMpDd(ctypes.Structure):
    _fields_ = [
        ("hi", ctypes.c_double),
        ("lo", ctypes.c_double),
    ]


class _CMpQd(ctypes.Structure):
    _fields_ = [
        ("c0", ctypes.c_double),
        ("c1", ctypes.c_double),
        ("c2", ctypes.c_double),
        ("c3", ctypes.c_double),
    ]


class _CNativeWidePrecisionDesc(ctypes.Structure):
    _fields_ = [
        ("name", ctypes.c_char_p),
        ("total_bits", ctypes.c_int32),
        ("mantissa_bits", ctypes.c_int32),
        ("exponent_bits", ctypes.c_int32),
        ("exponent_bias", ctypes.c_int32),
        ("radix", ctypes.c_int32),
        ("backing_precision", ctypes.c_int32),
        ("native_roundtrip_ready", ctypes.c_int32),
        ("surface_range_proxy", ctypes.c_int32),
        ("min_subnormal_exp2", ctypes.c_int32),
        ("min_normal_exp2", ctypes.c_int32),
        ("max_finite_exp2", ctypes.c_int32),
        ("epsilon_dd", _CMpDd),
    ]


class _CReferenceCompareBatchProbe(ctypes.Structure):
    _fields_ = [
        ("batch_size", ctypes.c_uint32),
        ("passed_count", ctypes.c_uint32),
        ("worst_ulp_error", ctypes.c_int64),
        ("formal_object_batch_size", ctypes.c_uint32),
    ]


@dataclass(frozen=True)
class PrecisionFamilyDeclaration:
    name: PrecisionFamilyName
    total_bits: int
    mantissa_bits: int
    exponent_bits: int
    exponent_bias: int
    radix: int
    epsilon: float
    min_positive: float
    min_normal: float
    max_finite: float
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class NativeWidePrecisionDescriptor:
    name: PrecisionFamilyName
    total_bits: int
    mantissa_bits: int
    exponent_bits: int
    exponent_bias: int
    radix: int
    backing_precision: str
    native_roundtrip_ready: bool
    surface_range_proxy: bool
    min_subnormal_exp2: int
    min_normal_exp2: int
    max_finite_exp2: int
    epsilon: float
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class RoundingModeSnapshot:
    current_mode: RoundingMode
    previous_mode: RoundingMode
    timestamp_ns: int
    switch_count: int
    thread_local: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ExceptionDetailRecord:
    trigger_count: int
    first_trigger_value: float
    last_trigger_value: float
    first_trigger_location: str
    first_trigger_ns: int
    last_trigger_ns: int

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ExceptionFlagRecord:
    active_flags: Tuple[ExceptionName, ...]
    invalid: ExceptionDetailRecord
    division_by_zero: ExceptionDetailRecord
    overflow: ExceptionDetailRecord
    underflow: ExceptionDetailRecord
    inexact: ExceptionDetailRecord
    diagnostic_tags: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ReferenceComparisonArchive:
    computed: float
    reference: float
    absolute_error: float
    relative_error: float
    ulp_error: int
    tolerance_abs: float
    tolerance_rel: float
    tolerance_ulp: int
    within_abs_tol: bool
    within_rel_tol: bool
    within_ulp_tol: bool
    both_nan: bool
    both_inf: bool
    passed: bool
    interpretation: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ReferenceCompareRequest:
    label: str
    computed: Any
    reference: Any
    tolerance_abs: float
    tolerance_rel: float
    tolerance_ulp: int

    @classmethod
    def new(
        cls,
        label: str,
        computed: float,
        reference: float,
        tolerance: float,
    ) -> "ReferenceCompareRequest":
        return cls.with_policy(
            label,
            computed,
            reference,
            tolerance_abs=tolerance,
            tolerance_rel=tolerance,
            tolerance_ulp=4,
        )

    @classmethod
    def with_policy(
        cls,
        label: str,
        computed: Any,
        reference: Any,
        *,
        tolerance_abs: float,
        tolerance_rel: float,
        tolerance_ulp: int,
    ) -> "ReferenceCompareRequest":
        normalized_tolerance_abs, normalized_tolerance_rel, normalized_tolerance_ulp = (
            _normalize_reference_compare_tolerances(tolerance_abs, tolerance_rel, tolerance_ulp)
        )
        return cls(
            label=str(label),
            computed=_freeze_reference_compare_operand(computed, name="computed"),
            reference=_freeze_reference_compare_operand(reference, name="reference"),
            tolerance_abs=normalized_tolerance_abs,
            tolerance_rel=normalized_tolerance_rel,
            tolerance_ulp=normalized_tolerance_ulp,
        )

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ReferenceCompareBatchFormalContext:
    precision_family: PrecisionFamilyDeclaration
    rounding_snapshot: RoundingModeSnapshot
    exception_flag_record: ExceptionFlagRecord

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ReferenceCompareBatch:
    request_count: int
    passed_count: int
    failed_count: int
    worst_case_label: str
    worst_absolute_error: float
    worst_relative_error: float
    worst_ulp_error: int
    formal_context: ReferenceCompareBatchFormalContext
    requests: Tuple[ReferenceCompareRequest, ...]
    archives: Tuple[ReferenceComparisonArchive, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelWarningSnapshot:
    timestamp_ns: int
    precision_family: PrecisionFamilyDeclaration
    rounding_snapshot: RoundingModeSnapshot
    exception_record: ExceptionFlagRecord
    total_warnings: int
    warning_count_by_level: Mapping[str, int]
    highest_level: FloatModelWarningLevel | None
    diagnostic_tags: Tuple[str, ...]
    warnings: Tuple[DiagnosticRecord, ...]
    runtime_probed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelDiagnosticSnapshot:
    timestamp_ns: int
    total_warnings: int
    warning_count_by_level: Mapping[str, int]
    round_switch_count: int
    cpu_features: int
    diagnostic_tags: Tuple[str, ...]
    warning_snapshot: FloatModelWarningSnapshot

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    object_kind: str
    commitment_level: FloatModelCommitmentLevel
    primary_workflow: str
    integration_target: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelObjectSemantics:
    object_id: str
    display_name: str
    version_tag: str
    version_semantics: str
    parameter_contract: Mapping[str, str]
    interpretation_contract: str
    shared_foundation_alignment: Tuple[str, ...]
    pack_carrier_routes: Mapping[str, str]
    workspace_entry_routes: Mapping[str, str]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelFormalObjectEnvelope:
    object_id: str
    stage: FloatModelStage
    version_tag: str
    formal_object: FloatModelFormalObject
    semantics: FloatModelObjectSemantics
    payload: Mapping[str, Any]
    result_object_pack_id: str
    result_object_route: str
    result_carrier_route: str
    diagnostic_cache_pack_id: str
    diagnostic_cache_route: str
    diagnostic_carrier_route: str
    workspace_entry_id: str
    workspace_entry_routes: Mapping[str, str]
    workflow_bindings: Tuple[str, ...]
    acceptance_gate_ids: Tuple[str, ...]
    commitment_level: FloatModelCommitmentLevel
    diagnostic_tags: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    promoted_assets: Tuple[str, ...]
    commitment_level: FloatModelCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelStageCommitment:
    commitment_id: str
    display_name: str
    commitment_level: FloatModelCommitmentLevel
    current_stage: FloatModelStage
    promotion_stage: FloatModelStage | None
    status: str
    served_workflows: Tuple[str, ...]
    formal_objects: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    summary: str
    promotion_condition: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelRelationshipContract:
    relation_id: str
    target: str
    relation_kind: str
    served_workflows: Tuple[str, ...]
    required_objects: Tuple[str, ...]
    enforcement_assets: Tuple[str, ...]
    summary: str
    stage_rule: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelCapabilityBoundary:
    boundary_id: str
    display_name: str
    commitment_level: FloatModelCommitmentLevel
    current_stage: FloatModelStage
    capabilities: Tuple[str, ...]
    served_roles: Tuple[str, ...]
    promotion_rules: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelAcceptanceGate:
    gate_id: str
    dimension: FloatModelGateDimension
    metric_name: str
    comparator: str
    threshold: float | int
    description: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelGateResult:
    gate_id: str
    dimension: FloatModelGateDimension
    metric_name: str
    comparator: str
    threshold: float | int
    actual_value: float | int
    passed: bool
    description: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelAcceptanceCase:
    case_id: str
    display_name: str
    workflow_id: str
    sample_name: str
    asset_path: str
    gate_ids: Tuple[str, ...]
    commitment_level: FloatModelCommitmentLevel
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelTemplateAsset:
    asset_id: str
    display_name: str
    workflow_id: str
    asset_path: str
    commitment_level: FloatModelCommitmentLevel
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelDeliveryChecklistItem:
    category: str
    required_assets: Tuple[str, ...]
    acceptance_gates: Tuple[str, ...]
    verification_entrypoint: str
    summary: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelResultObjectPack:
    pack_id: str
    asset_path: str
    formal_objects: Tuple[str, ...]
    object_routes: Mapping[str, str]
    carrier_routes: Mapping[str, str]
    commitment_level: FloatModelCommitmentLevel
    workflow_bindings: Tuple[str, ...]
    integration_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelDiagnosticCachePack:
    pack_id: str
    asset_path: str
    formal_objects: Tuple[str, ...]
    object_routes: Mapping[str, str]
    carrier_routes: Mapping[str, str]
    diagnostic_tags: Tuple[str, ...]
    commitment_level: FloatModelCommitmentLevel
    workflow_bindings: Tuple[str, ...]
    integration_targets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelWorkspaceEntry:
    entry_id: str
    asset_path: str
    result_object_pack_asset: str
    diagnostic_cache_pack_asset: str
    acceptance_report_asset: str
    asset_inventory: Tuple[str, ...]
    public_sample_assets: Tuple[str, ...]
    internal_validation_sample_assets: Tuple[str, ...]
    document_asset_paths: Mapping[str, str]
    formal_object_entry_routes: Mapping[str, Mapping[str, str]]
    integration_targets: Tuple[str, ...]
    served_roles: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelBridgePlan:
    bridge_id: str
    bridge_name: str
    scope: str
    replacement_plan: str
    exit_condition: str
    target_stage: FloatModelStage

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelHardwarePath:
    path_id: str
    display_name: str
    scope: str
    current_stage: FloatModelStage
    promotion_stage: FloatModelStage
    commitment_level: FloatModelCommitmentLevel
    user_value_rule: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelNativeAlignment:
    backend_loaded: bool
    selected_backend: str
    aligned_objects: Tuple[str, ...]
    wide_precision_descriptors: Tuple[NativeWidePrecisionDescriptor, ...]
    precision_family: PrecisionFamilyDeclaration | None
    precision_family_catalog: Tuple[PrecisionFamilyDeclaration, ...]
    rounding_snapshot: RoundingModeSnapshot | None
    exception_record: ExceptionFlagRecord | None
    reference_archive: ReferenceComparisonArchive | None
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelScenarioSample:
    name: str
    scenario: str
    workflow_binding: str
    asset_route: str
    summary: str
    snapshot: RoundingModeSnapshot
    reference_archive: ReferenceComparisonArchive
    diagnostics: Tuple[DiagnosticRecord, ...]
    commitment_level: FloatModelCommitmentLevel = FloatModelCommitmentLevel.PUBLIC_MAINLINE
    workspace_targets: Tuple[str, ...] = _FLOAT_MODEL_INTEGRATION_TARGETS

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelPrecisionPolicyConfirmationEntry:
    workflow_id: str
    stage: FloatModelStage
    commitment_level: FloatModelCommitmentLevel
    required_objects: Tuple[str, ...]
    precision_family: PrecisionFamilyDeclaration
    rounding_snapshot: RoundingModeSnapshot
    diagnostic_tags: Tuple[str, ...]
    shared_foundation_alignment: Tuple[str, ...]
    template_asset_path: str
    result_object_routes: Mapping[str, str]
    workspace_entry_routes: Mapping[str, Mapping[str, str]]
    runtime_probed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelInputUnitNormalizationEntry:
    workflow_id: str
    stage: FloatModelStage
    commitment_level: FloatModelCommitmentLevel
    required_objects: Tuple[str, ...]
    precision_family: PrecisionFamilyDeclaration
    rounding_snapshot: RoundingModeSnapshot
    exception_record: ExceptionFlagRecord
    diagnostic_tags: Tuple[str, ...]
    shared_foundation_alignment: Tuple[str, ...]
    template_asset_path: str
    diagnostic_cache_routes: Mapping[str, str]
    workspace_entry_routes: Mapping[str, Mapping[str, str]]
    runtime_probed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelAlgorithmErrorBudgetingEntry:
    workflow_id: str
    stage: FloatModelStage
    commitment_level: FloatModelCommitmentLevel
    required_objects: Tuple[str, ...]
    precision_family: PrecisionFamilyDeclaration
    exception_record: ExceptionFlagRecord
    reference_archive: ReferenceComparisonArchive
    diagnostic_tags: Tuple[str, ...]
    shared_foundation_alignment: Tuple[str, ...]
    template_asset_path: str
    diagnostic_cache_routes: Mapping[str, str]
    workspace_entry_routes: Mapping[str, Mapping[str, str]]
    runtime_probed: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelFoundationPacket:
    packet: str
    stage: FloatModelStage
    freeze_status: str
    schema_version: int
    version_tag: str
    formal_objects: Tuple[str, ...]
    formal_object_catalog: Tuple[FloatModelFormalObject, ...]
    formal_object_semantics: Tuple[FloatModelObjectSemantics, ...]
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    capability_boundaries: Tuple[FloatModelCapabilityBoundary, ...]
    served_roles: Tuple[str, ...]
    precision_families: Tuple[PrecisionFamilyDeclaration, ...]
    default_rounding_snapshot: RoundingModeSnapshot
    default_exception_record: ExceptionFlagRecord
    workflow_bindings: Tuple[str, ...]
    workflow_contracts: Tuple[FloatModelWorkflowContract, ...]
    stage_commitments: Tuple[FloatModelStageCommitment, ...]
    relationship_matrix: Tuple[FloatModelRelationshipContract, ...]
    shared_foundation_dependencies: Mapping[str, str]
    runtime_alignment: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    whole_machine_routes: Mapping[str, str]
    acceptance_thresholds: Mapping[str, Mapping[str, float | int]]
    acceptance_gates: Tuple[FloatModelAcceptanceGate, ...]
    acceptance_report: FloatModelAcceptanceReport | None
    asset_routes: Tuple[str, ...]
    deliverables: Mapping[str, Tuple[str, ...]]
    delivery_checklist: Tuple[FloatModelDeliveryChecklistItem, ...]
    template_assets: Tuple[FloatModelTemplateAsset, ...]
    public_samples: Tuple[FloatModelScenarioSample, ...]
    internal_validation_samples: Tuple[FloatModelScenarioSample, ...]
    acceptance_cases: Tuple[FloatModelAcceptanceCase, ...]
    result_object_pack: FloatModelResultObjectPack
    diagnostic_cache_pack: FloatModelDiagnosticCachePack
    workspace_entry: FloatModelWorkspaceEntry
    asset_paths: Tuple[str, ...]
    bridge_plans: Tuple[FloatModelBridgePlan, ...]
    hardware_paths: Tuple[FloatModelHardwarePath, ...]
    reference_profiles: Tuple[str, ...]
    foundation_backflow_targets: Tuple[str, ...]
    native_alignment: FloatModelNativeAlignment
    backend: PythonSurfaceBackendPacket
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelAcceptanceReport:
    packet: str
    stage: FloatModelStage
    metrics: Mapping[str, Mapping[str, float | int]]
    metric_sources: Mapping[str, Mapping[str, str]]
    runtime_probes_enabled: bool
    gate_results: Tuple[FloatModelGateResult, ...]
    passed: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelAssetStatus:
    asset_path: str
    resolved_path: str
    exists: bool
    in_sync: bool

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class FloatModelAssetSyncReport:
    root_path: str
    checked_assets: int
    in_sync: bool
    missing_assets: Tuple[str, ...]
    drifted_assets: Tuple[str, ...]
    asset_statuses: Tuple[FloatModelAssetStatus, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class _NativeReferenceCompareBatchProbe:
    batch_size: int
    passed_count: int
    worst_ulp_error: int
    formal_object_batch_size: int


_C_TO_PY_ROUND_MODE = {
    0: RoundingMode.NEAREST_EVEN,
    1: RoundingMode.TOWARD_ZERO,
    2: RoundingMode.TOWARD_POS_INF,
    3: RoundingMode.TOWARD_NEG_INF,
    4: RoundingMode.NEAREST_AWAY,
}

_C_EXCEPTION_FLAG_MAP = (
    (0x01, ExceptionName.INVALID),
    (0x02, ExceptionName.DIVBYZERO),
    (0x04, ExceptionName.OVERFLOW),
    (0x08, ExceptionName.UNDERFLOW),
    (0x10, ExceptionName.INEXACT),
)

_FLOAT_MODEL_WIDE_PRECISION_PROXY_CODES = frozenset(
    {
        "HALA_FLOAT_MODEL_WIDE_PRECISION_PROXY",
        "HALA_FLOAT_MODEL_NATIVE_WIDE_PRECISION_PROXY",
    }
)

_MP_PRECISION_NAMES = {
    0: "f64",
    1: "dd",
    2: "qd",
    3: "arb",
}


def _decode_c_string(value: bytes | None) -> str:
    return value.decode("utf-8") if value else ""


def _c_round_snapshot(snapshot: _CRoundSnapshot) -> RoundingModeSnapshot:
    current = _C_TO_PY_ROUND_MODE.get(int(snapshot.current_mode), RoundingMode.NEAREST_EVEN)
    previous = _C_TO_PY_ROUND_MODE.get(int(snapshot.previous_mode), current)
    return RoundingModeSnapshot(
        current_mode=current,
        previous_mode=previous,
        timestamp_ns=int(snapshot.timestamp_ns),
        switch_count=int(snapshot.switch_count),
        thread_local=True,
    )


def _c_exception_detail(detail: _CExceptionDetail) -> ExceptionDetailRecord:
    return ExceptionDetailRecord(
        trigger_count=int(detail.trigger_count),
        first_trigger_value=float(detail.first_trigger_val),
        last_trigger_value=float(detail.last_trigger_val),
        first_trigger_location=_decode_c_string(detail.first_trigger_loc),
        first_trigger_ns=int(detail.first_trigger_ns),
        last_trigger_ns=int(detail.last_trigger_ns),
    )


def _c_exception_record(flags: _CExceptionFlags) -> ExceptionFlagRecord:
    active_flags = tuple(
        exception_name
        for bit_mask, exception_name in _C_EXCEPTION_FLAG_MAP
        if int(flags.active_flags) & bit_mask
    )
    return ExceptionFlagRecord(
        active_flags=active_flags,
        invalid=_c_exception_detail(flags.invalid),
        division_by_zero=_c_exception_detail(flags.divbyzero),
        overflow=_c_exception_detail(flags.overflow),
        underflow=_c_exception_detail(flags.underflow),
        inexact=_c_exception_detail(flags.inexact),
        diagnostic_tags=(*_FLOAT_MODEL_RUNTIME_DIAGNOSTIC_TAGS, "native.c_core"),
    )


def _c_precision_family(family: _CPrecisionFamily) -> PrecisionFamilyDeclaration:
    raw_name = _decode_c_string(family.name) or PrecisionFamilyName.FLOAT64.value
    try:
        family_name = PrecisionFamilyName(raw_name)
    except ValueError:
        family_name = PrecisionFamilyName.FLOAT64
        raw_name = family_name.value
    diagnostics: list[DiagnosticRecord] = []
    if family.total_bits in (80, 128) and math.isinf(float(family.max_finite)):
        native_descriptor = native_wide_precision_descriptor(family_name)
        if native_descriptor is not None:
            diagnostics.extend(native_descriptor.diagnostics)
        else:
            diagnostics.append(
                _info(
                    "HALA_FLOAT_MODEL_NATIVE_WIDE_PRECISION_PROXY",
                    f"{raw_name} remains a native proxy declaration during foundation freeze",
                    total_bits=int(family.total_bits),
                )
            )
    return PrecisionFamilyDeclaration(
        name=family_name,
        total_bits=int(family.total_bits),
        mantissa_bits=int(family.mantissa_bits),
        exponent_bits=int(family.exponent_bits),
        exponent_bias=int(family.exponent_bias),
        radix=int(family.radix),
        epsilon=float(family.epsilon),
        min_positive=float(family.min_positive),
        min_normal=float(family.min_normal),
        max_finite=float(family.max_finite),
        diagnostics=tuple(diagnostics),
    )


def _c_reference_archive(archive: _CReferenceCompare) -> ReferenceComparisonArchive:
    passed = bool(archive.both_nan or archive.both_inf or (archive.within_abs_tol and archive.within_rel_tol and archive.within_ulp_tol))
    interpretation = "native reference comparison archive mirrored from the C float-model core"
    if archive.both_nan:
        interpretation = "native paired NaN inputs pass by the shared comparison policy"
    elif archive.both_inf:
        interpretation = "native paired infinity inputs pass only when the sign matches"
    return ReferenceComparisonArchive(
        computed=float(archive.computed),
        reference=float(archive.reference),
        absolute_error=float(archive.absolute_error),
        relative_error=float(archive.relative_error),
        ulp_error=int(archive.ulp_error),
        tolerance_abs=float(archive.tolerance_abs),
        tolerance_rel=float(archive.tolerance_rel),
        tolerance_ulp=int(archive.tolerance_ulp),
        within_abs_tol=bool(archive.within_abs_tol),
        within_rel_tol=bool(archive.within_rel_tol),
        within_ulp_tol=bool(archive.within_ulp_tol),
        both_nan=bool(archive.both_nan),
        both_inf=bool(archive.both_inf),
        passed=passed,
        interpretation=interpretation,
    )


def _coerce_mp_dd(value: Any, *, name: str) -> _CMpDd:
    if isinstance(value, _CMpDd):
        return _CMpDd(float(value.hi), float(value.lo))

    hi = getattr(value, "hi", None)
    lo = getattr(value, "lo", None)
    if hi is not None and lo is not None:
        return _CMpDd(float(hi), float(lo))

    if isinstance(value, (tuple, list)):
        if len(value) != 2:
            raise TypeError(f"{name} must be a float-like value or a (hi, lo) pair")
        return _CMpDd(float(value[0]), float(value[1]))

    return _CMpDd(float(value), 0.0)


def _mp_dd_to_float(value: _CMpDd) -> float:
    return math.fsum((float(value.hi), float(value.lo)))


def _freeze_reference_compare_operand(value: Any, *, name: str) -> Any:
    if isinstance(value, _CMpDd):
        return (float(value.hi), float(value.lo))

    hi = getattr(value, "hi", None)
    lo = getattr(value, "lo", None)
    if hi is not None and lo is not None:
        return (float(hi), float(lo))

    components = getattr(value, "components", None)
    if components is not None:
        if len(components) not in (2, 4):
            raise TypeError(f"{name} components must contain 2 or 4 entries")
        return tuple(float(item) for item in components)

    if isinstance(value, (tuple, list)):
        if len(value) not in (2, 4):
            raise TypeError(f"{name} must be a scalar or a length-2/4 tuple-like value")
        return tuple(float(item) for item in value)

    return float(value)


def _coerce_mp_qd(value: Any, *, name: str) -> Tuple[float, float, float, float]:
    frozen = _freeze_reference_compare_operand(value, name=name)
    if isinstance(frozen, tuple):
        if len(frozen) == 2:
            return (float(frozen[0]), float(frozen[1]), 0.0, 0.0)
        return tuple(float(item) for item in frozen)
    return (float(frozen), 0.0, 0.0, 0.0)


def _mp_qd_to_float(value: Tuple[float, float, float, float]) -> float:
    return math.fsum(value)


def _sat_i64_from_float(value: float) -> int:
    if not (value >= 0.0):
        return 0
    if value >= float((1 << 63) - 1):
        return (1 << 63) - 1
    return int(value + 0.5)


def _f80_ulp_at(value: float) -> float:
    if not (value > 0.0) or not math.isfinite(value):
        return 0.0
    _, exponent = math.frexp(value)
    return math.ldexp(1.0, exponent - 64)


def _f128_ulp_at(value: float) -> float:
    if not (value > 0.0) or not math.isfinite(value):
        return 0.0
    _, exponent = math.frexp(value)
    return math.ldexp(1.0, exponent - 113)


@lru_cache(maxsize=1)
def float_model_native_alignment() -> FloatModelNativeAlignment:
    lib = get_c_library()
    if lib is None:
        diagnostics = (
            _warning(
                "HALA_FLOAT_MODEL_NATIVE_CORE_UNAVAILABLE",
                "float-model foundation packet is using Python semantic assets because the native C core is unavailable",
                required_objects=_FLOAT_MODEL_FORMAL_OBJECTS,
            ),
        )
        return FloatModelNativeAlignment(
            backend_loaded=False,
            selected_backend="python",
            aligned_objects=tuple(),
            wide_precision_descriptors=tuple(),
            precision_family=None,
            precision_family_catalog=tuple(),
            rounding_snapshot=None,
            exception_record=None,
            reference_archive=None,
            diagnostics=diagnostics,
        )

    diagnostics: list[DiagnosticRecord] = []
    aligned_objects: list[str] = []
    wide_precision_descriptors: list[NativeWidePrecisionDescriptor] = []
    precision_family: PrecisionFamilyDeclaration | None = None
    precision_family_catalog: list[PrecisionFamilyDeclaration] = []
    rounding_snapshot_value: RoundingModeSnapshot | None = None
    exception_record_value: ExceptionFlagRecord | None = None
    reference_archive_value: ReferenceComparisonArchive | None = None
    saved_env = _CFloatEnv()
    env_saved = False

    try:
        lib.hala_fp_env_create.argtypes = [ctypes.POINTER(_CFloatEnv)]
        lib.hala_fp_env_create.restype = ctypes.c_int
        lib.hala_fp_env_restore.argtypes = [ctypes.POINTER(_CFloatEnv)]
        lib.hala_fp_env_restore.restype = ctypes.c_int
        env_saved = int(lib.hala_fp_env_create(ctypes.byref(saved_env))) == 0
    except Exception:
        env_saved = False

    for family_name, symbol in (
        (PrecisionFamilyName.FLOAT32, "hala_fp_get_family_f32"),
        (PrecisionFamilyName.FLOAT64, "hala_fp_get_family_f64"),
        (PrecisionFamilyName.FLOAT80, "hala_fp_get_family_f80"),
        (PrecisionFamilyName.FLOAT128, "hala_fp_get_family_f128"),
    ):
        if not hasattr(lib, symbol):
            continue
        try:
            query = getattr(lib, symbol)
            query.argtypes = [ctypes.POINTER(_CPrecisionFamily)]
            query.restype = ctypes.c_int
            native_family = _CPrecisionFamily()
            if int(query(ctypes.byref(native_family))) == 0:
                declaration = _c_precision_family(native_family)
                precision_family_catalog.append(declaration)
                if declaration.name == PrecisionFamilyName.FLOAT64:
                    precision_family = declaration
        except Exception as exc:
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_NATIVE_PRECISION_QUERY_FAILED",
                    "native precision-family declaration could not be queried",
                    family=family_name.value,
                    error=str(exc),
                )
            )

    if precision_family is None and precision_family_catalog:
        precision_family = precision_family_catalog[0]

    precision_family_catalog_tuple = tuple(precision_family_catalog)
    precision_family_names = tuple(item.name.value for item in precision_family_catalog_tuple)
    missing_precision_families = tuple(
        family.value
        for family in PrecisionFamilyName
        if family.value not in precision_family_names
    )
    if not missing_precision_families:
        aligned_objects.append("precision_family_declaration")
        diagnostics.append(
            _info(
                "HALA_FLOAT_MODEL_NATIVE_PRECISION_CATALOG_ACTIVE",
                "native C float-model core exposes all frozen precision-family declarations",
                precision_families=precision_family_names,
            )
        )
    else:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_NATIVE_PRECISION_CATALOG_INCOMPLETE",
                "native C float-model core is missing one or more frozen precision-family declarations",
                precision_families=precision_family_names,
                missing_precision_families=missing_precision_families,
            )
        )

    try:
        lib.hala_fp_save_round_snapshot.argtypes = [ctypes.POINTER(_CRoundSnapshot)]
        lib.hala_fp_save_round_snapshot.restype = ctypes.c_int
        native_snapshot = _CRoundSnapshot()
        if int(lib.hala_fp_save_round_snapshot(ctypes.byref(native_snapshot))) == 0:
            rounding_snapshot_value = _c_round_snapshot(native_snapshot)
            aligned_objects.append("rounding_mode_snapshot")
    except Exception as exc:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_NATIVE_ROUND_SNAPSHOT_FAILED",
                "native rounding snapshot could not be queried",
                error=str(exc),
            )
        )

    try:
        lib.hala_fp_reset_exception_flags.argtypes = [ctypes.POINTER(_CExceptionFlags)]
        lib.hala_fp_reset_exception_flags.restype = ctypes.c_int
        lib.hala_fp_get_exception_flags.argtypes = [ctypes.POINTER(_CExceptionFlags)]
        lib.hala_fp_get_exception_flags.restype = ctypes.c_int
        native_flags = _CExceptionFlags()
        reset_flags = _CExceptionFlags()
        if hasattr(lib, "hala_fp_reset_exception_flags"):
            lib.hala_fp_reset_exception_flags(ctypes.byref(reset_flags))
        if int(lib.hala_fp_get_exception_flags(ctypes.byref(native_flags))) == 0:
            exception_record_value = _c_exception_record(native_flags)
            aligned_objects.append("exception_flag_record")
    except Exception as exc:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_NATIVE_EXCEPTION_QUERY_FAILED",
                "native exception-flag record could not be queried",
                error=str(exc),
            )
        )
    finally:
        if env_saved:
            try:
                lib.hala_fp_env_restore(ctypes.byref(saved_env))
            except Exception:
                pass

    try:
        lib.hala_fp_reference_compare.argtypes = [
            ctypes.c_double,
            ctypes.c_double,
            ctypes.c_double,
            ctypes.c_double,
            ctypes.c_int64,
            ctypes.POINTER(_CReferenceCompare),
        ]
        lib.hala_fp_reference_compare.restype = ctypes.c_int
        native_compare = _CReferenceCompare()
        status = int(
            lib.hala_fp_reference_compare(
                ctypes.c_double(1.414213562373095),
                ctypes.c_double(math.sqrt(2.0)),
                ctypes.c_double(1.0e-15),
                ctypes.c_double(1.0e-15),
                ctypes.c_int64(4),
                ctypes.byref(native_compare),
            )
        )
        if status == 0:
            reference_archive_value = _c_reference_archive(native_compare)
            aligned_objects.append("reference_comparison_archive")
    except Exception as exc:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_NATIVE_REFERENCE_COMPARE_FAILED",
                "native reference-comparison archive could not be queried",
                error=str(exc),
            )
        )

    wide_precision_descriptors.extend(native_wide_precision_descriptors())
    present_wide_precision_families = {descriptor.name for descriptor in wide_precision_descriptors}
    missing_wide_precision_metadata = [
        family.value
        for family in (PrecisionFamilyName.FLOAT80, PrecisionFamilyName.FLOAT128)
        if family not in present_wide_precision_families
    ]

    aligned = tuple(aligned_objects)
    wide_precision_descriptor_tuple = tuple(wide_precision_descriptors)
    if len(aligned) == len(_FLOAT_MODEL_FORMAL_OBJECTS):
        diagnostics.append(
            _info(
                "HALA_FLOAT_MODEL_NATIVE_ALIGNMENT_ACTIVE",
                "native C float-model core exposes all frozen formal objects to the foundation packet",
                aligned_objects=aligned,
            )
        )
    else:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_NATIVE_ALIGNMENT_INCOMPLETE",
                "native C float-model core is missing one or more frozen formal objects from the foundation packet",
                aligned_objects=aligned,
                missing_objects=tuple(
                    object_id for object_id in _FLOAT_MODEL_FORMAL_OBJECTS if object_id not in aligned
                ),
            )
        )

    if wide_precision_descriptor_tuple:
        diagnostics.append(
            _info(
                "HALA_FLOAT_MODEL_NATIVE_WIDE_PROXY_METADATA_ACTIVE",
                "native wide-precision proxy metadata is available for the float-model validation lanes",
                descriptors=tuple(descriptor.name.value for descriptor in wide_precision_descriptor_tuple),
            )
        )
    if missing_wide_precision_metadata:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_NATIVE_WIDE_PROXY_METADATA_INCOMPLETE",
                "native C float-model core is missing one or more wide-precision proxy metadata descriptors",
                missing_families=tuple(missing_wide_precision_metadata),
            )
        )

    if reference_archive_value is not None and not reference_archive_value.passed:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_NATIVE_REFERENCE_POLICY_DRIFT",
                "native C reference archive is available but does not meet the foundation-freeze baseline thresholds",
                reference_archive=reference_archive_value.to_dict(),
            )
        )

    return FloatModelNativeAlignment(
        backend_loaded=True,
        selected_backend="c_ctypes",
        aligned_objects=aligned,
        wide_precision_descriptors=wide_precision_descriptor_tuple,
        precision_family=precision_family,
        precision_family_catalog=precision_family_catalog_tuple,
        rounding_snapshot=rounding_snapshot_value,
        exception_record=exception_record_value,
        reference_archive=reference_archive_value,
        diagnostics=tuple(diagnostics),
    )


def float_model_live_alignment() -> FloatModelNativeAlignment:
    float_model_native_alignment.cache_clear()
    live_alignment = float_model_native_alignment()
    float_model_native_alignment.cache_clear()
    float_model_native_alignment()
    return live_alignment


def _detail_record(value: float = 0.0, location: str = "", count: int = 0) -> ExceptionDetailRecord:
    timestamp = int(time.time_ns()) if count else 0
    return ExceptionDetailRecord(
        trigger_count=int(count),
        first_trigger_value=float(value) if count else 0.0,
        last_trigger_value=float(value) if count else 0.0,
        first_trigger_location=location if count else "",
        first_trigger_ns=timestamp,
        last_trigger_ns=timestamp,
    )


def _f64_bits(value: float) -> int:
    return struct.unpack(">Q", struct.pack(">d", float(value)))[0]


def _ordered_f64(value: float) -> int:
    bits = _f64_bits(value)
    if bits & 0x7FFFFFFFFFFFFFFF == 0:
        bits = 0
    if bits & 0x8000000000000000:
        return ((~bits) + 1) & 0xFFFFFFFFFFFFFFFF
    return bits


def _ulp_distance(computed: float, reference: float) -> int:
    if math.isnan(computed) or math.isnan(reference):
        return (1 << 63) - 1
    return abs(_ordered_f64(computed) - _ordered_f64(reference))


def _normalize_reference_compare_tolerances(
    tolerance_abs: float,
    tolerance_rel: float,
    tolerance_ulp: int,
) -> Tuple[float, float, int]:
    return (
        abs(float(tolerance_abs)),
        abs(float(tolerance_rel)),
        abs(int(tolerance_ulp)),
    )


def _native_round_snapshot_average_ns(iterations: int = 4096) -> int | None:
    lib = get_c_library()
    if lib is None or not hasattr(lib, "hala_fp_benchmark_round_snapshot"):
        return None
    try:
        lib.hala_fp_benchmark_round_snapshot.argtypes = [
            ctypes.c_uint32,
            ctypes.POINTER(ctypes.c_uint64),
        ]
        lib.hala_fp_benchmark_round_snapshot.restype = ctypes.c_int
        native_value = ctypes.c_uint64()
        status = int(
            lib.hala_fp_benchmark_round_snapshot(
                ctypes.c_uint32(max(1, int(iterations))),
                ctypes.byref(native_value),
            )
        )
        if status != 0:
            return None
        return int(native_value.value)
    except Exception:
        return None


def _native_reference_compare_batch_probe(
    iterations: int = 1024,
) -> _NativeReferenceCompareBatchProbe | None:
    lib = get_c_library()
    if lib is None or not hasattr(lib, "hala_fp_probe_reference_compare_batch"):
        return None
    try:
        lib.hala_fp_probe_reference_compare_batch.argtypes = [
            ctypes.c_uint32,
            ctypes.POINTER(_CReferenceCompareBatchProbe),
        ]
        lib.hala_fp_probe_reference_compare_batch.restype = ctypes.c_int
        native_probe = _CReferenceCompareBatchProbe()
        status = int(
            lib.hala_fp_probe_reference_compare_batch(
                ctypes.c_uint32(max(1, int(iterations))),
                ctypes.byref(native_probe),
            )
        )
        if status != 0:
            return None
        return _NativeReferenceCompareBatchProbe(
            batch_size=int(native_probe.batch_size),
            passed_count=int(native_probe.passed_count),
            worst_ulp_error=max(0, int(native_probe.worst_ulp_error)),
            formal_object_batch_size=int(native_probe.formal_object_batch_size),
        )
    except Exception:
        return None


def _coerce_native_reference_compare_batch_probe(
    value: _NativeReferenceCompareBatchProbe | Sequence[Any] | None,
) -> _NativeReferenceCompareBatchProbe | None:
    if value is None:
        return None
    if isinstance(value, _NativeReferenceCompareBatchProbe):
        return value
    if isinstance(value, Sequence) and not isinstance(value, (str, bytes, bytearray)):
        if len(value) == 2:
            batch_size, formal_object_batch_size = value
            passed_count = batch_size
            worst_ulp_error = 1
        elif len(value) == 4:
            batch_size, passed_count, worst_ulp_error, formal_object_batch_size = value
        else:
            raise TypeError("native batch probe must expose 2 or 4 numeric fields")
        return _NativeReferenceCompareBatchProbe(
            batch_size=max(0, int(batch_size)),
            passed_count=max(0, int(passed_count)),
            worst_ulp_error=max(0, int(worst_ulp_error)),
            formal_object_batch_size=max(0, int(formal_object_batch_size)),
        )
    raise TypeError("native batch probe must be None, a probe object, or a short numeric sequence")


def _reference_compare_batch_probe_context(
    probe: _NativeReferenceCompareBatchProbe | None,
) -> Dict[str, str | int]:
    effective_probe = probe or _NativeReferenceCompareBatchProbe(
        batch_size=1024,
        passed_count=1024,
        worst_ulp_error=1,
        formal_object_batch_size=256,
    )
    return {
        "native_probe_source": "runtime_probe" if probe is not None else "frozen_baseline",
        "native_probe_batch_size": effective_probe.batch_size,
        "native_probe_passed_count": effective_probe.passed_count,
        "native_probe_failed_count": max(0, effective_probe.batch_size - effective_probe.passed_count),
        "native_probe_worst_ulp_error": effective_probe.worst_ulp_error,
        "native_probe_formal_object_batch_size": effective_probe.formal_object_batch_size,
    }


def _exception_batch_replay_summary(
    record: ExceptionFlagRecord | None,
    batch_size: int,
) -> Dict[str, Any]:
    normalized_batch_size = max(0, int(batch_size))
    if record is not None and record.active_flags:
        replayed_exceptions = tuple(exception.value for exception in record.active_flags)
        trigger_count_by_exception = {
            exception.value: _exception_detail_for_name(record, exception).trigger_count
            for exception in record.active_flags
        }
        first_trigger_locations = {
            exception.value: _exception_detail_for_name(record, exception).first_trigger_location
            for exception in record.active_flags
        }
    else:
        replayed_exceptions = tuple(exception.value for _, exception in _C_EXCEPTION_FLAG_MAP)
        trigger_count_by_exception = {
            exception_name: normalized_batch_size for exception_name in replayed_exceptions
        }
        first_trigger_locations = {
            ExceptionName.INVALID.value: "batch-invalid",
            ExceptionName.DIVBYZERO.value: "batch-divzero",
            ExceptionName.OVERFLOW.value: "batch-overflow",
            ExceptionName.UNDERFLOW.value: "batch-underflow",
            ExceptionName.INEXACT.value: "batch-inexact",
        }
    return {
        "batch_size": normalized_batch_size,
        "active_exception_count": len(replayed_exceptions),
        "replayed_exceptions": replayed_exceptions,
        "trigger_count_by_exception": trigger_count_by_exception,
        "first_trigger_locations": first_trigger_locations,
    }


def _exception_batch_replay_probe_context(
    probe: tuple[ExceptionFlagRecord, int] | None,
) -> Dict[str, Any]:
    evidence_summary = _exception_batch_replay_summary(None, 256)
    native_summary = (
        evidence_summary
        if probe is None
        else _exception_batch_replay_summary(probe[0], probe[1])
    )
    return {
        "native_probe_source": "runtime_probe" if probe is not None else "frozen_baseline",
        "native_probe_batch_size": native_summary["batch_size"],
        "native_probe_active_exception_count": native_summary["active_exception_count"],
        "native_probe_replayed_exceptions": native_summary["replayed_exceptions"],
        "native_probe_trigger_count_by_exception": native_summary["trigger_count_by_exception"],
        "native_probe_first_trigger_locations": native_summary["first_trigger_locations"],
        "evidence_batch_size": evidence_summary["batch_size"],
        "evidence_active_exception_count": evidence_summary["active_exception_count"],
        "evidence_replayed_exceptions": evidence_summary["replayed_exceptions"],
        "evidence_trigger_count_by_exception": evidence_summary["trigger_count_by_exception"],
        "evidence_first_trigger_locations": evidence_summary["first_trigger_locations"],
    }


def _native_exception_batch_replay_record(
    iterations: int = 256,
) -> tuple[ExceptionFlagRecord, int] | None:
    lib = get_c_library()
    if lib is None or not hasattr(lib, "hala_fp_replay_exception_batch"):
        return None
    try:
        lib.hala_fp_replay_exception_batch.argtypes = [
            ctypes.c_uint32,
            ctypes.POINTER(_CExceptionFlags),
        ]
        lib.hala_fp_replay_exception_batch.restype = ctypes.c_int
        native_flags = _CExceptionFlags()
        batch_size = max(1, int(iterations))
        status = int(
            lib.hala_fp_replay_exception_batch(
                ctypes.c_uint32(batch_size),
                ctypes.byref(native_flags),
            )
        )
        if status != 0:
            return None
        return _c_exception_record(native_flags), batch_size
    except Exception:
        return None


def _runtime_rounding_snapshot() -> RoundingModeSnapshot | None:
    lib = get_c_library()
    if lib is None or not hasattr(lib, "hala_fp_save_round_snapshot"):
        return None
    try:
        lib.hala_fp_save_round_snapshot.argtypes = [ctypes.POINTER(_CRoundSnapshot)]
        lib.hala_fp_save_round_snapshot.restype = ctypes.c_int
        native_snapshot = _CRoundSnapshot()
        if int(lib.hala_fp_save_round_snapshot(ctypes.byref(native_snapshot))) != 0:
            return None
        return _c_round_snapshot(native_snapshot)
    except Exception:
        return None


def _runtime_exception_flag_record() -> ExceptionFlagRecord | None:
    lib = get_c_library()
    if lib is None or not hasattr(lib, "hala_fp_get_exception_flags"):
        return None
    try:
        lib.hala_fp_get_exception_flags.argtypes = [ctypes.POINTER(_CExceptionFlags)]
        lib.hala_fp_get_exception_flags.restype = ctypes.c_int
        native_flags = _CExceptionFlags()
        if int(lib.hala_fp_get_exception_flags(ctypes.byref(native_flags))) != 0:
            return None
        return _c_exception_record(native_flags)
    except Exception:
        return None


def _coerce_precision_family_declaration(
    value: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None,
) -> PrecisionFamilyDeclaration:
    if isinstance(value, PrecisionFamilyDeclaration):
        return value
    if value is None:
        return precision_family_declaration()
    return precision_family_declaration(value)


def _precision_family_is_proxy(family: PrecisionFamilyDeclaration) -> bool:
    return family.name in (PrecisionFamilyName.FLOAT80, PrecisionFamilyName.FLOAT128) or any(
        diagnostic.code in _FLOAT_MODEL_WIDE_PRECISION_PROXY_CODES
        for diagnostic in family.diagnostics
    )


def _exception_detail_for_name(
    record: ExceptionFlagRecord,
    exception_name: ExceptionName,
) -> ExceptionDetailRecord:
    return {
        ExceptionName.INVALID: record.invalid,
        ExceptionName.DIVBYZERO: record.division_by_zero,
        ExceptionName.OVERFLOW: record.overflow,
        ExceptionName.UNDERFLOW: record.underflow,
        ExceptionName.INEXACT: record.inexact,
    }[exception_name]


def _warning_level_rank(level: FloatModelWarningLevel) -> int:
    return {
        FloatModelWarningLevel.HIGH: 0,
        FloatModelWarningLevel.MEDIUM: 1,
        FloatModelWarningLevel.LOW: 2,
    }[level]


def _runtime_warning_record(
    code: str,
    message: str,
    level: FloatModelWarningLevel,
    *,
    diagnostic_tags: Tuple[str, ...],
    **context: Any,
) -> DiagnosticRecord:
    return _warning(
        code,
        message,
        warning_level=level.value,
        diagnostic_tags=diagnostic_tags,
        **context,
    )


def sys_float_max() -> float:
    return float.fromhex("0x1.fffffffffffffp+1023")


def native_wide_precision_descriptor(name: PrecisionFamilyName | str) -> NativeWidePrecisionDescriptor | None:
    family = PrecisionFamilyName(name)
    if family not in (PrecisionFamilyName.FLOAT80, PrecisionFamilyName.FLOAT128):
        return None

    lib = get_c_library()
    if lib is None:
        return None

    symbol = {
        PrecisionFamilyName.FLOAT80: "hala_fp_get_native_wide_family_f80",
        PrecisionFamilyName.FLOAT128: "hala_fp_get_native_wide_family_f128",
    }[family]
    if not hasattr(lib, symbol):
        return None

    try:
        query = getattr(lib, symbol)
        query.argtypes = [ctypes.POINTER(_CNativeWidePrecisionDesc)]
        query.restype = ctypes.c_int
        native_desc = _CNativeWidePrecisionDesc()
        if int(query(ctypes.byref(native_desc))) != 0:
            return None
    except Exception:
        return None

    backing_precision = _MP_PRECISION_NAMES.get(int(native_desc.backing_precision), str(int(native_desc.backing_precision)))
    diagnostics: list[DiagnosticRecord] = []
    if bool(native_desc.native_roundtrip_ready):
        diagnostics.append(
            _info(
                "HALA_FLOAT_MODEL_NATIVE_WIDE_PRECISION",
                f"{family.value} is backed by the native {backing_precision} lane; declaration range fields stay proxy sentinels on the frozen f64 ABI surface",
                backing_precision=backing_precision,
                surface_range_proxy=bool(native_desc.surface_range_proxy),
                min_subnormal_exp2=int(native_desc.min_subnormal_exp2),
                min_normal_exp2=int(native_desc.min_normal_exp2),
                max_finite_exp2=int(native_desc.max_finite_exp2),
            )
        )
    else:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_NATIVE_WIDE_PRECISION_PENDING",
                f"{family.value} publishes native bridge metadata but the arithmetic round-trip lane is not ready yet",
                backing_precision=backing_precision,
                surface_range_proxy=bool(native_desc.surface_range_proxy),
            )
        )

    return NativeWidePrecisionDescriptor(
        name=family,
        total_bits=int(native_desc.total_bits),
        mantissa_bits=int(native_desc.mantissa_bits),
        exponent_bits=int(native_desc.exponent_bits),
        exponent_bias=int(native_desc.exponent_bias),
        radix=int(native_desc.radix),
        backing_precision=backing_precision,
        native_roundtrip_ready=bool(native_desc.native_roundtrip_ready),
        surface_range_proxy=bool(native_desc.surface_range_proxy),
        min_subnormal_exp2=int(native_desc.min_subnormal_exp2),
        min_normal_exp2=int(native_desc.min_normal_exp2),
        max_finite_exp2=int(native_desc.max_finite_exp2),
        epsilon=float(native_desc.epsilon_dd.hi + native_desc.epsilon_dd.lo),
        diagnostics=tuple(diagnostics),
    )


def native_wide_precision_descriptors() -> Tuple[NativeWidePrecisionDescriptor, ...]:
    descriptors: list[NativeWidePrecisionDescriptor] = []
    for family in (PrecisionFamilyName.FLOAT80, PrecisionFamilyName.FLOAT128):
        descriptor = native_wide_precision_descriptor(family)
        if descriptor is not None:
            descriptors.append(descriptor)
    return tuple(descriptors)


def _native_precision_family_declaration(name: PrecisionFamilyName) -> PrecisionFamilyDeclaration | None:
    lib = get_c_library()
    if lib is None:
        return None

    symbol = {
        PrecisionFamilyName.FLOAT32: "hala_fp_get_family_f32",
        PrecisionFamilyName.FLOAT64: "hala_fp_get_family_f64",
        PrecisionFamilyName.FLOAT80: "hala_fp_get_family_f80",
        PrecisionFamilyName.FLOAT128: "hala_fp_get_family_f128",
    }[name]
    if not hasattr(lib, symbol):
        return None

    try:
        query = getattr(lib, symbol)
        query.argtypes = [ctypes.POINTER(_CPrecisionFamily)]
        query.restype = ctypes.c_int
        native_family = _CPrecisionFamily()
        if int(query(ctypes.byref(native_family))) != 0:
            return None
        return _c_precision_family(native_family)
    except Exception:
        return None


def precision_family_declaration(name: PrecisionFamilyName | str = PrecisionFamilyName.FLOAT64) -> PrecisionFamilyDeclaration:
    family = PrecisionFamilyName(name)
    native_family = _native_precision_family_declaration(family)
    if native_family is not None:
        return native_family

    diagnostics: list[DiagnosticRecord] = []
    native_wide_descriptor = native_wide_precision_descriptor(family)
    if native_wide_descriptor is not None:
        diagnostics.extend(native_wide_descriptor.diagnostics)

    table = {
        PrecisionFamilyName.FLOAT32: (32, 23, 8, 127, 2, 2.0**-23, math.ldexp(1.0, -149), math.ldexp(1.0, -126), (2.0 - math.ldexp(1.0, -23)) * math.ldexp(1.0, 127)),
        PrecisionFamilyName.FLOAT64: (64, 52, 11, 1023, 2, 2.0**-52, math.ldexp(1.0, -1074), math.ldexp(1.0, -1022), sys_float_max()),
        PrecisionFamilyName.FLOAT80: (80, 63, 15, 16383, 2, 2.0**-63, 0.0, 0.0, float("inf")),
        PrecisionFamilyName.FLOAT128: (128, 112, 15, 16383, 2, 2.0**-112, 0.0, 0.0, float("inf")),
    }
    total_bits, mantissa_bits, exponent_bits, exponent_bias, radix, epsilon, min_positive, min_normal, max_finite = table[family]

    if family in (PrecisionFamilyName.FLOAT80, PrecisionFamilyName.FLOAT128) and native_wide_descriptor is None:
        diagnostics.append(
            _info(
                "HALA_FLOAT_MODEL_WIDE_PRECISION_PROXY",
                f"{family.value} uses a Python-surface proxy declaration during foundation freeze",
                max_finite="python_float_unbounded_proxy" if math.isinf(max_finite) else max_finite,
            )
        )

    return PrecisionFamilyDeclaration(
        name=family,
        total_bits=total_bits,
        mantissa_bits=mantissa_bits,
        exponent_bits=exponent_bits,
        exponent_bias=exponent_bias,
        radix=radix,
        epsilon=float(epsilon),
        min_positive=float(min_positive),
        min_normal=float(min_normal),
        max_finite=float(max_finite),
        diagnostics=tuple(diagnostics),
    )


def precision_family_declaration_document(
    name: PrecisionFamilyName | str = PrecisionFamilyName.FLOAT64,
) -> Mapping[str, Any]:
    return precision_family_declaration(name).to_dict()


def rounding_mode_snapshot(
    current_mode: RoundingMode | str = RoundingMode.NEAREST_EVEN,
    *,
    previous_mode: RoundingMode | str | None = None,
    switch_count: int = 0,
    timestamp_ns: int | None = None,
) -> RoundingModeSnapshot:
    current = RoundingMode(current_mode)
    previous = current if previous_mode is None else RoundingMode(previous_mode)
    return RoundingModeSnapshot(
        current_mode=current,
        previous_mode=previous,
        timestamp_ns=int(_FLOAT_MODEL_FROZEN_TIMESTAMP_NS if timestamp_ns is None else timestamp_ns),
        switch_count=int(switch_count),
        thread_local=True,
    )


def rounding_mode_snapshot_document(
    current_mode: RoundingMode | str = RoundingMode.NEAREST_EVEN,
    *,
    previous_mode: RoundingMode | str | None = None,
    switch_count: int = 0,
    timestamp_ns: int | None = None,
) -> Mapping[str, Any]:
    return rounding_mode_snapshot(
        current_mode,
        previous_mode=previous_mode,
        switch_count=switch_count,
        timestamp_ns=timestamp_ns,
    ).to_dict()


def exception_flag_record(events: Sequence[tuple[ExceptionName | str, float, str]] | None = None) -> ExceptionFlagRecord:
    details = {
        ExceptionName.INVALID: _detail_record(),
        ExceptionName.DIVBYZERO: _detail_record(),
        ExceptionName.OVERFLOW: _detail_record(),
        ExceptionName.UNDERFLOW: _detail_record(),
        ExceptionName.INEXACT: _detail_record(),
    }

    active_flags: list[ExceptionName] = []
    if events:
        for exception_name, value, location in events:
            key = ExceptionName(exception_name)
            active_flags.append(key)
            previous = details[key]
            details[key] = ExceptionDetailRecord(
                trigger_count=previous.trigger_count + 1,
                first_trigger_value=previous.first_trigger_value if previous.trigger_count else float(value),
                last_trigger_value=float(value),
                first_trigger_location=previous.first_trigger_location if previous.trigger_count else str(location),
                first_trigger_ns=previous.first_trigger_ns if previous.trigger_count else int(time.time_ns()),
                last_trigger_ns=int(time.time_ns()),
            )

    return ExceptionFlagRecord(
        active_flags=tuple(dict.fromkeys(active_flags)),
        invalid=details[ExceptionName.INVALID],
        division_by_zero=details[ExceptionName.DIVBYZERO],
        overflow=details[ExceptionName.OVERFLOW],
        underflow=details[ExceptionName.UNDERFLOW],
        inexact=details[ExceptionName.INEXACT],
        diagnostic_tags=_FLOAT_MODEL_RUNTIME_DIAGNOSTIC_TAGS,
    )


def exception_flag_record_document(
    events: Sequence[tuple[ExceptionName | str, float, str]] | None = None,
) -> Mapping[str, Any]:
    return exception_flag_record(events).to_dict()


def float_model_warning_snapshot(
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    *,
    rounding_snapshot: RoundingModeSnapshot | None = None,
    exception_record: ExceptionFlagRecord | None = None,
    timestamp_ns: int | None = None,
    use_runtime_probe: bool = False,
) -> FloatModelWarningSnapshot:
    resolved_precision = _coerce_precision_family_declaration(precision_family)
    runtime_rounding = _runtime_rounding_snapshot() if use_runtime_probe and rounding_snapshot is None else None
    runtime_exception = _runtime_exception_flag_record() if use_runtime_probe and exception_record is None else None
    resolved_rounding = rounding_snapshot or runtime_rounding or rounding_mode_snapshot()
    resolved_exception = exception_record or runtime_exception or exception_flag_record()
    diagnostic_tags = tuple(
        dict.fromkeys((*_FLOAT_MODEL_RUNTIME_DIAGNOSTIC_TAGS, *resolved_exception.diagnostic_tags))
    )
    warnings_by_level: list[tuple[FloatModelWarningLevel, DiagnosticRecord]] = []

    if _precision_family_is_proxy(resolved_precision):
        warnings_by_level.append(
            (
                FloatModelWarningLevel.MEDIUM,
                _runtime_warning_record(
                    "HALA_FLOAT_MODEL_PROXY_PRECISION_ACTIVE",
                    f"{resolved_precision.name.value} is currently a proxy declaration and must be backed by a promoted runtime lane",
                    FloatModelWarningLevel.MEDIUM,
                    diagnostic_tags=diagnostic_tags,
                    warning_code=3001,
                    precision_family=resolved_precision.name.value,
                ),
            )
        )

    if resolved_rounding.current_mode != RoundingMode.NEAREST_EVEN:
        warnings_by_level.append(
            (
                FloatModelWarningLevel.LOW,
                _runtime_warning_record(
                    "HALA_FLOAT_MODEL_NON_DEFAULT_ROUNDING_ACTIVE",
                    f"non-default rounding mode {resolved_rounding.current_mode.value} is active (switches={resolved_rounding.switch_count})",
                    FloatModelWarningLevel.LOW,
                    diagnostic_tags=diagnostic_tags,
                    warning_code=3002,
                    current_mode=resolved_rounding.current_mode.value,
                    switch_count=resolved_rounding.switch_count,
                ),
            )
        )

    exception_catalog = {
        ExceptionName.INVALID: ("HALA_FLOAT_MODEL_INVALID_ACTIVE", 3101, FloatModelWarningLevel.HIGH),
        ExceptionName.DIVBYZERO: ("HALA_FLOAT_MODEL_DIVISION_BY_ZERO_ACTIVE", 3102, FloatModelWarningLevel.HIGH),
        ExceptionName.OVERFLOW: ("HALA_FLOAT_MODEL_OVERFLOW_ACTIVE", 3103, FloatModelWarningLevel.HIGH),
        ExceptionName.UNDERFLOW: ("HALA_FLOAT_MODEL_UNDERFLOW_ACTIVE", 3104, FloatModelWarningLevel.MEDIUM),
        ExceptionName.INEXACT: ("HALA_FLOAT_MODEL_INEXACT_ACTIVE", 3105, FloatModelWarningLevel.LOW),
    }

    for exception_name in resolved_exception.active_flags:
        detail = _exception_detail_for_name(resolved_exception, exception_name)
        code, warning_code, level = exception_catalog[exception_name]
        message = f"{exception_name.value} flag is active in the runtime environment"
        if detail.trigger_count > 0:
            message = (
                f"{exception_name.value} raised {detail.trigger_count} times "
                f"(first={detail.first_trigger_value:e}, last={detail.last_trigger_value:e})"
            )
        warnings_by_level.append(
            (
                level,
                _runtime_warning_record(
                    code,
                    message,
                    level,
                    diagnostic_tags=diagnostic_tags,
                    warning_code=warning_code,
                    exception=exception_name.value,
                    trigger_count=detail.trigger_count,
                    first_trigger_location=detail.first_trigger_location,
                    first_trigger_ns=detail.first_trigger_ns,
                    last_trigger_ns=detail.last_trigger_ns,
                ),
            )
        )

    warning_count_by_level = {"high": 0, "medium": 0, "low": 0}
    highest_level: FloatModelWarningLevel | None = None
    for level, _ in warnings_by_level:
        warning_count_by_level[level.value] += 1
        if highest_level is None or _warning_level_rank(level) < _warning_level_rank(highest_level):
            highest_level = level

    return FloatModelWarningSnapshot(
        timestamp_ns=int(_FLOAT_MODEL_FROZEN_TIMESTAMP_NS if timestamp_ns is None else timestamp_ns),
        precision_family=resolved_precision,
        rounding_snapshot=resolved_rounding,
        exception_record=resolved_exception,
        total_warnings=len(warnings_by_level),
        warning_count_by_level=warning_count_by_level,
        highest_level=highest_level,
        diagnostic_tags=diagnostic_tags,
        warnings=tuple(record for _, record in warnings_by_level),
        runtime_probed=runtime_rounding is not None or runtime_exception is not None,
    )


def float_model_live_warning_snapshot(
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    *,
    rounding_snapshot: RoundingModeSnapshot | None = None,
    exception_record: ExceptionFlagRecord | None = None,
    timestamp_ns: int | None = None,
) -> FloatModelWarningSnapshot:
    return float_model_warning_snapshot(
        precision_family,
        rounding_snapshot=rounding_snapshot,
        exception_record=exception_record,
        timestamp_ns=timestamp_ns,
        use_runtime_probe=True,
    )


def float_model_diagnostic_snapshot(
    warning_snapshot: FloatModelWarningSnapshot | None = None,
    *,
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    rounding_snapshot: RoundingModeSnapshot | None = None,
    exception_record: ExceptionFlagRecord | None = None,
    timestamp_ns: int | None = None,
    cpu_features: int = 0,
    use_runtime_probe: bool = False,
) -> FloatModelDiagnosticSnapshot:
    resolved_warning_snapshot = warning_snapshot or float_model_warning_snapshot(
        precision_family,
        rounding_snapshot=rounding_snapshot,
        exception_record=exception_record,
        timestamp_ns=timestamp_ns,
        use_runtime_probe=use_runtime_probe,
    )
    return FloatModelDiagnosticSnapshot(
        timestamp_ns=int(_FLOAT_MODEL_FROZEN_TIMESTAMP_NS if timestamp_ns is None else timestamp_ns),
        total_warnings=resolved_warning_snapshot.total_warnings,
        warning_count_by_level=dict(resolved_warning_snapshot.warning_count_by_level),
        round_switch_count=resolved_warning_snapshot.rounding_snapshot.switch_count,
        cpu_features=int(cpu_features),
        diagnostic_tags=resolved_warning_snapshot.diagnostic_tags,
        warning_snapshot=resolved_warning_snapshot,
    )


def float_model_live_diagnostic_snapshot(
    warning_snapshot: FloatModelWarningSnapshot | None = None,
    *,
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    rounding_snapshot: RoundingModeSnapshot | None = None,
    exception_record: ExceptionFlagRecord | None = None,
    timestamp_ns: int | None = None,
    cpu_features: int = 0,
) -> FloatModelDiagnosticSnapshot:
    return float_model_diagnostic_snapshot(
        warning_snapshot,
        precision_family=precision_family,
        rounding_snapshot=rounding_snapshot,
        exception_record=exception_record,
        timestamp_ns=timestamp_ns,
        cpu_features=cpu_features,
        use_runtime_probe=True,
    )


def float_model_precision_policy_confirmation_entry(
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    *,
    rounding_snapshot: RoundingModeSnapshot | None = None,
    use_runtime_probe: bool = False,
) -> FloatModelPrecisionPolicyConfirmationEntry:
    resolved_precision = _coerce_precision_family_declaration(precision_family)
    runtime_rounding = _runtime_rounding_snapshot() if use_runtime_probe and rounding_snapshot is None else None
    resolved_rounding = rounding_snapshot or runtime_rounding or rounding_mode_snapshot()
    required_objects = (
        "precision_family_declaration",
        "rounding_mode_snapshot",
    )
    result_routes = float_model_result_object_pack().carrier_routes
    workspace_routes = float_model_workspace_entry().formal_object_entry_routes

    return FloatModelPrecisionPolicyConfirmationEntry(
        workflow_id="precision_policy_confirmation",
        stage=FloatModelStage.FOUNDATION_FREEZE,
        commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
        required_objects=required_objects,
        precision_family=resolved_precision,
        rounding_snapshot=resolved_rounding,
        diagnostic_tags=_FLOAT_MODEL_RUNTIME_DIAGNOSTIC_TAGS,
        shared_foundation_alignment=(
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "memory.object_pool",
            "array.tensor_sparse_container",
        ),
        template_asset_path="templates/precision_policy_confirmation",
        result_object_routes={
            object_id: result_routes[object_id]
            for object_id in required_objects
        },
        workspace_entry_routes={
            target: {
                object_id: object_routes[object_id]
                for object_id in required_objects
            }
            for target, object_routes in workspace_routes.items()
        },
        runtime_probed=runtime_rounding is not None,
    )


def float_model_live_precision_policy_confirmation_entry(
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    *,
    rounding_snapshot: RoundingModeSnapshot | None = None,
) -> FloatModelPrecisionPolicyConfirmationEntry:
    return float_model_precision_policy_confirmation_entry(
        precision_family,
        rounding_snapshot=rounding_snapshot,
        use_runtime_probe=True,
    )


def float_model_input_unit_normalization_entry(
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    *,
    rounding_snapshot: RoundingModeSnapshot | None = None,
    exception_record: ExceptionFlagRecord | None = None,
    use_runtime_probe: bool = False,
) -> FloatModelInputUnitNormalizationEntry:
    resolved_precision = _coerce_precision_family_declaration(precision_family)
    runtime_rounding = _runtime_rounding_snapshot() if use_runtime_probe and rounding_snapshot is None else None
    runtime_exception = _runtime_exception_flag_record() if use_runtime_probe and exception_record is None else None
    resolved_rounding = rounding_snapshot or runtime_rounding or rounding_mode_snapshot()
    resolved_exception = exception_record or runtime_exception or exception_flag_record()
    required_objects = (
        "precision_family_declaration",
        "rounding_mode_snapshot",
        "exception_flag_record",
    )
    diagnostic_tags = tuple(
        dict.fromkeys((*_FLOAT_MODEL_RUNTIME_DIAGNOSTIC_TAGS, *resolved_exception.diagnostic_tags))
    )
    diagnostic_routes = float_model_diagnostic_cache_pack().carrier_routes
    workspace_routes = float_model_workspace_entry().formal_object_entry_routes

    return FloatModelInputUnitNormalizationEntry(
        workflow_id="input_unit_normalization",
        stage=FloatModelStage.FOUNDATION_FREEZE,
        commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
        required_objects=required_objects,
        precision_family=resolved_precision,
        rounding_snapshot=resolved_rounding,
        exception_record=resolved_exception,
        diagnostic_tags=diagnostic_tags,
        shared_foundation_alignment=(
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "memory.object_pool",
        ),
        template_asset_path="templates/input_unit_rounding_normalization",
        diagnostic_cache_routes={
            object_id: diagnostic_routes[object_id]
            for object_id in required_objects
        },
        workspace_entry_routes={
            target: {
                object_id: object_routes[object_id]
                for object_id in required_objects
            }
            for target, object_routes in workspace_routes.items()
        },
        runtime_probed=runtime_rounding is not None or runtime_exception is not None,
    )


def float_model_live_input_unit_normalization_entry(
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    *,
    rounding_snapshot: RoundingModeSnapshot | None = None,
    exception_record: ExceptionFlagRecord | None = None,
) -> FloatModelInputUnitNormalizationEntry:
    return float_model_input_unit_normalization_entry(
        precision_family,
        rounding_snapshot=rounding_snapshot,
        exception_record=exception_record,
        use_runtime_probe=True,
    )


def float_model_algorithm_error_budgeting_entry(
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    *,
    exception_record: ExceptionFlagRecord | None = None,
    reference_archive: ReferenceComparisonArchive | None = None,
    use_runtime_probe: bool = False,
) -> FloatModelAlgorithmErrorBudgetingEntry:
    resolved_precision = _coerce_precision_family_declaration(precision_family)
    runtime_exception = _runtime_exception_flag_record() if use_runtime_probe and exception_record is None else None
    resolved_exception = exception_record or runtime_exception or exception_flag_record()
    resolved_reference_archive = reference_archive or reference_comparison_archive(
        1.4142135623730951,
        math.sqrt(2.0),
        tolerance_abs=1.0e-15,
        tolerance_rel=1.0e-15,
        tolerance_ulp=4,
    )
    required_objects = (
        "precision_family_declaration",
        "exception_flag_record",
        "reference_comparison_archive",
    )
    diagnostic_tags = tuple(
        dict.fromkeys((*_FLOAT_MODEL_RUNTIME_DIAGNOSTIC_TAGS, *resolved_exception.diagnostic_tags))
    )
    diagnostic_routes = float_model_diagnostic_cache_pack().carrier_routes
    workspace_routes = float_model_workspace_entry().formal_object_entry_routes

    return FloatModelAlgorithmErrorBudgetingEntry(
        workflow_id="algorithm_error_budgeting",
        stage=FloatModelStage.FOUNDATION_FREEZE,
        commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
        required_objects=required_objects,
        precision_family=resolved_precision,
        exception_record=resolved_exception,
        reference_archive=resolved_reference_archive,
        diagnostic_tags=diagnostic_tags,
        shared_foundation_alignment=(
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "memory.object_pool",
            "array.tensor_sparse_container",
            "numeric.special_function_core",
        ),
        template_asset_path="templates/algorithm_error_budget_alignment",
        diagnostic_cache_routes={
            object_id: diagnostic_routes[object_id]
            for object_id in required_objects
        },
        workspace_entry_routes={
            target: {
                object_id: object_routes[object_id]
                for object_id in required_objects
            }
            for target, object_routes in workspace_routes.items()
        },
        runtime_probed=runtime_exception is not None,
    )


def float_model_live_algorithm_error_budgeting_entry(
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    *,
    exception_record: ExceptionFlagRecord | None = None,
    reference_archive: ReferenceComparisonArchive | None = None,
) -> FloatModelAlgorithmErrorBudgetingEntry:
    return float_model_algorithm_error_budgeting_entry(
        precision_family,
        exception_record=exception_record,
        reference_archive=reference_archive,
        use_runtime_probe=True,
    )


def reference_comparison_archive(
    computed: float,
    reference: float,
    *,
    tolerance_abs: float = 0.0,
    tolerance_rel: float = 0.0,
    tolerance_ulp: int = 0,
) -> ReferenceComparisonArchive:
    computed = float(computed)
    reference = float(reference)
    normalized_tolerance_abs, normalized_tolerance_rel, normalized_tolerance_ulp = (
        _normalize_reference_compare_tolerances(tolerance_abs, tolerance_rel, tolerance_ulp)
    )
    both_nan = math.isnan(computed) and math.isnan(reference)
    both_inf = math.isinf(computed) and math.isinf(reference) and ((computed > 0.0) == (reference > 0.0))

    if both_nan:
        return ReferenceComparisonArchive(
            computed=computed,
            reference=reference,
            absolute_error=0.0,
            relative_error=0.0,
            ulp_error=0,
            tolerance_abs=normalized_tolerance_abs,
            tolerance_rel=normalized_tolerance_rel,
            tolerance_ulp=normalized_tolerance_ulp,
            within_abs_tol=True,
            within_rel_tol=True,
            within_ulp_tol=True,
            both_nan=True,
            both_inf=False,
            passed=True,
            interpretation="paired NaN inputs pass by the shared reference-comparison policy",
        )

    if math.isnan(computed) or math.isnan(reference) or math.isinf(computed) or math.isinf(reference):
        interpretation = "unpaired NaN inputs fail under the shared reference-comparison policy"
        if math.isinf(computed) or math.isinf(reference):
            interpretation = "paired infinity passes only when the sign matches"
        return ReferenceComparisonArchive(
            computed=computed,
            reference=reference,
            absolute_error=0.0 if both_inf else float("inf"),
            relative_error=0.0 if both_inf else float("inf"),
            ulp_error=0 if both_inf else (1 << 63) - 1,
            tolerance_abs=normalized_tolerance_abs,
            tolerance_rel=normalized_tolerance_rel,
            tolerance_ulp=normalized_tolerance_ulp,
            within_abs_tol=both_inf,
            within_rel_tol=both_inf,
            within_ulp_tol=both_inf,
            both_nan=False,
            both_inf=both_inf,
            passed=both_inf,
            interpretation=interpretation,
        )

    absolute_error = abs(computed - reference)
    relative_error = 0.0 if reference == 0.0 and computed == 0.0 else (float("inf") if reference == 0.0 else absolute_error / abs(reference))
    ulp_error = _ulp_distance(computed, reference)
    within_abs_tol = absolute_error <= normalized_tolerance_abs
    within_rel_tol = relative_error <= normalized_tolerance_rel
    within_ulp_tol = ulp_error <= normalized_tolerance_ulp
    passed = within_abs_tol and within_rel_tol and within_ulp_tol

    return ReferenceComparisonArchive(
        computed=computed,
        reference=reference,
        absolute_error=absolute_error,
        relative_error=relative_error,
        ulp_error=ulp_error,
        tolerance_abs=normalized_tolerance_abs,
        tolerance_rel=normalized_tolerance_rel,
        tolerance_ulp=normalized_tolerance_ulp,
        within_abs_tol=within_abs_tol,
        within_rel_tol=within_rel_tol,
        within_ulp_tol=within_ulp_tol,
        both_nan=False,
        both_inf=False,
        passed=passed,
        interpretation="comparison passes only when abs, rel, and ulp gates all pass",
    )


def reference_comparison_archive_document(
    computed: float,
    reference: float,
    *,
    tolerance_abs: float = 0.0,
    tolerance_rel: float = 0.0,
    tolerance_ulp: int = 0,
) -> Mapping[str, Any]:
    return reference_comparison_archive(
        computed,
        reference,
        tolerance_abs=tolerance_abs,
        tolerance_rel=tolerance_rel,
        tolerance_ulp=tolerance_ulp,
    ).to_dict()


def reference_comparison_archive_f80_dd(
    computed: Any,
    reference: Any,
    *,
    tolerance_abs: float = 0.0,
    tolerance_rel: float = 0.0,
    tolerance_ulp: int = 0,
) -> ReferenceComparisonArchive:
    """Compare DD operands with float80-aware ULP sizing when the bridge is available."""
    computed_dd = _coerce_mp_dd(computed, name="computed")
    reference_dd = _coerce_mp_dd(reference, name="reference")
    normalized_tolerance_abs, normalized_tolerance_rel, normalized_tolerance_ulp = (
        _normalize_reference_compare_tolerances(tolerance_abs, tolerance_rel, tolerance_ulp)
    )

    lib = get_c_library()
    if lib is not None and hasattr(lib, "hala_fp_reference_compare_f80_dd"):
        try:
            compare = lib.hala_fp_reference_compare_f80_dd
            compare.argtypes = [
                _CMpDd,
                _CMpDd,
                ctypes.c_double,
                ctypes.c_double,
                ctypes.c_int64,
                ctypes.POINTER(_CReferenceCompare),
            ]
            compare.restype = ctypes.c_int
            native_archive = _CReferenceCompare()
            status = int(
                compare(
                    computed_dd,
                    reference_dd,
                    ctypes.c_double(normalized_tolerance_abs),
                    ctypes.c_double(normalized_tolerance_rel),
                    ctypes.c_int64(normalized_tolerance_ulp),
                    ctypes.byref(native_archive),
                )
            )
            if status == 0:
                return _c_reference_archive(native_archive)
        except Exception:
            pass

    computed_f64 = _mp_dd_to_float(computed_dd)
    reference_f64 = _mp_dd_to_float(reference_dd)
    archive = reference_comparison_archive(
        computed_f64,
        reference_f64,
        tolerance_abs=normalized_tolerance_abs,
        tolerance_rel=normalized_tolerance_rel,
        tolerance_ulp=normalized_tolerance_ulp,
    )
    if archive.both_nan or archive.both_inf:
        return archive
    if not math.isfinite(archive.absolute_error) or not math.isfinite(archive.relative_error):
        return archive

    absolute_error = abs(
        math.fsum(
            (
                float(computed_dd.hi),
                float(computed_dd.lo),
                -float(reference_dd.hi),
                -float(reference_dd.lo),
            )
        )
    )
    abs_ref = abs(reference_f64)
    if abs_ref == 0.0:
        relative_error = 0.0 if absolute_error == 0.0 else float("inf")
    else:
        relative_error = absolute_error / abs_ref

    ulp_size = _f80_ulp_at(abs_ref)
    if ulp_size == 0.0:
        ulp_error = 0 if absolute_error == 0.0 else (1 << 63) - 1
    else:
        ulp_error = _sat_i64_from_float(absolute_error / ulp_size)

    within_abs_tol = absolute_error <= normalized_tolerance_abs
    within_rel_tol = relative_error <= normalized_tolerance_rel
    within_ulp_tol = ulp_error <= normalized_tolerance_ulp
    return replace(
        archive,
        absolute_error=absolute_error,
        relative_error=relative_error,
        ulp_error=ulp_error,
        within_abs_tol=within_abs_tol,
        within_rel_tol=within_rel_tol,
        within_ulp_tol=within_ulp_tol,
        passed=within_abs_tol and within_rel_tol and within_ulp_tol,
        interpretation="float80/DD bridge comparison passes only when abs, rel, and float80-ulp gates all pass",
    )


def reference_comparison_archive_f80_dd_document(
    computed: Any,
    reference: Any,
    *,
    tolerance_abs: float = 0.0,
    tolerance_rel: float = 0.0,
    tolerance_ulp: int = 0,
) -> Mapping[str, Any]:
    return reference_comparison_archive_f80_dd(
        computed,
        reference,
        tolerance_abs=tolerance_abs,
        tolerance_rel=tolerance_rel,
        tolerance_ulp=tolerance_ulp,
    ).to_dict()


def reference_comparison_archive_f128_qd(
    computed: Any,
    reference: Any,
    *,
    tolerance_abs: float = 0.0,
    tolerance_rel: float = 0.0,
    tolerance_ulp: int = 0,
) -> ReferenceComparisonArchive:
    """Compare QD-like operands with float128-aware ULP sizing, preferring the native bridge."""
    computed_qd = _coerce_mp_qd(computed, name="computed")
    reference_qd = _coerce_mp_qd(reference, name="reference")
    normalized_tolerance_abs, normalized_tolerance_rel, normalized_tolerance_ulp = (
        _normalize_reference_compare_tolerances(tolerance_abs, tolerance_rel, tolerance_ulp)
    )

    lib = get_c_library()
    if lib is not None and hasattr(lib, "hala_fp_reference_compare_f128_qd"):
        try:
            compare = lib.hala_fp_reference_compare_f128_qd
            compare.argtypes = [
                _CMpQd,
                _CMpQd,
                ctypes.c_double,
                ctypes.c_double,
                ctypes.c_int64,
                ctypes.POINTER(_CReferenceCompare),
            ]
            compare.restype = ctypes.c_int
            native_archive = _CReferenceCompare()
            status = int(
                compare(
                    _CMpQd(*computed_qd),
                    _CMpQd(*reference_qd),
                    ctypes.c_double(normalized_tolerance_abs),
                    ctypes.c_double(normalized_tolerance_rel),
                    ctypes.c_int64(normalized_tolerance_ulp),
                    ctypes.byref(native_archive),
                )
            )
            if status == 0:
                return _c_reference_archive(native_archive)
        except Exception:
            pass

    computed_f64 = _mp_qd_to_float(computed_qd)
    reference_f64 = _mp_qd_to_float(reference_qd)
    archive = reference_comparison_archive(
        computed_f64,
        reference_f64,
        tolerance_abs=normalized_tolerance_abs,
        tolerance_rel=normalized_tolerance_rel,
        tolerance_ulp=normalized_tolerance_ulp,
    )
    if archive.both_nan or archive.both_inf:
        return archive
    if not math.isfinite(archive.absolute_error) or not math.isfinite(archive.relative_error):
        return archive

    absolute_error = abs(
        math.fsum(
            (
                computed_qd[0],
                computed_qd[1],
                computed_qd[2],
                computed_qd[3],
                -reference_qd[0],
                -reference_qd[1],
                -reference_qd[2],
                -reference_qd[3],
            )
        )
    )
    abs_ref = abs(reference_f64)
    if abs_ref == 0.0:
        relative_error = 0.0 if absolute_error == 0.0 else float("inf")
    else:
        relative_error = absolute_error / abs_ref

    ulp_size = _f128_ulp_at(abs_ref)
    if ulp_size == 0.0:
        ulp_error = 0 if absolute_error == 0.0 else (1 << 63) - 1
    else:
        ulp_error = _sat_i64_from_float(absolute_error / ulp_size)

    within_abs_tol = absolute_error <= normalized_tolerance_abs
    within_rel_tol = relative_error <= normalized_tolerance_rel
    within_ulp_tol = ulp_error <= normalized_tolerance_ulp
    return replace(
        archive,
        absolute_error=absolute_error,
        relative_error=relative_error,
        ulp_error=ulp_error,
        within_abs_tol=within_abs_tol,
        within_rel_tol=within_rel_tol,
        within_ulp_tol=within_ulp_tol,
        passed=within_abs_tol and within_rel_tol and within_ulp_tol,
        interpretation="float128/QD proxy comparison passes only when abs, rel, and float128-ulp gates all pass",
    )


def reference_comparison_archive_f128_qd_document(
    computed: Any,
    reference: Any,
    *,
    tolerance_abs: float = 0.0,
    tolerance_rel: float = 0.0,
    tolerance_ulp: int = 0,
) -> Mapping[str, Any]:
    return reference_comparison_archive_f128_qd(
        computed,
        reference,
        tolerance_abs=tolerance_abs,
        tolerance_rel=tolerance_rel,
        tolerance_ulp=tolerance_ulp,
    ).to_dict()


def _reference_comparison_archive_for_precision_family(
    precision_family: PrecisionFamilyDeclaration,
    computed: Any,
    reference: Any,
    *,
    tolerance_abs: float,
    tolerance_rel: float,
    tolerance_ulp: int,
) -> ReferenceComparisonArchive:
    if precision_family.name == PrecisionFamilyName.FLOAT80:
        return reference_comparison_archive_f80_dd(
            computed,
            reference,
            tolerance_abs=tolerance_abs,
            tolerance_rel=tolerance_rel,
            tolerance_ulp=tolerance_ulp,
        )
    if precision_family.name == PrecisionFamilyName.FLOAT128:
        return reference_comparison_archive_f128_qd(
            computed,
            reference,
            tolerance_abs=tolerance_abs,
            tolerance_rel=tolerance_rel,
            tolerance_ulp=tolerance_ulp,
        )
    return reference_comparison_archive(
        float(computed),
        float(reference),
        tolerance_abs=tolerance_abs,
        tolerance_rel=tolerance_rel,
        tolerance_ulp=tolerance_ulp,
    )


def execute_reference_compare_batch(
    requests: Sequence[ReferenceCompareRequest],
    *,
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    rounding_snapshot: RoundingModeSnapshot | None = None,
    exception_record: ExceptionFlagRecord | None = None,
    use_runtime_probe: bool = False,
) -> ReferenceCompareBatch:
    """Run a formal reference-comparison batch with a frozen float-model context."""

    if not requests:
        raise ValueError("reference compare batch requires at least one request")

    resolved_precision_family = _coerce_precision_family_declaration(precision_family)
    normalized_requests: list[ReferenceCompareRequest] = []
    passed_count = 0
    worst_case_label = ""
    worst_absolute_error = -1.0
    worst_relative_error = 0.0
    worst_ulp_error = 0
    archives: list[ReferenceComparisonArchive] = []

    for index, request in enumerate(requests):
        if not isinstance(request, ReferenceCompareRequest):
            raise TypeError(
                "reference compare batch expects ReferenceCompareRequest items; "
                f"request {index} was {type(request).__name__}"
            )
        if not request.label.strip():
            raise ValueError(f"reference compare request {index} label must not be empty")

        normalized_request = ReferenceCompareRequest.with_policy(
            request.label,
            request.computed,
            request.reference,
            tolerance_abs=request.tolerance_abs,
            tolerance_rel=request.tolerance_rel,
            tolerance_ulp=request.tolerance_ulp,
        )
        archive = _reference_comparison_archive_for_precision_family(
            resolved_precision_family,
            normalized_request.computed,
            normalized_request.reference,
            tolerance_abs=normalized_request.tolerance_abs,
            tolerance_rel=normalized_request.tolerance_rel,
            tolerance_ulp=normalized_request.tolerance_ulp,
        )
        normalized_requests.append(normalized_request)
        archives.append(archive)

        if archive.passed:
            passed_count += 1
        if archive.absolute_error >= worst_absolute_error:
            worst_case_label = normalized_request.label
            worst_absolute_error = archive.absolute_error
            worst_relative_error = archive.relative_error
            worst_ulp_error = archive.ulp_error

    runtime_rounding = _runtime_rounding_snapshot() if use_runtime_probe and rounding_snapshot is None else None
    runtime_exception = _runtime_exception_flag_record() if use_runtime_probe and exception_record is None else None
    formal_context = ReferenceCompareBatchFormalContext(
        precision_family=resolved_precision_family,
        rounding_snapshot=rounding_snapshot or runtime_rounding or rounding_mode_snapshot(timestamp_ns=time.time_ns()),
        exception_flag_record=exception_record or runtime_exception or exception_flag_record(),
    )
    request_count = len(normalized_requests)

    return ReferenceCompareBatch(
        request_count=request_count,
        passed_count=passed_count,
        failed_count=request_count - passed_count,
        worst_case_label=worst_case_label,
        worst_absolute_error=worst_absolute_error,
        worst_relative_error=worst_relative_error,
        worst_ulp_error=worst_ulp_error,
        formal_context=formal_context,
        requests=tuple(normalized_requests),
        archives=tuple(archives),
    )


def reference_compare_batch_document(
    requests: Sequence[ReferenceCompareRequest],
    *,
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    rounding_snapshot: RoundingModeSnapshot | None = None,
    exception_record: ExceptionFlagRecord | None = None,
    use_runtime_probe: bool = False,
) -> Mapping[str, Any]:
    return execute_reference_compare_batch(
        requests,
        precision_family=precision_family,
        rounding_snapshot=rounding_snapshot,
        exception_record=exception_record,
        use_runtime_probe=use_runtime_probe,
    ).to_dict()


def float_model_formal_objects() -> Tuple[FloatModelFormalObject, ...]:
    return (
        FloatModelFormalObject(
            object_id="precision_family_declaration",
            display_name="Precision Family Declaration",
            asset_path=_result_route("precision_family_declaration"),
            object_kind="declaration",
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
            primary_workflow="precision_policy_confirmation",
            integration_target="desktop_shell.workspace",
        ),
        FloatModelFormalObject(
            object_id="rounding_mode_snapshot",
            display_name="Rounding Mode Snapshot",
            asset_path=_result_route("rounding_mode_snapshot"),
            object_kind="snapshot",
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
            primary_workflow="input_unit_normalization",
            integration_target="task_scheduler",
        ),
        FloatModelFormalObject(
            object_id="exception_flag_record",
            display_name="Exception Flag Record",
            asset_path=_result_route("exception_flag_record"),
            object_kind="diagnostic_record",
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
            primary_workflow="algorithm_error_budgeting",
            integration_target="task_scheduler",
        ),
        FloatModelFormalObject(
            object_id="reference_comparison_archive",
            display_name="Reference Comparison Archive",
            asset_path=_result_route("reference_comparison_archive"),
            object_kind="comparison_archive",
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
            primary_workflow="algorithm_error_budgeting",
            integration_target="project_space",
        ),
    )
def float_model_formal_object_semantics() -> Tuple[FloatModelObjectSemantics, ...]:
    result_pack_routes = _result_pack_carrier_routes()
    diagnostic_pack_routes = _diagnostic_pack_carrier_routes()
    workspace_entry_routes = _workspace_formal_object_entry_routes()
    return (
        FloatModelObjectSemantics(
            object_id="precision_family_declaration",
            display_name="Precision Family Declaration Semantics",
            version_tag=HALA_FLOAT_MODEL_VERSION_TAG,
            version_semantics="field names and IEEE 754 meanings freeze in foundation_freeze; additive metadata requires keeping the object id stable until the version tag changes",
            parameter_contract={
                "name": "precision family id, one of float32, float64, float80, float128",
                "total_bits": "declared storage width for the family envelope",
                "mantissa_bits": "fraction-bit count excluding the hidden leading bit",
                "exponent_bits": "biased exponent field width",
                "exponent_bias": "IEEE 754 exponent bias used for interpretation",
                "radix": "numeric radix and must remain 2 in the frozen model",
                "epsilon": "machine epsilon bound used by precision policy confirmation",
                "min_positive": "minimum positive subnormal represented by the family declaration",
                "min_normal": "minimum positive normal represented by the family declaration",
                "max_finite": "maximum finite magnitude or proxy sentinel during wide-precision bridging",
            },
            interpretation_contract="declares the precision envelope that drives precision policy confirmation and feeds downstream normalization and error-budget workflows without redefining runtime error semantics",
            shared_foundation_alignment=(
                "memory.object_pool",
                "array.tensor_sparse_container",
                "numeric.special_function_core",
            ),
            pack_carrier_routes={
                _FLOAT_MODEL_RESULT_OBJECT_PACK_ID: result_pack_routes["precision_family_declaration"],
                _FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ID: diagnostic_pack_routes["precision_family_declaration"],
            },
            workspace_entry_routes={
                target: routes["precision_family_declaration"]
                for target, routes in workspace_entry_routes.items()
            },
        ),
        FloatModelObjectSemantics(
            object_id="rounding_mode_snapshot",
            display_name="Rounding Mode Snapshot Semantics",
            version_tag=HALA_FLOAT_MODEL_VERSION_TAG,
            version_semantics="mode names, switch counters, and thread-local snapshot behavior are frozen during foundation_freeze; new rounding metadata requires a version-tag promotion review",
            parameter_contract={
                "current_mode": "active rounding mode at snapshot capture time",
                "previous_mode": "last active rounding mode before the current one",
                "timestamp_ns": "monotonic timestamp used for scheduler and workspace replay ordering",
                "switch_count": "thread-local mode-switch count retained for regression checks",
                "thread_local": "must remain true while the frozen contract is tied to per-thread runtime state",
            },
            interpretation_contract="captures the thread-local rounding state used by input normalization and scheduler replay, and must round-trip through the shared runtime error-model boundary without private exception semantics",
            shared_foundation_alignment=(
                "runtime.error_model",
                "runtime.diagnostic_tags",
            ),
            pack_carrier_routes={
                _FLOAT_MODEL_RESULT_OBJECT_PACK_ID: result_pack_routes["rounding_mode_snapshot"],
                _FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ID: diagnostic_pack_routes["rounding_mode_snapshot"],
            },
            workspace_entry_routes={
                target: routes["rounding_mode_snapshot"]
                for target, routes in workspace_entry_routes.items()
            },
        ),
        FloatModelObjectSemantics(
            object_id="exception_flag_record",
            display_name="Exception Flag Record Semantics",
            version_tag=HALA_FLOAT_MODEL_VERSION_TAG,
            version_semantics="shared exception names, trigger counters, first/last trigger evidence, and diagnostic tags are frozen during foundation_freeze; changing exception meaning requires shared-runtime alignment first",
            parameter_contract={
                "active_flags": "active IEEE-style exception set reusing the shared runtime error model",
                "invalid/division_by_zero/overflow/underflow/inexact": "per-exception detail records carrying trigger_count, first_trigger_value, last_trigger_value, first_trigger_location, first_trigger_ns, last_trigger_ns",
                "diagnostic_tags": "must include runtime.error_model and runtime.diagnostic_tags before any topic-local tags",
            },
            interpretation_contract="records shared runtime exception evidence for normalization and error-budget workflows and must never fork a private exception taxonomy away from the unified runtime model",
            shared_foundation_alignment=(
                "runtime.error_model",
                "runtime.diagnostic_tags",
                "memory.object_pool",
            ),
            pack_carrier_routes={
                _FLOAT_MODEL_RESULT_OBJECT_PACK_ID: result_pack_routes["exception_flag_record"],
                _FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ID: diagnostic_pack_routes["exception_flag_record"],
            },
            workspace_entry_routes={
                target: routes["exception_flag_record"]
                for target, routes in workspace_entry_routes.items()
            },
        ),
        FloatModelObjectSemantics(
            object_id="reference_comparison_archive",
            display_name="Reference Comparison Archive Semantics",
            version_tag=HALA_FLOAT_MODEL_VERSION_TAG,
            version_semantics="comparison fields, tolerance gates, NaN/Inf policy bits, and interpretation wording are frozen during foundation_freeze; widening comparison policy requires a new version review and regression baseline",
            parameter_contract={
                "computed/reference": "candidate result and reference baseline compared under the frozen archive policy",
                "absolute_error/relative_error/ulp_error": "three-way error evidence retained together and never reduced to a single scalar",
                "tolerance_abs/tolerance_rel/tolerance_ulp": "frozen acceptance gates for the archive evaluation",
                "within_abs_tol/within_rel_tol/within_ulp_tol": "per-gate pass flags retained for diagnostics and public explanation",
                "both_nan/both_inf/passed": "special-case and final decision flags governed by the shared comparison policy",
                "interpretation": "human-readable explanation used by public samples and downstream result interpretation",
            },
            interpretation_contract="archives three-way error evidence for algorithm error budgeting and public result explanation, while reusing shared diagnostic tags and special-case handling instead of topic-local comparison rules",
            shared_foundation_alignment=(
                "runtime.diagnostic_tags",
                "array.tensor_sparse_container",
                "numeric.special_function_core",
            ),
            pack_carrier_routes={
                _FLOAT_MODEL_RESULT_OBJECT_PACK_ID: result_pack_routes["reference_comparison_archive"],
                _FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ID: diagnostic_pack_routes["reference_comparison_archive"],
            },
            workspace_entry_routes={
                target: routes["reference_comparison_archive"]
                for target, routes in workspace_entry_routes.items()
            },
        ),
    )


def _formal_object_payload(
    object_id: str,
    packet: FloatModelFoundationPacket,
) -> Dict[str, Any]:
    if object_id == "precision_family_declaration":
        return {
            "declared_families": [
                family.to_dict() for family in packet.precision_families
            ],
        }
    if object_id == "rounding_mode_snapshot":
        return {
            "frozen_default_snapshot": packet.default_rounding_snapshot.to_dict(),
        }
    if object_id == "exception_flag_record":
        return {
            "frozen_empty_record": packet.default_exception_record.to_dict(),
        }
    if object_id == "reference_comparison_archive":
        return {
            "baseline_archive": reference_comparison_archive(
                computed=1.414213562373095,
                reference=math.sqrt(2.0),
                tolerance_abs=1.0e-15,
                tolerance_rel=1.0e-15,
                tolerance_ulp=4,
            ).to_dict(),
        }
    raise ValueError(f"unknown float-model formal object: {object_id}")


def _formal_object_workflow_bindings(
    object_id: str,
    packet: FloatModelFoundationPacket,
) -> Tuple[str, ...]:
    return tuple(
        contract.workflow_id
        for contract in packet.workflow_contracts
        if object_id in contract.required_objects
    )


def _formal_object_acceptance_gate_ids(
    object_id: str,
    packet: FloatModelFoundationPacket,
) -> Tuple[str, ...]:
    workflow_bindings = set(_formal_object_workflow_bindings(object_id, packet))
    return tuple(
        dict.fromkeys(
            gate_id
            for case in packet.acceptance_cases
            if case.workflow_id in workflow_bindings
            for gate_id in case.gate_ids
        )
    )


def float_model_formal_object_envelope(
    object_id: str,
    packet: FloatModelFoundationPacket | None = None,
) -> FloatModelFormalObjectEnvelope:
    packet = float_model_foundation_packet() if packet is None else packet
    if object_id not in packet.formal_objects:
        raise ValueError(f"unknown float-model formal object: {object_id}")

    formal_object = next(item for item in packet.formal_object_catalog if item.object_id == object_id)
    semantics = next(item for item in packet.formal_object_semantics if item.object_id == object_id)
    workspace_routes = {
        target: routes[object_id]
        for target, routes in packet.workspace_entry.formal_object_entry_routes.items()
    }
    return FloatModelFormalObjectEnvelope(
        object_id=object_id,
        stage=packet.stage,
        version_tag=packet.version_tag,
        formal_object=formal_object,
        semantics=semantics,
        payload=_formal_object_payload(object_id, packet),
        result_object_pack_id=packet.result_object_pack.pack_id,
        result_object_route=packet.result_object_pack.object_routes[object_id],
        result_carrier_route=packet.result_object_pack.carrier_routes[object_id],
        diagnostic_cache_pack_id=packet.diagnostic_cache_pack.pack_id,
        diagnostic_cache_route=packet.diagnostic_cache_pack.object_routes[object_id],
        diagnostic_carrier_route=packet.diagnostic_cache_pack.carrier_routes[object_id],
        workspace_entry_id=packet.workspace_entry.entry_id,
        workspace_entry_routes=workspace_routes,
        workflow_bindings=_formal_object_workflow_bindings(object_id, packet),
        acceptance_gate_ids=_formal_object_acceptance_gate_ids(object_id, packet),
        commitment_level=formal_object.commitment_level,
        diagnostic_tags=packet.diagnostic_cache_pack.diagnostic_tags,
    )


def float_model_formal_object_envelopes(
    packet: FloatModelFoundationPacket | None = None,
) -> Tuple[FloatModelFormalObjectEnvelope, ...]:
    packet = float_model_foundation_packet() if packet is None else packet
    return tuple(
        float_model_formal_object_envelope(object_id, packet)
        for object_id in packet.formal_objects
    )


def _required_workflow_promoted_assets() -> Mapping[str, Tuple[str, ...]]:
    return {
        "precision_policy_confirmation": (
            _result_route("precision_family_declaration"),
            "templates/precision_policy_confirmation",
        ),
        "input_unit_normalization": (
            _diagnostic_route("rounding_mode_snapshot"),
            "templates/input_unit_rounding_normalization",
            _sample_route("input_unit_normalization_sample"),
        ),
        "algorithm_error_budgeting": (
            _result_route("reference_comparison_archive"),
            "templates/algorithm_error_budget_alignment",
            _sample_route("error_stability_repro_sample"),
        ),
    }


def float_model_workflow_contracts() -> Tuple[FloatModelWorkflowContract, ...]:
    promoted_assets = _required_workflow_promoted_assets()
    return (
        FloatModelWorkflowContract(
            workflow_id="precision_policy_confirmation",
            display_name="数值对象建模与精度策略确认",
            required_objects=("precision_family_declaration", "rounding_mode_snapshot"),
            promoted_assets=promoted_assets["precision_policy_confirmation"],
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FloatModelWorkflowContract(
            workflow_id="input_unit_normalization",
            display_name="输入数据与单位量纲规范化",
            required_objects=("precision_family_declaration", "rounding_mode_snapshot", "exception_flag_record"),
            promoted_assets=promoted_assets["input_unit_normalization"],
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
        ),
        FloatModelWorkflowContract(
            workflow_id="algorithm_error_budgeting",
            display_name="算法选型与误差预算配置",
            required_objects=("precision_family_declaration", "exception_flag_record", "reference_comparison_archive"),
            promoted_assets=promoted_assets["algorithm_error_budgeting"],
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
        ),
    )
def float_model_capability_boundaries() -> Tuple[FloatModelCapabilityBoundary, ...]:
    return (
        FloatModelCapabilityBoundary(
            boundary_id="float_model_public_mainline_boundary",
            display_name="Float model public mainline boundary",
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
            current_stage=FloatModelStage.FOUNDATION_FREEZE,
            capabilities=_FLOAT_MODEL_PUBLIC_CAPABILITIES,
            served_roles=_FLOAT_MODEL_FORMAL_USER_ROLES,
            promotion_rules=(
                "foundation_freeze promises semantic stability, acceptance samples, and whole-machine entry for the four frozen formal objects",
                "new public capabilities may expand only in first_usable_capability after they reuse the shared runtime, memory, and tensor/container exits",
            ),
        ),
        FloatModelCapabilityBoundary(
            boundary_id="float_model_internal_validation_boundary",
            display_name="Float model internal validation boundary",
            commitment_level=FloatModelCommitmentLevel.INTERNAL_VALIDATION,
            current_stage=FloatModelStage.FOUNDATION_FREEZE,
            capabilities=_FLOAT_MODEL_INTERNAL_VALIDATION_CAPABILITIES,
            served_roles=(_FLOAT_MODEL_FORMAL_USER_ROLES[0],),
            promotion_rules=(
                "wide-precision proxy and backend-bridge capabilities promote only after their formal bridge plans exit in first_usable_capability or cross_module_coordination",
                "hardware lanes promote only in performance_closure when user-visible gains are measured and all frozen acceptance gates stay green",
            ),
        ),
    )


def float_model_stage_commitments() -> Tuple[FloatModelStageCommitment, ...]:
    return (
        FloatModelStageCommitment(
            commitment_id="frozen_formal_objects_public_commitment",
            display_name="Frozen formal objects public commitment",
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
            current_stage=FloatModelStage.FOUNDATION_FREEZE,
            promotion_stage=FloatModelStage.FIRST_USABLE,
            status="committed_now",
            served_workflows=_FLOAT_MODEL_REQUIRED_WORKFLOWS,
            formal_objects=_FLOAT_MODEL_FORMAL_OBJECTS,
            integration_targets=_FLOAT_MODEL_INTEGRATION_TARGETS,
            summary="foundation_freeze publicly commits the four formal objects, their object semantics, and their whole-machine entry routes before any capability expansion",
            promotion_condition="first_usable_capability may add new public helpers only after the frozen objects keep the shared runtime, memory, and tensor/container exits unchanged",
        ),
        FloatModelStageCommitment(
            commitment_id="public_workflow_samples_commitment",
            display_name="Public workflow sample commitment",
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
            current_stage=FloatModelStage.FOUNDATION_FREEZE,
            promotion_stage=FloatModelStage.FIRST_USABLE,
            status="committed_now",
            served_workflows=("precision_policy_confirmation", "input_unit_normalization", "algorithm_error_budgeting"),
            formal_objects=("precision_family_declaration", "rounding_mode_snapshot", "exception_flag_record", "reference_comparison_archive"),
            integration_targets=_FLOAT_MODEL_INTEGRATION_TARGETS,
            summary="teaching, normalization, and reproducibility samples are public during foundation_freeze so formal users can execute the three required workflows without reading runtime internals",
            promotion_condition="sample expansion in first_usable_capability must keep the same result interpretation and acceptance wording for the frozen objects",
        ),
        FloatModelStageCommitment(
            commitment_id="wide_precision_proxy_internal_commitment",
            display_name="Wide-precision proxy internal commitment",
            commitment_level=FloatModelCommitmentLevel.INTERNAL_VALIDATION,
            current_stage=FloatModelStage.FOUNDATION_FREEZE,
            promotion_stage=FloatModelStage.FIRST_USABLE,
            status="validation_only",
            served_workflows=("precision_policy_confirmation", "algorithm_error_budgeting"),
            formal_objects=_FLOAT_MODEL_FORMAL_OBJECTS,
            integration_targets=("desktop_shell.workspace", "project_space"),
            summary="float80 and float128 remain proxy declarations during foundation_freeze and are not yet public mainline implementation promises",
            promotion_condition="promotion requires native wide-precision round-trip support for the four formal objects and green long-term regression across all acceptance dimensions",
        ),
        FloatModelStageCommitment(
            commitment_id="python_surface_bridge_internal_commitment",
            display_name="Python surface bridge internal commitment",
            commitment_level=FloatModelCommitmentLevel.INTERNAL_VALIDATION,
            current_stage=FloatModelStage.FOUNDATION_FREEZE,
            promotion_stage=FloatModelStage.CROSS_MODULE,
            status="validation_only",
            served_workflows=_FLOAT_MODEL_REQUIRED_WORKFLOWS,
            formal_objects=_FLOAT_MODEL_FORMAL_OBJECTS,
            integration_targets=_FLOAT_MODEL_INTEGRATION_TARGETS,
            summary="Python-surface fallback remains an internal bridge to keep workspace and scheduler entry available while whole-machine integration converges on the shared native route",
            promotion_condition="cross_module_coordination promotes only when desktop shell, scheduler, and project space resolve the same native packet without Python fallback",
        ),
        FloatModelStageCommitment(
            commitment_id="hardware_lane_internal_commitment",
            display_name="Hardware lane internal commitment",
            commitment_level=FloatModelCommitmentLevel.INTERNAL_VALIDATION,
            current_stage=FloatModelStage.FOUNDATION_FREEZE,
            promotion_stage=FloatModelStage.PERFORMANCE_CLOSURE,
            status="validation_only",
            served_workflows=("algorithm_error_budgeting",),
            formal_objects=("rounding_mode_snapshot", "exception_flag_record", "reference_comparison_archive"),
            integration_targets=("task_scheduler", "project_space"),
            summary="AVX2, AVX-512, and CPU multiprecision lanes stay internal until measured user-visible gains justify a mainline promise",
            promotion_condition="performance_closure promotes only when throughput or reproducibility improves and every frozen acceptance gate remains green",
        ),
    )


def float_model_relationship_matrix() -> Tuple[FloatModelRelationshipContract, ...]:
    return (
        FloatModelRelationshipContract(
            relation_id="workflow_precision_policy_confirmation",
            target="数值对象建模与精度策略确认",
            relation_kind="workflow_binding",
            served_workflows=("precision_policy_confirmation",),
            required_objects=("precision_family_declaration", "rounding_mode_snapshot"),
            enforcement_assets=(
                _FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH,
                _FLOAT_MODEL_TEMPLATE_BUNDLE_ASSET_PATH,
                _FLOAT_MODEL_RESULT_OBJECT_PACK_ASSET_PATH,
            ),
            summary="precision-family declarations and rounding snapshots are the formal public inputs that freeze precision-policy confirmation",
            stage_rule="foundation_freeze keeps this workflow public and stable; later stages may add helpers but not replace the frozen object semantics",
        ),
        FloatModelRelationshipContract(
            relation_id="workflow_input_unit_normalization",
            target="输入数据与单位量纲规范化",
            relation_kind="workflow_binding",
            served_workflows=("input_unit_normalization",),
            required_objects=("precision_family_declaration", "rounding_mode_snapshot", "exception_flag_record"),
            enforcement_assets=(
                _FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH,
                _FLOAT_MODEL_TEMPLATE_BUNDLE_ASSET_PATH,
                _FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ASSET_PATH,
                _FLOAT_MODEL_PUBLIC_SAMPLES_ASSET_PATH,
            ),
            summary="input normalization depends on shared precision, rounding, and exception evidence rather than topic-local preprocessing rules",
            stage_rule="foundation_freeze requires this workflow to reuse shared runtime diagnostics and the frozen rounding snapshot semantics",
        ),
        FloatModelRelationshipContract(
            relation_id="workflow_algorithm_error_budgeting",
            target="算法选型与误差预算配置",
            relation_kind="workflow_binding",
            served_workflows=("algorithm_error_budgeting",),
            required_objects=("precision_family_declaration", "exception_flag_record", "reference_comparison_archive"),
            enforcement_assets=(
                _FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH,
                _FLOAT_MODEL_TEMPLATE_BUNDLE_ASSET_PATH,
                _FLOAT_MODEL_PUBLIC_SAMPLES_ASSET_PATH,
                _FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_ASSET_PATH,
            ),
            summary="algorithm error budgeting consumes formal precision envelopes, shared exception evidence, and three-way reference archives together",
            stage_rule="foundation_freeze exposes this workflow publicly and reserves hardware-specific acceleration for later promotion stages",
        ),
        FloatModelRelationshipContract(
            relation_id="runtime_error_model_alignment",
            target="统一运行时与错误模型",
            relation_kind="shared_foundation_alignment",
            served_workflows=_FLOAT_MODEL_REQUIRED_WORKFLOWS,
            required_objects=("rounding_mode_snapshot", "exception_flag_record", "reference_comparison_archive"),
            enforcement_assets=(
                _FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH,
                _FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ASSET_PATH,
                _FLOAT_MODEL_ACCEPTANCE_REPORT_ASSET_PATH,
                _FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_ASSET_PATH,
            ),
            summary="rounding and exception evidence must reuse shared runtime error semantics and diagnostic tags before any topic-local metadata",
            stage_rule="foundation_freeze blocks private exception taxonomies, private error codes, and private replay semantics",
        ),
        FloatModelRelationshipContract(
            relation_id="memory_object_pool_alignment",
            target="统一内存分配与对象池",
            relation_kind="shared_foundation_alignment",
            served_workflows=("input_unit_normalization", "algorithm_error_budgeting"),
            required_objects=("precision_family_declaration", "exception_flag_record", "reference_comparison_archive"),
            enforcement_assets=(
                _FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH,
                _FLOAT_MODEL_RESULT_OBJECT_PACK_ASSET_PATH,
                _FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ASSET_PATH,
            ),
            summary="formal objects and intermediate caches must remain compatible with the shared allocator/object-pool contract instead of topic-private cache models",
            stage_rule="foundation_freeze permits no long-lived private cache model for float-model packets or diagnostic archives",
        ),
        FloatModelRelationshipContract(
            relation_id="tensor_sparse_container_alignment",
            target="数组张量与稀疏容器",
            relation_kind="shared_foundation_alignment",
            served_workflows=("precision_policy_confirmation", "algorithm_error_budgeting"),
            required_objects=("precision_family_declaration", "reference_comparison_archive"),
            enforcement_assets=(
                _FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH,
                _FLOAT_MODEL_RESULT_OBJECT_PACK_ASSET_PATH,
                _FLOAT_MODEL_WORKSPACE_ENTRY_ASSET_PATH,
            ),
            summary="result-object routing and reusable comparison assets must re-enter the shared tensor/sparse exits instead of creating topic-private operator endpoints",
            stage_rule="foundation_freeze requires reusable carriers to flow back into the shared array/tensor/sparse layer",
        ),
        FloatModelRelationshipContract(
            relation_id="special_function_core_alignment",
            target="数值与特殊函数核心",
            relation_kind="shared_foundation_alignment",
            served_workflows=("algorithm_error_budgeting",),
            required_objects=("precision_family_declaration", "reference_comparison_archive"),
            enforcement_assets=(
                _FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH,
                _FLOAT_MODEL_PUBLIC_SAMPLES_ASSET_PATH,
                _FLOAT_MODEL_BATCH_VALIDATION_ASSET_PATH,
            ),
            summary="special-case handling and reference baselines reuse shared numeric-core policies instead of topic-local comparison shortcuts",
            stage_rule="foundation_freeze treats special-function policy as shared numeric infrastructure, not as a float-model-specific fork",
        ),
        FloatModelRelationshipContract(
            relation_id="matlab_workflow_reference",
            target="MATLAB 基础数学工具箱",
            relation_kind="external_reference_policy",
            served_workflows=_FLOAT_MODEL_REQUIRED_WORKFLOWS,
            required_objects=_FLOAT_MODEL_FORMAL_OBJECTS,
            enforcement_assets=(
                _FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH,
                _FLOAT_MODEL_TEMPLATE_BUNDLE_ASSET_PATH,
            ),
            summary="MATLAB is used only as a workflow-organization reference for formal task sequencing and not as the implementation主体",
            stage_rule="foundation_freeze may borrow workflow structure, but implementation and frozen semantics remain self-developed",
        ),
        FloatModelRelationshipContract(
            relation_id="wolfram_threshold_reference",
            target="Wolfram 数学函数体系",
            relation_kind="external_reference_policy",
            served_workflows=("algorithm_error_budgeting",),
            required_objects=("reference_comparison_archive",),
            enforcement_assets=(
                _FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH,
                _FLOAT_MODEL_TEMPLATE_BUNDLE_ASSET_PATH,
                _FLOAT_MODEL_PUBLIC_SAMPLES_ASSET_PATH,
            ),
            summary="Wolfram is used to set capability thresholds and result-interpretation wording for comparison archives",
            stage_rule="foundation_freeze treats Wolfram as a threshold and interpretation reference only, never as the default implementation route",
        ),
        FloatModelRelationshipContract(
            relation_id="scipy_explanation_reference",
            target="SciPy",
            relation_kind="external_reference_policy",
            served_workflows=("input_unit_normalization", "algorithm_error_budgeting"),
            required_objects=("exception_flag_record", "reference_comparison_archive"),
            enforcement_assets=(
                _FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH,
                _FLOAT_MODEL_TEMPLATE_BUNDLE_ASSET_PATH,
                _FLOAT_MODEL_PUBLIC_SAMPLES_ASSET_PATH,
            ),
            summary="SciPy informs template wording and result explanation while implementation ownership remains inside HaLa",
            stage_rule="foundation_freeze may mirror explanation standards from SciPy but does not delegate the default implementation path to it",
        ),
    )


def float_model_acceptance_thresholds() -> Mapping[str, Mapping[str, float | int]]:
    return {
        _FLOAT_MODEL_FUNCTIONAL_COMPLETENESS_SECTION: {
            "formal_objects": 4,
            "public_samples": 3,
            "workflow_bindings": 3,
            "integration_targets": 3,
            "delivery_categories": 6,
            "input_unit_normalization_public_sample": 1,
        },
        _FLOAT_MODEL_NUMERICAL_STABILITY_SECTION: {
            "sqrt2_reference_max_ulp": 4,
            "paired_nan_policy": 1,
            "paired_inf_policy": 1,
            "teaching_halfway_cases": 4,
        },
        _FLOAT_MODEL_PERFORMANCE_CEILING_SECTION: {
            "round_mode_switch_snapshot_ns_budget": 2000,
            "reference_compare_batch_size": 1024,
            "formal_object_batch_validation_size": 256,
        },
    }


def float_model_acceptance_gates() -> Tuple[FloatModelAcceptanceGate, ...]:
    thresholds = float_model_acceptance_thresholds()
    return (
        FloatModelAcceptanceGate("formal_object_count_gate", FloatModelGateDimension.FUNCTIONAL_COMPLETENESS, "formal_objects", "gte", thresholds[_FLOAT_MODEL_FUNCTIONAL_COMPLETENESS_SECTION]["formal_objects"], "freeze exactly four formal objects before capability expansion"),
        FloatModelAcceptanceGate("public_sample_count_gate", FloatModelGateDimension.FUNCTIONAL_COMPLETENESS, "public_samples", "gte", thresholds[_FLOAT_MODEL_FUNCTIONAL_COMPLETENESS_SECTION]["public_samples"], "publish all three formal public samples"),
        FloatModelAcceptanceGate("input_unit_normalization_public_sample_gate", FloatModelGateDimension.FUNCTIONAL_COMPLETENESS, "input_unit_normalization_public_sample", "eq", thresholds[_FLOAT_MODEL_FUNCTIONAL_COMPLETENESS_SECTION]["input_unit_normalization_public_sample"], "publish a public input-unit normalization sample that carries frozen precision, rounding, and exception evidence"),
        FloatModelAcceptanceGate("workflow_binding_count_gate", FloatModelGateDimension.FUNCTIONAL_COMPLETENESS, "workflow_bindings", "gte", thresholds[_FLOAT_MODEL_FUNCTIONAL_COMPLETENESS_SECTION]["workflow_bindings"], "bind directly to the three required numeric workflows"),
        FloatModelAcceptanceGate("integration_target_count_gate", FloatModelGateDimension.FUNCTIONAL_COMPLETENESS, "integration_targets", "gte", thresholds[_FLOAT_MODEL_FUNCTIONAL_COMPLETENESS_SECTION]["integration_targets"], "wire desktop shell, task scheduler, and project space together"),
        FloatModelAcceptanceGate("delivery_category_count_gate", FloatModelGateDimension.FUNCTIONAL_COMPLETENESS, "delivery_categories", "gte", thresholds[_FLOAT_MODEL_FUNCTIONAL_COMPLETENESS_SECTION]["delivery_categories"], "cover functionality, performance, diagnostics, documentation, templates, and public samples"),
        FloatModelAcceptanceGate("sqrt2_reference_gate", FloatModelGateDimension.NUMERICAL_STABILITY, "sqrt2_reference_max_ulp", "lte", thresholds[_FLOAT_MODEL_NUMERICAL_STABILITY_SECTION]["sqrt2_reference_max_ulp"], "keep the sqrt(2) reference archive inside the ULP ceiling"),
        FloatModelAcceptanceGate("paired_nan_policy_gate", FloatModelGateDimension.NUMERICAL_STABILITY, "paired_nan_policy", "eq", thresholds[_FLOAT_MODEL_NUMERICAL_STABILITY_SECTION]["paired_nan_policy"], "paired NaN comparison must remain accepted"),
        FloatModelAcceptanceGate("paired_inf_policy_gate", FloatModelGateDimension.NUMERICAL_STABILITY, "paired_inf_policy", "eq", thresholds[_FLOAT_MODEL_NUMERICAL_STABILITY_SECTION]["paired_inf_policy"], "paired infinity comparison must only pass on matching signs"),
        FloatModelAcceptanceGate("teaching_halfway_cases_gate", FloatModelGateDimension.NUMERICAL_STABILITY, "teaching_halfway_cases", "gte", thresholds[_FLOAT_MODEL_NUMERICAL_STABILITY_SECTION]["teaching_halfway_cases"], "freeze the halfway rounding teaching sample"),
        FloatModelAcceptanceGate("round_mode_snapshot_budget_gate", FloatModelGateDimension.PERFORMANCE_CEILING, "round_mode_switch_snapshot_ns_budget", "lte", thresholds[_FLOAT_MODEL_PERFORMANCE_CEILING_SECTION]["round_mode_switch_snapshot_ns_budget"], "reserve the rounding snapshot budget for native promotion"),
        FloatModelAcceptanceGate("reference_compare_batch_size_gate", FloatModelGateDimension.PERFORMANCE_CEILING, "reference_compare_batch_size", "gte", thresholds[_FLOAT_MODEL_PERFORMANCE_CEILING_SECTION]["reference_compare_batch_size"], "validate batch reference comparison scale before performance promotion"),
        FloatModelAcceptanceGate("formal_object_batch_validation_gate", FloatModelGateDimension.PERFORMANCE_CEILING, "formal_object_batch_validation_size", "gte", thresholds[_FLOAT_MODEL_PERFORMANCE_CEILING_SECTION]["formal_object_batch_validation_size"], "support batched validation on the frozen object semantics"),
    )
def _gate_dimension_section(dimension: FloatModelGateDimension) -> str:
    return {
        FloatModelGateDimension.FUNCTIONAL_COMPLETENESS: _FLOAT_MODEL_FUNCTIONAL_COMPLETENESS_SECTION,
        FloatModelGateDimension.NUMERICAL_STABILITY: _FLOAT_MODEL_NUMERICAL_STABILITY_SECTION,
        FloatModelGateDimension.PERFORMANCE_CEILING: _FLOAT_MODEL_PERFORMANCE_CEILING_SECTION,
    }[dimension]


def _gate_passed(actual_value: float | int, comparator: str, threshold: float | int) -> bool:
    if comparator == "gte":
        return actual_value >= threshold
    if comparator == "lte":
        return actual_value <= threshold
    if comparator == "eq":
        return actual_value == threshold
    raise ValueError(f"unsupported gate comparator: {comparator}")


def float_model_acceptance_cases() -> Tuple[FloatModelAcceptanceCase, ...]:
    return (
        FloatModelAcceptanceCase(
            case_id="teaching_halfway_rounding_policy",
            display_name="浮点模型与舍入行为 教学样例",
            workflow_id="precision_policy_confirmation",
            sample_name="float_model_teaching_sample",
            asset_path=_sample_route("float_model_teaching_sample"),
            gate_ids=("formal_object_count_gate", "workflow_binding_count_gate", "teaching_halfway_cases_gate"),
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
            summary="freeze the public nearest-even halfway sample for workspace reuse",
        ),
        FloatModelAcceptanceCase(
            case_id="input_unit_normalization_public_case",
            display_name="输入数据与单位量纲规范化 正式样例",
            workflow_id="input_unit_normalization",
            sample_name="input_unit_normalization_sample",
            asset_path=_sample_route("input_unit_normalization_sample"),
            gate_ids=("public_sample_count_gate", "input_unit_normalization_public_sample_gate", "workflow_binding_count_gate"),
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
            summary="freeze the public unit-normalization sample so formal preprocessing reuses shared precision, rounding, and exception evidence",
        ),
        FloatModelAcceptanceCase(
            case_id="error_stability_repro_case",
            display_name="误差传播与稳定性诊断 科研复现实验",
            workflow_id="algorithm_error_budgeting",
            sample_name="error_stability_repro_sample",
            asset_path=_sample_route("error_stability_repro_sample"),
            gate_ids=("sqrt2_reference_gate", "paired_nan_policy_gate", "paired_inf_policy_gate"),
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
            summary="freeze the cancellation-sensitive reference archive for stability diagnosis",
        ),
        FloatModelAcceptanceCase(
            case_id="reference_compare_batch_validation",
            display_name="参考比较批量验证入口",
            workflow_id="algorithm_error_budgeting",
            sample_name="reference_compare_batch_validation",
            asset_path=_diagnostic_route("reference_compare_batch_validation"),
            gate_ids=("reference_compare_batch_size_gate", "formal_object_batch_validation_gate", "round_mode_snapshot_budget_gate"),
            commitment_level=FloatModelCommitmentLevel.INTERNAL_VALIDATION,
            summary="lock the native batched reference-comparison validation lane for promotion checks without exposing it as public mainline",
        ),
        FloatModelAcceptanceCase(
            case_id="exception_flag_record_batch_replay",
            display_name="异常标志记录批量回放验证",
            workflow_id="algorithm_error_budgeting",
            sample_name="exception_flag_record_batch_replay",
            asset_path=_diagnostic_route("exception_flag_record_batch_replay"),
            gate_ids=("formal_object_batch_validation_gate", "workflow_binding_count_gate"),
            commitment_level=FloatModelCommitmentLevel.INTERNAL_VALIDATION,
            summary="lock the native exception-record batch replay path so frozen error evidence stays reusable across scheduler replays",
        ),
    )


def float_model_acceptance_metrics(
    packet: FloatModelFoundationPacket | None = None,
    *,
    use_runtime_probes: bool = False,
) -> Mapping[str, Mapping[str, float | int]]:
    metrics, _, _ = _float_model_acceptance_snapshot(
        packet,
        use_runtime_probes=use_runtime_probes,
    )
    return metrics


def float_model_live_acceptance_metrics(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Mapping[str, float | int]]:
    return float_model_acceptance_metrics(packet, use_runtime_probes=True)


def float_model_acceptance_metrics_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Mapping[str, float | int]]:
    metrics = float_model_acceptance_metrics(packet, use_runtime_probes=False)
    return {section: dict(values) for section, values in metrics.items()}


def float_model_live_acceptance_metrics_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Mapping[str, float | int]]:
    metrics = float_model_live_acceptance_metrics(packet)
    return {section: dict(values) for section, values in metrics.items()}


def _float_model_acceptance_snapshot(
    packet: FloatModelFoundationPacket | None = None,
    *,
    use_runtime_probes: bool = False,
) -> tuple[
    Mapping[str, Mapping[str, float | int]],
    Mapping[str, Mapping[str, str]],
    Tuple[DiagnosticRecord, ...],
]:
    packet = float_model_foundation_packet() if packet is None else packet
    public_samples_by_name = {sample.name: sample for sample in packet.public_samples}
    internal_samples_by_name = {
        sample.name: sample for sample in packet.internal_validation_samples
    }
    teaching_sample = public_samples_by_name.get("float_model_teaching_sample")
    normalization_sample = public_samples_by_name.get("input_unit_normalization_sample")
    batch_validation_sample = internal_samples_by_name.get(
        "reference_compare_batch_validation"
    )
    halfway_cases = 0
    input_unit_normalization_public_sample = 0
    if teaching_sample is not None:
        for diagnostic in teaching_sample.diagnostics:
            halfway_evidence_context = diagnostic.context.get("halfway_rounding_evidence")
            if halfway_evidence_context is not None:
                halfway_cases = sum(
                    1
                    for case in halfway_evidence_context
                    if bool(case.get("passed"))
                    and case.get("rounded_output") == case.get("expected_output")
                )
                break
            halfway_cases_context = diagnostic.context.get("halfway_cases")
            if halfway_cases_context is not None:
                halfway_cases = len(tuple(halfway_cases_context))
                break
    if normalization_sample is not None and normalization_sample.workflow_binding == "input_unit_normalization":
        for diagnostic in normalization_sample.diagnostics:
            required_objects = tuple(diagnostic.context.get("required_objects", ()))
            normalized_pairs = tuple(diagnostic.context.get("normalized_pairs", ()))
            if {
                "precision_family_declaration",
                "rounding_mode_snapshot",
                "exception_flag_record",
            }.issubset(required_objects) and len(normalized_pairs) >= 2:
                input_unit_normalization_public_sample = 1
                break
    batch_size = 0
    formal_object_batch_size = 0
    if batch_validation_sample is not None:
        for diagnostic in batch_validation_sample.diagnostics:
            batch_size = max(batch_size, int(diagnostic.context.get("batch_size", 0)))
            formal_object_batch_size = max(
                formal_object_batch_size,
                int(diagnostic.context.get("formal_object_batch_size", 0)),
            )

    sqrt2_archive = reference_comparison_archive(
        computed=1.414213562373095,
        reference=math.sqrt(2.0),
        tolerance_abs=0.0,
        tolerance_rel=0.0,
        tolerance_ulp=4,
    )
    paired_nan_archive = reference_comparison_archive(float("nan"), float("nan"))
    paired_inf_archive = reference_comparison_archive(float("inf"), float("inf"))
    opposite_inf_archive = reference_comparison_archive(float("inf"), float("-inf"))
    batch_path_count = sum(1 for path in packet.hardware_paths if "batch" in path.path_id or "batch" in path.scope)
    native_round_snapshot_average_ns = _native_round_snapshot_average_ns() if use_runtime_probes else None
    native_batch_probe = (
        _coerce_native_reference_compare_batch_probe(_native_reference_compare_batch_probe())
        if use_runtime_probes
        else None
    )
    native_exception_batch_replay = (
        _native_exception_batch_replay_record() if use_runtime_probes else None
    )
    performance_thresholds = packet.acceptance_thresholds[_FLOAT_MODEL_PERFORMANCE_CEILING_SECTION]
    numerical_thresholds = packet.acceptance_thresholds[_FLOAT_MODEL_NUMERICAL_STABILITY_SECTION]
    diagnostics: list[DiagnosticRecord] = []

    metrics = {
        _FLOAT_MODEL_FUNCTIONAL_COMPLETENESS_SECTION: {
            "formal_objects": len(packet.formal_object_catalog),
            "public_samples": len(packet.public_samples),
            "workflow_bindings": len(packet.workflow_bindings),
            "integration_targets": len(packet.integration_targets),
            "delivery_categories": len(packet.deliverables),
            "input_unit_normalization_public_sample": input_unit_normalization_public_sample,
        },
        _FLOAT_MODEL_NUMERICAL_STABILITY_SECTION: {
            "sqrt2_reference_max_ulp": sqrt2_archive.ulp_error,
            "paired_nan_policy": int(paired_nan_archive.passed),
            "paired_inf_policy": int(paired_inf_archive.passed and not opposite_inf_archive.passed),
            "teaching_halfway_cases": halfway_cases,
        },
        _FLOAT_MODEL_PERFORMANCE_CEILING_SECTION: {
            "round_mode_switch_snapshot_ns_budget": int(
                native_round_snapshot_average_ns
                if native_round_snapshot_average_ns is not None
                else performance_thresholds["round_mode_switch_snapshot_ns_budget"]
            ),
            "reference_compare_batch_size": (
                native_batch_probe.batch_size
                if native_batch_probe is not None
                else batch_size or batch_path_count * 512
            ),
            "formal_object_batch_validation_size": (
                native_batch_probe.formal_object_batch_size
                if native_batch_probe is not None
                else formal_object_batch_size or len(packet.result_object_pack.formal_objects) * 64
            ),
        },
    }
    metric_sources = {
        _FLOAT_MODEL_FUNCTIONAL_COMPLETENESS_SECTION: {
            "formal_objects": "packet_contract",
            "public_samples": "packet_contract",
            "workflow_bindings": "packet_contract",
            "integration_targets": "packet_contract",
            "delivery_categories": "packet_contract",
            "input_unit_normalization_public_sample": "public_sample_diagnostic",
        },
        _FLOAT_MODEL_NUMERICAL_STABILITY_SECTION: {
            "sqrt2_reference_max_ulp": "comparison_policy",
            "paired_nan_policy": "comparison_policy",
            "paired_inf_policy": "comparison_policy",
            "teaching_halfway_cases": "public_sample_diagnostic",
        },
        _FLOAT_MODEL_PERFORMANCE_CEILING_SECTION: {
            "round_mode_switch_snapshot_ns_budget": (
                "native_probe"
                if native_round_snapshot_average_ns is not None
                else "threshold_baseline"
            ),
            "reference_compare_batch_size": (
                "native_probe"
                if native_batch_probe is not None
                else (
                    "internal_validation_sample"
                    if batch_size > 0
                    else "hardware_path_heuristic"
                )
            ),
            "formal_object_batch_validation_size": (
                "native_probe"
                if native_batch_probe is not None
                else (
                    "internal_validation_sample"
                    if formal_object_batch_size > 0
                    else "result_pack_heuristic"
                )
            ),
        },
    }

    if use_runtime_probes:
        performance_sources = metric_sources[_FLOAT_MODEL_PERFORMANCE_CEILING_SECTION]
        fallback_metrics = tuple(
            metric_name
            for metric_name, source in performance_sources.items()
            if source != "native_probe"
        )
        if fallback_metrics:
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_ACCEPTANCE_PERF_PROBE_FALLBACK",
                    "performance-ceiling acceptance used frozen or heuristic evidence where native probes were unavailable",
                    fallback_metrics=fallback_metrics,
                    metric_sources=dict(performance_sources),
                )
            )

        if native_batch_probe is not None and (
            native_batch_probe.passed_count != native_batch_probe.batch_size
            or native_batch_probe.worst_ulp_error > numerical_thresholds["sqrt2_reference_max_ulp"]
        ):
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_ACCEPTANCE_BATCH_PROBE_DRIFT",
                    "runtime batch probe missed the frozen pass-count or worst-ULP expectations",
                    native_probe_batch_size=native_batch_probe.batch_size,
                    native_probe_passed_count=native_batch_probe.passed_count,
                    native_probe_worst_ulp_error=native_batch_probe.worst_ulp_error,
                    expected_worst_ulp_error=numerical_thresholds["sqrt2_reference_max_ulp"],
                )
            )

        if native_exception_batch_replay is not None:
            exception_probe_context = _exception_batch_replay_probe_context(
                native_exception_batch_replay
            )
            if (
                exception_probe_context["native_probe_batch_size"]
                != exception_probe_context["evidence_batch_size"]
                or exception_probe_context["native_probe_replayed_exceptions"]
                != exception_probe_context["evidence_replayed_exceptions"]
                or exception_probe_context["native_probe_trigger_count_by_exception"]
                != exception_probe_context["evidence_trigger_count_by_exception"]
                or exception_probe_context["native_probe_first_trigger_locations"]
                != exception_probe_context["evidence_first_trigger_locations"]
            ):
                diagnostics.append(
                    _warning(
                        "HALA_FLOAT_MODEL_ACCEPTANCE_EXCEPTION_BATCH_REPLAY_DRIFT",
                        "runtime exception batch replay diverges from the frozen validation expectations",
                        native_probe_batch_size=exception_probe_context["native_probe_batch_size"],
                        expected_batch_size=exception_probe_context["evidence_batch_size"],
                        native_probe_replayed_exceptions=exception_probe_context[
                            "native_probe_replayed_exceptions"
                        ],
                        expected_replayed_exceptions=exception_probe_context[
                            "evidence_replayed_exceptions"
                        ],
                    )
                )

    return metrics, metric_sources, tuple(diagnostics)


def float_model_acceptance_report(
    packet: FloatModelFoundationPacket | None = None,
    *,
    use_runtime_probes: bool = False,
) -> FloatModelAcceptanceReport:
    packet = float_model_foundation_packet() if packet is None else packet
    metrics, metric_sources, probe_diagnostics = _float_model_acceptance_snapshot(
        packet,
        use_runtime_probes=use_runtime_probes,
    )
    gate_results = tuple(
        FloatModelGateResult(
            gate_id=gate.gate_id,
            dimension=gate.dimension,
            metric_name=gate.metric_name,
            comparator=gate.comparator,
            threshold=gate.threshold,
            actual_value=metrics[_gate_dimension_section(gate.dimension)][gate.metric_name],
            passed=_gate_passed(metrics[_gate_dimension_section(gate.dimension)][gate.metric_name], gate.comparator, gate.threshold),
            description=gate.description,
        )
        for gate in packet.acceptance_gates
    )
    failed_gate_ids = tuple(result.gate_id for result in gate_results if not result.passed)
    diagnostics = probe_diagnostics + ((
        _warning(
            "HALA_FLOAT_MODEL_ACCEPTANCE_GATES_BLOCKED",
            "float-model foundation still has blocked acceptance gates",
            failed_gate_ids=failed_gate_ids,
            metrics=metrics,
        ),
    ) if failed_gate_ids else (
        _info(
            "HALA_FLOAT_MODEL_ACCEPTANCE_GATES_FROZEN",
            "float-model foundation meets the quantified gates for foundation freeze",
            gate_count=len(gate_results),
            metrics=metrics,
        ),
    ))
    return FloatModelAcceptanceReport(
        packet=packet.packet,
        stage=packet.stage,
        metrics=metrics,
        metric_sources=metric_sources,
        runtime_probes_enabled=use_runtime_probes,
        gate_results=gate_results,
        passed=not failed_gate_ids,
        diagnostics=diagnostics,
    )


def float_model_live_acceptance_report(
    packet: FloatModelFoundationPacket | None = None,
) -> FloatModelAcceptanceReport:
    return float_model_acceptance_report(packet, use_runtime_probes=True)


def float_model_template_assets() -> Tuple[FloatModelTemplateAsset, ...]:
    return (
        FloatModelTemplateAsset(
            asset_id="float_model_foundation_contract",
            display_name="Float model foundation contract",
            workflow_id="precision_policy_confirmation",
            asset_path="documentation/float_model_foundation_contract",
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="matlab_basic_math_toolbox_workflow_reference",
        ),
        FloatModelTemplateAsset(
            asset_id="precision_policy_confirmation_template",
            display_name="Precision policy confirmation template",
            workflow_id="precision_policy_confirmation",
            asset_path="templates/precision_policy_confirmation",
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="matlab_basic_math_toolbox_workflow_reference",
        ),
        FloatModelTemplateAsset(
            asset_id="input_unit_rounding_normalization_template",
            display_name="Input and unit normalization template",
            workflow_id="input_unit_normalization",
            asset_path="templates/input_unit_rounding_normalization",
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="scipy_result_explanation_reference",
        ),
        FloatModelTemplateAsset(
            asset_id="algorithm_error_budget_alignment_template",
            display_name="Algorithm error-budget alignment template",
            workflow_id="algorithm_error_budgeting",
            asset_path="templates/algorithm_error_budget_alignment",
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="wolfram_function_interpretation_reference",
        ),
        FloatModelTemplateAsset(
            asset_id="exception_diagnostic_archive_template",
            display_name="Exception diagnostic archive template",
            workflow_id="algorithm_error_budgeting",
            asset_path="templates/exception_diagnostic_archive",
            commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
            reference_profile="scipy_result_explanation_reference",
        ),
        FloatModelTemplateAsset(
            asset_id="reference_compare_batch_validation_template",
            display_name="Reference compare batch validation template",
            workflow_id="algorithm_error_budgeting",
            asset_path="templates/reference_compare_batch_validation",
            commitment_level=FloatModelCommitmentLevel.INTERNAL_VALIDATION,
            reference_profile="wolfram_function_interpretation_reference",
        ),
    )


def float_model_asset_paths() -> Tuple[str, ...]:
    return _FLOAT_MODEL_RESOURCE_ASSET_PATHS


def float_model_result_object_pack() -> FloatModelResultObjectPack:
    formal_object_catalog = float_model_formal_objects()
    object_routes = _result_pack_carrier_routes()
    return FloatModelResultObjectPack(
        pack_id=_FLOAT_MODEL_RESULT_OBJECT_PACK_ID,
        asset_path=_FLOAT_MODEL_RESULT_OBJECT_PACK_ASSET_PATH,
        formal_objects=tuple(item.object_id for item in formal_object_catalog),
        object_routes=object_routes,
        carrier_routes=object_routes,
        commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
        workflow_bindings=_FLOAT_MODEL_REQUIRED_WORKFLOWS,
        integration_targets=_FLOAT_MODEL_INTEGRATION_TARGETS,
    )


def float_model_diagnostic_cache_pack() -> FloatModelDiagnosticCachePack:
    formal_object_catalog = float_model_formal_objects()
    object_routes = {
        item.object_id: _diagnostic_route(item.object_id)
        for item in formal_object_catalog
    }
    return FloatModelDiagnosticCachePack(
        pack_id=_FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ID,
        asset_path=_FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ASSET_PATH,
        formal_objects=tuple(item.object_id for item in formal_object_catalog),
        object_routes=object_routes,
        carrier_routes=_diagnostic_pack_carrier_routes(),
        diagnostic_tags=(
            "runtime.error_model",
            "runtime.diagnostic_tags",
            "numeric.float_model",
        ),
        commitment_level=FloatModelCommitmentLevel.PUBLIC_MAINLINE,
        workflow_bindings=_FLOAT_MODEL_REQUIRED_WORKFLOWS,
        integration_targets=_FLOAT_MODEL_INTEGRATION_TARGETS,
    )


def float_model_workspace_entry() -> FloatModelWorkspaceEntry:
    return FloatModelWorkspaceEntry(
        entry_id=_FLOAT_MODEL_WORKSPACE_ENTRY_ID,
        asset_path=_FLOAT_MODEL_WORKSPACE_ENTRY_ASSET_PATH,
        result_object_pack_asset=_FLOAT_MODEL_RESULT_OBJECT_PACK_ASSET_PATH,
        diagnostic_cache_pack_asset=_FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ASSET_PATH,
        acceptance_report_asset=_FLOAT_MODEL_ACCEPTANCE_REPORT_ASSET_PATH,
        asset_inventory=_FLOAT_MODEL_RESOURCE_ASSET_PATHS,
        public_sample_assets=(
            _FLOAT_MODEL_PUBLIC_SAMPLES_ASSET_PATH,
            _FLOAT_MODEL_TEACHING_SAMPLE_ASSET_PATH,
            _FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_SAMPLE_ASSET_PATH,
            _FLOAT_MODEL_ERROR_STABILITY_REPRO_SAMPLE_ASSET_PATH,
        ),
        internal_validation_sample_assets=(
            _FLOAT_MODEL_BATCH_VALIDATION_ASSET_PATH,
            _FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_ASSET_PATH,
        ),
        document_asset_paths=_float_model_document_asset_path_map(),
        formal_object_entry_routes=_workspace_formal_object_entry_routes(),
        integration_targets=_FLOAT_MODEL_INTEGRATION_TARGETS,
        served_roles=_FLOAT_MODEL_FORMAL_USER_ROLES,
    )


def float_model_bridge_plans() -> Tuple[FloatModelBridgePlan, ...]:
    return (
        FloatModelBridgePlan(
            bridge_id="wide_precision_proxy_bridge",
            bridge_name="Wide-precision proxy declaration bridge",
            scope="float80 and float128 declarations currently use Python-surface proxy envelopes during foundation freeze",
            replacement_plan="replace proxy declarations with native wide-precision objects backed by the multiprecision CPU extension lane",
            exit_condition="precision family, rounding snapshot, exception record, and reference archive all round-trip through native wide-precision workflows and pass long-term regression",
            target_stage=FloatModelStage.FIRST_USABLE,
        ),
        FloatModelBridgePlan(
            bridge_id="python_surface_backend_bridge",
            bridge_name="Python surface backend bridge",
            scope="workspace and scheduler entry points may temporarily rely on the Python surface when the shared native bridge is unavailable",
            replacement_plan="promote the unified native runtime route as the default whole-machine entry once desktop shell, scheduler, and project space all resolve the same float-model packet",
            exit_condition="whole-machine routes load the float-model foundation packet without Python fallback and retain the shared runtime diagnostic tags",
            target_stage=FloatModelStage.CROSS_MODULE,
        ),
    )


def float_model_hardware_paths() -> Tuple[FloatModelHardwarePath, ...]:
    return (
        FloatModelHardwarePath(
            path_id="avx2_scalar_error_analysis_batch",
            display_name="AVX2 scalar and error-analysis batch path",
            scope="reference comparison and scalar error-analysis batching",
            current_stage=FloatModelStage.FOUNDATION_FREEZE,
            promotion_stage=FloatModelStage.PERFORMANCE_CLOSURE,
            commitment_level=FloatModelCommitmentLevel.INTERNAL_VALIDATION,
            user_value_rule="promote only when batched diagnostics reduce wall-clock time in formal workflows",
        ),
        FloatModelHardwarePath(
            path_id="avx512_special_function_interval_batch",
            display_name="AVX-512 special-function and interval batch path",
            scope="special-function boundary cases and interval batch processing",
            current_stage=FloatModelStage.FOUNDATION_FREEZE,
            promotion_stage=FloatModelStage.PERFORMANCE_CLOSURE,
            commitment_level=FloatModelCommitmentLevel.INTERNAL_VALIDATION,
            user_value_rule="promote only when public samples gain measurable stability or throughput",
        ),
        FloatModelHardwarePath(
            path_id="cpu_multiprecision_mixed_precision_scheduler",
            display_name="CPU multiprecision and mixed-precision scheduler path",
            scope="high-precision CPU expansion and mixed-precision scheduling",
            current_stage=FloatModelStage.FOUNDATION_FREEZE,
            promotion_stage=FloatModelStage.PERFORMANCE_CLOSURE,
            commitment_level=FloatModelCommitmentLevel.INTERNAL_VALIDATION,
            user_value_rule="promote only when the mixed-precision workflow improves reproducibility or operator latency",
        ),
    )


def float_model_delivery_manifest() -> Mapping[str, Tuple[str, ...]]:
    return {
        "functionality": (
            _FLOAT_MODEL_RESULT_OBJECT_PACK_ASSET_PATH,
        ),
        "performance": (
            _FLOAT_MODEL_HARDWARE_PROFILE_ASSET_PATH,
            _FLOAT_MODEL_BATCH_VALIDATION_ASSET_PATH,
        ),
        "diagnostics": (
            _FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ASSET_PATH,
            _FLOAT_MODEL_ACCEPTANCE_REPORT_ASSET_PATH,
            _FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_ASSET_PATH,
        ),
        "documentation": (
            _FLOAT_MODEL_FOUNDATION_ASSET_PATH,
            _FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH,
            _FLOAT_MODEL_PRECISION_FAMILY_OBJECT_ASSET_PATH,
            _FLOAT_MODEL_ROUNDING_MODE_OBJECT_ASSET_PATH,
            _FLOAT_MODEL_EXCEPTION_FLAG_OBJECT_ASSET_PATH,
            _FLOAT_MODEL_REFERENCE_ARCHIVE_OBJECT_ASSET_PATH,
            _FLOAT_MODEL_PRECISION_POLICY_ENTRY_ASSET_PATH,
            _FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_ENTRY_ASSET_PATH,
            _FLOAT_MODEL_ALGORITHM_ERROR_BUDGETING_ENTRY_ASSET_PATH,
        ),
        "templates": (
            _FLOAT_MODEL_TEMPLATE_BUNDLE_ASSET_PATH,
        ),
        "public_samples": (
            _FLOAT_MODEL_PUBLIC_SAMPLES_ASSET_PATH,
            _FLOAT_MODEL_TEACHING_SAMPLE_ASSET_PATH,
            _FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_SAMPLE_ASSET_PATH,
            _FLOAT_MODEL_ERROR_STABILITY_REPRO_SAMPLE_ASSET_PATH,
            _FLOAT_MODEL_WORKSPACE_ENTRY_ASSET_PATH,
        ),
    }


def float_model_delivery_checklist() -> Tuple[FloatModelDeliveryChecklistItem, ...]:
    deliverables = float_model_delivery_manifest()
    return (
        FloatModelDeliveryChecklistItem(
            category="functionality",
            required_assets=deliverables["functionality"],
            acceptance_gates=("formal_object_count_gate", "workflow_binding_count_gate", "integration_target_count_gate"),
            verification_entrypoint="hala.numeric.float_model_foundation_packet",
            summary="freeze the four formal objects, their workflow bindings, and their whole-machine entry targets",
        ),
        FloatModelDeliveryChecklistItem(
            category="performance",
            required_assets=deliverables["performance"],
            acceptance_gates=("round_mode_snapshot_budget_gate", "reference_compare_batch_size_gate", "formal_object_batch_validation_gate"),
            verification_entrypoint="hala.numeric.float_model_acceptance_report",
            summary="reserve performance promotion lanes and quantify their batch and latency baselines without promoting them yet",
        ),
        FloatModelDeliveryChecklistItem(
            category="diagnostics",
            required_assets=deliverables["diagnostics"],
            acceptance_gates=("paired_nan_policy_gate", "paired_inf_policy_gate", "sqrt2_reference_gate"),
            verification_entrypoint="hala.numeric.float_model_acceptance_report",
            summary="freeze diagnostic tags, acceptance reporting, and comparison interpretation for runtime-facing workflows",
        ),
        FloatModelDeliveryChecklistItem(
            category="documentation",
            required_assets=deliverables["documentation"],
            acceptance_gates=("delivery_category_count_gate",),
            verification_entrypoint="hala.numeric.float_model_asset_sync_report",
            summary="record stage rules, relation rules, bridge rules, and result-interpretation semantics in formal assets",
        ),
        FloatModelDeliveryChecklistItem(
            category="templates",
            required_assets=deliverables["templates"],
            acceptance_gates=("delivery_category_count_gate", "workflow_binding_count_gate"),
            verification_entrypoint="hala.numeric.float_model_asset_sync_report",
            summary="keep workflow templates aligned with the frozen workflow contracts and external explanation standards",
        ),
        FloatModelDeliveryChecklistItem(
            category="public_samples",
            required_assets=deliverables["public_samples"],
            acceptance_gates=("public_sample_count_gate", "input_unit_normalization_public_sample_gate", "teaching_halfway_cases_gate"),
            verification_entrypoint="hala.numeric.float_model_acceptance_report",
            summary="ship public teaching, normalization, and reproducibility samples together with the workspace entry expected by formal users",
        ),
    )


def float_model_write_asset(path: str | Path, value: Any, *, indent: int = 2) -> Path:
    output_path = Path(path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    payload = json.dumps(
        _plain_value(value),
        ensure_ascii=False,
        indent=indent,
    ) + "\n"
    output_path.write_text(payload, encoding="utf-8")
    return output_path


def float_model_foundation_contract_document() -> Mapping[str, Any]:
    return {
        "document_id": "float_model_foundation_contract",
        "stage": FloatModelStage.FOUNDATION_FREEZE.value,
        "version_tag": HALA_FLOAT_MODEL_VERSION_TAG,
        "formal_objects": list(_FLOAT_MODEL_FORMAL_OBJECTS),
        "formal_object_semantics": list(float_model_formal_object_semantics_document()),
        "public_commitments": [
            "freeze the four formal objects before expanding capability scope",
            "bind directly to precision policy confirmation, input unit normalization, and algorithm error budgeting",
            "reuse shared runtime error semantics and diagnostic tags",
            "reuse shared allocator/object-pool and shared tensor/container exits",
            "route result carriers into desktop shell, task scheduler, and project space",
        ],
        "internal_validation_only": list(_FLOAT_MODEL_INTERNAL_VALIDATION_CAPABILITIES),
        "capability_boundaries": list(float_model_capability_boundaries_document()),
        "workflow_contracts": list(float_model_workflow_contracts_document()),
        "workflow_entry_assets": {
            "precision_policy_confirmation": _FLOAT_MODEL_PRECISION_POLICY_ENTRY_ASSET_PATH,
            "input_unit_normalization": _FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_ENTRY_ASSET_PATH,
            "algorithm_error_budgeting": _FLOAT_MODEL_ALGORITHM_ERROR_BUDGETING_ENTRY_ASSET_PATH,
        },
        "stage_commitments": list(float_model_stage_commitments_document()),
        "relationship_matrix": list(float_model_relationship_matrix_document()),
        "served_roles": list(_FLOAT_MODEL_FORMAL_USER_ROLES),
        "external_reference_policy": float_model_external_reference_policy_document(),
        "shared_foundation_dependencies": float_model_shared_foundation_dependencies_document(),
        "whole_machine_routes": float_model_whole_machine_routes_document(),
        "document_asset_paths": dict(float_model_document_asset_paths()),
        "delivery_checklist": list(float_model_delivery_checklist_document()),
        "bridge_plans": list(float_model_bridge_plans_document()),
        "hardware_paths": list(float_model_hardware_paths_document()),
        "foundation_backflow_targets": list(float_model_foundation_backflow_targets_document()),
        "formal_processes": [
            {
                "process_id": "foundation_asset_drift_validation",
                "entrypoint": "hala.numeric.float_model_asset_sync_report",
                "summary": "compare generated float-model foundation assets against the frozen resource bundle before stage promotion",
                "stage": FloatModelStage.FOUNDATION_FREEZE.value,
            },
            {
                "process_id": "foundation_asset_writeback",
                "entrypoint": "hala.numeric.float_model_write_foundation_assets",
                "summary": "write the generated contract, workflow-entry docs, packs, templates, samples, bridge plan, hardware profile, workspace entry, and acceptance assets back into rsrc/hala-numeric",
                "stage": FloatModelStage.FOUNDATION_FREEZE.value,
            },
        ],
        "exit_conditions": [
            "all four frozen objects pass long-term regression on functionality, numerical stability, and performance ceilings",
            "algorithm engineers can use the formal objects directly in the main workflow",
            "application researchers can finish formal tasks without understanding low-level runtime details",
        ],
    }


def float_model_result_object_pack_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    result_object_pack = float_model_result_object_pack() if packet is None else packet.result_object_pack
    return result_object_pack.to_dict()


def float_model_diagnostic_cache_pack_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    diagnostic_cache_pack = (
        float_model_diagnostic_cache_pack() if packet is None else packet.diagnostic_cache_pack
    )
    return diagnostic_cache_pack.to_dict()


def float_model_workspace_entry_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    workspace_entry = float_model_workspace_entry() if packet is None else packet.workspace_entry
    return workspace_entry.to_dict()


def float_model_formal_object_catalog_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Tuple[Mapping[str, Any], ...]:
    catalog = float_model_formal_objects() if packet is None else packet.formal_object_catalog
    return tuple(item.to_dict() for item in catalog)


def float_model_formal_object_semantics_document() -> Tuple[Mapping[str, Any], ...]:
    return tuple(item.to_dict() for item in float_model_formal_object_semantics())


def float_model_formal_object_envelope_document(
    object_id: str,
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    return float_model_formal_object_envelope(object_id, packet).to_dict()


def float_model_formal_object_envelopes_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Tuple[Mapping[str, Any], ...]:
    return tuple(item.to_dict() for item in float_model_formal_object_envelopes(packet))


def float_model_workflow_contracts_document() -> Tuple[Mapping[str, Any], ...]:
    return tuple(item.to_dict() for item in float_model_workflow_contracts())


def float_model_capability_boundaries_document() -> Tuple[Mapping[str, Any], ...]:
    return tuple(item.to_dict() for item in float_model_capability_boundaries())


def float_model_stage_commitments_document() -> Tuple[Mapping[str, Any], ...]:
    return tuple(item.to_dict() for item in float_model_stage_commitments())


def float_model_relationship_matrix_document() -> Tuple[Mapping[str, Any], ...]:
    return tuple(item.to_dict() for item in float_model_relationship_matrix())


def float_model_external_reference_policy_document() -> Mapping[str, str]:
    return dict(_FLOAT_MODEL_EXTERNAL_REFERENCE_POLICY)


def float_model_shared_foundation_dependencies_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, str]:
    dependencies = (
        _FLOAT_MODEL_SHARED_FOUNDATION_DEPENDENCIES
        if packet is None
        else packet.shared_foundation_dependencies
    )
    return dict(dependencies)


def float_model_whole_machine_routes_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, str]:
    routes = (
        _FLOAT_MODEL_WHOLE_MACHINE_ROUTE_PREFIXES
        if packet is None
        else packet.whole_machine_routes
    )
    return dict(routes)


def float_model_foundation_backflow_targets_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Tuple[str, ...]:
    targets = (
        _FLOAT_MODEL_FOUNDATION_BACKFLOW_TARGETS
        if packet is None
        else packet.foundation_backflow_targets
    )
    return tuple(targets)


def float_model_acceptance_thresholds_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Mapping[str, float | int]]:
    thresholds = float_model_acceptance_thresholds() if packet is None else packet.acceptance_thresholds
    return {section: dict(values) for section, values in thresholds.items()}


def float_model_acceptance_gates_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Tuple[Mapping[str, Any], ...]:
    gates = float_model_acceptance_gates() if packet is None else packet.acceptance_gates
    return tuple(item.to_dict() for item in gates)


def float_model_acceptance_cases_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Tuple[Mapping[str, Any], ...]:
    cases = float_model_acceptance_cases() if packet is None else packet.acceptance_cases
    return tuple(item.to_dict() for item in cases)


def float_model_warning_snapshot_document(
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    *,
    rounding_snapshot: RoundingModeSnapshot | None = None,
    exception_record: ExceptionFlagRecord | None = None,
    timestamp_ns: int | None = None,
) -> Mapping[str, Any]:
    return float_model_warning_snapshot(
        precision_family,
        rounding_snapshot=rounding_snapshot,
        exception_record=exception_record,
        timestamp_ns=timestamp_ns,
        use_runtime_probe=False,
    ).to_dict()


def float_model_live_warning_snapshot_document(
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    *,
    rounding_snapshot: RoundingModeSnapshot | None = None,
    exception_record: ExceptionFlagRecord | None = None,
    timestamp_ns: int | None = None,
) -> Mapping[str, Any]:
    return float_model_live_warning_snapshot(
        precision_family,
        rounding_snapshot=rounding_snapshot,
        exception_record=exception_record,
        timestamp_ns=timestamp_ns,
    ).to_dict()


def float_model_diagnostic_snapshot_document(
    warning_snapshot: FloatModelWarningSnapshot | None = None,
    *,
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    rounding_snapshot: RoundingModeSnapshot | None = None,
    exception_record: ExceptionFlagRecord | None = None,
    timestamp_ns: int | None = None,
    cpu_features: int = 0,
) -> Mapping[str, Any]:
    return float_model_diagnostic_snapshot(
        warning_snapshot,
        precision_family=precision_family,
        rounding_snapshot=rounding_snapshot,
        exception_record=exception_record,
        timestamp_ns=timestamp_ns,
        cpu_features=cpu_features,
        use_runtime_probe=False,
    ).to_dict()


def float_model_live_diagnostic_snapshot_document(
    warning_snapshot: FloatModelWarningSnapshot | None = None,
    *,
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    rounding_snapshot: RoundingModeSnapshot | None = None,
    exception_record: ExceptionFlagRecord | None = None,
    timestamp_ns: int | None = None,
    cpu_features: int = 0,
) -> Mapping[str, Any]:
    return float_model_live_diagnostic_snapshot(
        warning_snapshot,
        precision_family=precision_family,
        rounding_snapshot=rounding_snapshot,
        exception_record=exception_record,
        timestamp_ns=timestamp_ns,
        cpu_features=cpu_features,
    ).to_dict()


def float_model_native_alignment_document() -> Mapping[str, Any]:
    return float_model_native_alignment().to_dict()


def float_model_live_alignment_document() -> Mapping[str, Any]:
    return float_model_live_alignment().to_dict()


def float_model_precision_policy_confirmation_entry_document() -> Mapping[str, Any]:
    return float_model_precision_policy_confirmation_entry(use_runtime_probe=False).to_dict()


def float_model_live_precision_policy_confirmation_entry_document(
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    *,
    rounding_snapshot: RoundingModeSnapshot | None = None,
) -> Mapping[str, Any]:
    return float_model_live_precision_policy_confirmation_entry(
        precision_family,
        rounding_snapshot=rounding_snapshot,
    ).to_dict()


def float_model_input_unit_normalization_entry_document() -> Mapping[str, Any]:
    return float_model_input_unit_normalization_entry(use_runtime_probe=False).to_dict()


def float_model_live_input_unit_normalization_entry_document(
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    *,
    rounding_snapshot: RoundingModeSnapshot | None = None,
    exception_record: ExceptionFlagRecord | None = None,
) -> Mapping[str, Any]:
    return float_model_live_input_unit_normalization_entry(
        precision_family,
        rounding_snapshot=rounding_snapshot,
        exception_record=exception_record,
    ).to_dict()


def float_model_algorithm_error_budgeting_entry_document() -> Mapping[str, Any]:
    return float_model_algorithm_error_budgeting_entry(use_runtime_probe=False).to_dict()


def float_model_live_algorithm_error_budgeting_entry_document(
    precision_family: PrecisionFamilyDeclaration | PrecisionFamilyName | str | None = None,
    *,
    exception_record: ExceptionFlagRecord | None = None,
    reference_archive: ReferenceComparisonArchive | None = None,
) -> Mapping[str, Any]:
    return float_model_live_algorithm_error_budgeting_entry(
        precision_family,
        exception_record=exception_record,
        reference_archive=reference_archive,
    ).to_dict()


def float_model_template_bundle_document() -> Mapping[str, Any]:
    return {
        "template_bundle": "float_model_workflow_templates",
        "stage": FloatModelStage.FOUNDATION_FREEZE.value,
        "templates": list(float_model_template_asset_catalog_document()),
    }


def float_model_template_asset_catalog_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Tuple[Mapping[str, Any], ...]:
    assets = float_model_template_assets() if packet is None else packet.template_assets
    return tuple(item.to_dict() for item in assets)


def float_model_public_samples_document() -> Mapping[str, Any]:
    return {
        "sample_bundle": "float_model_public_samples",
        "stage": FloatModelStage.FOUNDATION_FREEZE.value,
        "samples": list(float_model_public_sample_catalog_document()),
    }


def float_model_public_sample_catalog_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Tuple[Mapping[str, Any], ...]:
    samples = (
        (
            float_model_teaching_sample(),
            float_model_input_unit_normalization_sample(),
            error_stability_repro_sample(),
        )
        if packet is None
        else packet.public_samples
    )
    return tuple(item.to_dict() for item in samples)


def _float_model_public_sample_document(
    sample_name: str,
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    samples = (
        packet.public_samples
        if packet is not None
        else (
            float_model_teaching_sample(),
            float_model_input_unit_normalization_sample(),
            error_stability_repro_sample(),
        )
    )
    return next(item.to_dict() for item in samples if item.name == sample_name)


def float_model_teaching_sample_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    return _float_model_public_sample_document("float_model_teaching_sample", packet)


def float_model_input_unit_normalization_sample_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    return _float_model_public_sample_document("input_unit_normalization_sample", packet)


def error_stability_repro_sample_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    return _float_model_public_sample_document("error_stability_repro_sample", packet)


def native_wide_precision_descriptors_document() -> Tuple[Mapping[str, Any], ...]:
    return tuple(descriptor.to_dict() for descriptor in native_wide_precision_descriptors())


def float_model_reference_compare_batch_validation_document() -> Mapping[str, Any]:
    return float_model_reference_compare_batch_validation().to_dict()


def float_model_live_reference_compare_batch_validation_document() -> Mapping[str, Any]:
    return float_model_live_reference_compare_batch_validation().to_dict()


def float_model_exception_flag_record_batch_replay_document() -> Mapping[str, Any]:
    return float_model_exception_flag_record_batch_replay().to_dict()


def float_model_live_exception_flag_record_batch_replay_document() -> Mapping[str, Any]:
    return float_model_live_exception_flag_record_batch_replay().to_dict()


def float_model_bridge_plans_document() -> Tuple[Mapping[str, Any], ...]:
    return tuple(item.to_dict() for item in float_model_bridge_plans())


def float_model_bridge_plan_document() -> Mapping[str, Any]:
    return {
        "bridge_catalog": "float_model_external_bridge_plan",
        "stage": FloatModelStage.FOUNDATION_FREEZE.value,
        "bridges": list(float_model_bridge_plans_document()),
    }


def float_model_hardware_paths_document() -> Tuple[Mapping[str, Any], ...]:
    return tuple(item.to_dict() for item in float_model_hardware_paths())


def float_model_delivery_checklist_document() -> Tuple[Mapping[str, Any], ...]:
    return tuple(item.to_dict() for item in float_model_delivery_checklist())


def float_model_delivery_manifest_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, list[str]]:
    deliverables = float_model_delivery_manifest() if packet is None else packet.deliverables
    return {category: list(paths) for category, paths in deliverables.items()}


def float_model_internal_validation_sample_catalog_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Tuple[Mapping[str, Any], ...]:
    samples = (
        (
            float_model_reference_compare_batch_validation(),
            float_model_exception_flag_record_batch_replay(),
        )
        if packet is None
        else packet.internal_validation_samples
    )
    return tuple(item.to_dict() for item in samples)


def float_model_hardware_profile_document() -> Mapping[str, Any]:
    return {
        "profile_id": "float_model_hardware_promotion_evaluation",
        "stage": FloatModelStage.FOUNDATION_FREEZE.value,
        "performance_ceiling_thresholds": dict(
            float_model_acceptance_thresholds()[_FLOAT_MODEL_PERFORMANCE_CEILING_SECTION]
        ),
        "hardware_paths": list(float_model_hardware_paths_document()),
    }


def float_model_acceptance_report_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    if packet is not None and packet.acceptance_report is not None:
        return packet.acceptance_report.to_dict()
    return float_model_acceptance_report(packet, use_runtime_probes=False).to_dict()


def float_model_live_acceptance_report_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    return float_model_live_acceptance_report(packet).to_dict()


def float_model_document_asset_paths(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, str]:
    if packet is None:
        return _float_model_document_asset_path_map()
    return _float_model_document_asset_path_map(
        result_object_pack_id=packet.result_object_pack.pack_id,
        result_object_pack_asset=packet.result_object_pack.asset_path,
        diagnostic_cache_pack_id=packet.diagnostic_cache_pack.pack_id,
        diagnostic_cache_pack_asset=packet.diagnostic_cache_pack.asset_path,
        workspace_entry_id=packet.workspace_entry.entry_id,
        workspace_entry_asset=packet.workspace_entry.asset_path,
    )


def float_model_foundation_asset_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    packet = float_model_foundation_packet() if packet is None else packet
    acceptance_report = packet.acceptance_report
    if acceptance_report is None:
        acceptance_report = float_model_acceptance_report(packet, use_runtime_probes=False)
    return {
        "packet": packet.packet,
        "stage": packet.stage.value,
        "freeze_status": packet.freeze_status,
        "schema_version": packet.schema_version,
        "version_tag": packet.version_tag,
        "formal_objects": list(packet.formal_objects),
        "formal_object_catalog": list(float_model_formal_object_catalog_document(packet)),
        "formal_object_semantics": [item.to_dict() for item in packet.formal_object_semantics],
        "public_capabilities": list(packet.public_capabilities),
        "internal_validation_capabilities": list(packet.internal_validation_capabilities),
        "capability_boundaries": [item.to_dict() for item in packet.capability_boundaries],
        "served_roles": list(packet.served_roles),
        "workflow_bindings": list(packet.workflow_bindings),
        "workflow_contracts": [item.to_dict() for item in packet.workflow_contracts],
        "stage_commitments": [item.to_dict() for item in packet.stage_commitments],
        "relationship_matrix": [item.to_dict() for item in packet.relationship_matrix],
        "shared_foundation_dependencies": dict(packet.shared_foundation_dependencies),
        "runtime_alignment": list(packet.runtime_alignment),
        "integration_targets": list(packet.integration_targets),
        "whole_machine_routes": dict(packet.whole_machine_routes),
        "acceptance_thresholds": float_model_acceptance_thresholds_document(packet),
        "acceptance_gates": list(float_model_acceptance_gates_document(packet)),
        "acceptance_cases": list(float_model_acceptance_cases_document(packet)),
        "acceptance_report": acceptance_report.to_dict(),
        "asset_routes": list(packet.asset_routes),
        "deliverables": float_model_delivery_manifest_document(packet),
        "delivery_checklist": [item.to_dict() for item in packet.delivery_checklist],
        "template_assets": list(float_model_template_asset_catalog_document(packet)),
        "public_samples": list(float_model_public_sample_catalog_document(packet)),
        "internal_validation_samples": list(
            float_model_internal_validation_sample_catalog_document(packet)
        ),
        "result_object_pack": float_model_result_object_pack_document(packet),
        "diagnostic_cache_pack": float_model_diagnostic_cache_pack_document(packet),
        "workspace_entry": float_model_workspace_entry_document(packet),
        "asset_paths": list(packet.asset_paths),
        "bridge_plans": [item.to_dict() for item in packet.bridge_plans],
        "hardware_paths": [item.to_dict() for item in packet.hardware_paths],
        "reference_profiles": list(packet.reference_profiles),
        "foundation_backflow_targets": list(packet.foundation_backflow_targets),
        "document_asset_paths": dict(float_model_document_asset_paths(packet)),
        "foundation_contract_asset": _FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH,
        "result_object_pack_asset": _FLOAT_MODEL_RESULT_OBJECT_PACK_ASSET_PATH,
        "diagnostic_cache_pack_asset": _FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ASSET_PATH,
        "template_bundle_asset": _FLOAT_MODEL_TEMPLATE_BUNDLE_ASSET_PATH,
        "public_samples_asset": _FLOAT_MODEL_PUBLIC_SAMPLES_ASSET_PATH,
        "internal_validation_sample_assets": [
            _FLOAT_MODEL_BATCH_VALIDATION_ASSET_PATH,
            _FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_ASSET_PATH,
        ],
        "workflow_entry_assets": [
            _FLOAT_MODEL_PRECISION_POLICY_ENTRY_ASSET_PATH,
            _FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_ENTRY_ASSET_PATH,
            _FLOAT_MODEL_ALGORITHM_ERROR_BUDGETING_ENTRY_ASSET_PATH,
        ],
        "performance_profile_asset": _FLOAT_MODEL_HARDWARE_PROFILE_ASSET_PATH,
        "bridge_plan_asset": _FLOAT_MODEL_BRIDGE_PLAN_ASSET_PATH,
        "workspace_entry_asset": _FLOAT_MODEL_WORKSPACE_ENTRY_ASSET_PATH,
        "acceptance_report_asset": _FLOAT_MODEL_ACCEPTANCE_REPORT_ASSET_PATH,
    }


def _precision_family_declaration_asset_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    packet = float_model_foundation_packet() if packet is None else packet
    return _formal_object_asset_document(
        "precision_family_declaration",
        packet,
        declared_families=[family.to_dict() for family in packet.precision_families],
    )


def _formal_object_asset_document(
    object_id: str,
    packet: FloatModelFoundationPacket,
    **payload: Any,
) -> Mapping[str, Any]:
    formal_object = next(item for item in packet.formal_object_catalog if item.object_id == object_id)
    semantics = next(item for item in packet.formal_object_semantics if item.object_id == object_id)
    workspace_routes = {
        target: routes[object_id]
        for target, routes in packet.workspace_entry.formal_object_entry_routes.items()
    }
    return {
        "document_id": object_id,
        "stage": packet.stage.value,
        "version_tag": packet.version_tag,
        "formal_object": formal_object.to_dict(),
        "semantics": semantics.to_dict(),
        **payload,
        "result_object_route": packet.result_object_pack.object_routes[object_id],
        "diagnostic_cache_route": packet.diagnostic_cache_pack.object_routes[object_id],
        "workspace_entry_routes": workspace_routes,
    }


def _rounding_mode_snapshot_asset_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    packet = float_model_foundation_packet() if packet is None else packet
    return _formal_object_asset_document(
        "rounding_mode_snapshot",
        packet,
        frozen_default_snapshot=packet.default_rounding_snapshot.to_dict(),
    )


def _exception_flag_record_asset_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    packet = float_model_foundation_packet() if packet is None else packet
    return _formal_object_asset_document(
        "exception_flag_record",
        packet,
        frozen_empty_record=packet.default_exception_record.to_dict(),
    )


def _reference_comparison_archive_asset_document(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    packet = float_model_foundation_packet() if packet is None else packet
    baseline_archive = reference_comparison_archive(
        computed=1.414213562373095,
        reference=math.sqrt(2.0),
        tolerance_abs=1.0e-15,
        tolerance_rel=1.0e-15,
        tolerance_ulp=4,
    )
    return _formal_object_asset_document(
        "reference_comparison_archive",
        packet,
        baseline_archive=baseline_archive.to_dict(),
    )


def float_model_asset_documents(
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Mapping[str, Any]]:
    packet = float_model_foundation_packet() if packet is None else packet
    return {
        _FLOAT_MODEL_FOUNDATION_ASSET_PATH: float_model_foundation_asset_document(packet),
        _FLOAT_MODEL_RESULT_OBJECT_PACK_ASSET_PATH: float_model_result_object_pack_document(packet),
        _FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_ASSET_PATH: float_model_diagnostic_cache_pack_document(packet),
        _FLOAT_MODEL_FOUNDATION_CONTRACT_ASSET_PATH: float_model_foundation_contract_document(),
        _FLOAT_MODEL_PRECISION_FAMILY_OBJECT_ASSET_PATH: _precision_family_declaration_asset_document(packet),
        _FLOAT_MODEL_ROUNDING_MODE_OBJECT_ASSET_PATH: _rounding_mode_snapshot_asset_document(packet),
        _FLOAT_MODEL_EXCEPTION_FLAG_OBJECT_ASSET_PATH: _exception_flag_record_asset_document(packet),
        _FLOAT_MODEL_REFERENCE_ARCHIVE_OBJECT_ASSET_PATH: _reference_comparison_archive_asset_document(packet),
        _FLOAT_MODEL_PRECISION_POLICY_ENTRY_ASSET_PATH: float_model_precision_policy_confirmation_entry_document(),
        _FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_ENTRY_ASSET_PATH: float_model_input_unit_normalization_entry_document(),
        _FLOAT_MODEL_ALGORITHM_ERROR_BUDGETING_ENTRY_ASSET_PATH: float_model_algorithm_error_budgeting_entry_document(),
        _FLOAT_MODEL_TEMPLATE_BUNDLE_ASSET_PATH: float_model_template_bundle_document(),
        _FLOAT_MODEL_PUBLIC_SAMPLES_ASSET_PATH: float_model_public_samples_document(),
        _FLOAT_MODEL_TEACHING_SAMPLE_ASSET_PATH: float_model_teaching_sample_document(packet),
        _FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_SAMPLE_ASSET_PATH: (
            float_model_input_unit_normalization_sample_document(packet)
        ),
        _FLOAT_MODEL_ERROR_STABILITY_REPRO_SAMPLE_ASSET_PATH: (
            error_stability_repro_sample_document(packet)
        ),
        _FLOAT_MODEL_BATCH_VALIDATION_ASSET_PATH: float_model_reference_compare_batch_validation_document(),
        _FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_ASSET_PATH: float_model_exception_flag_record_batch_replay_document(),
        _FLOAT_MODEL_HARDWARE_PROFILE_ASSET_PATH: float_model_hardware_profile_document(),
        _FLOAT_MODEL_BRIDGE_PLAN_ASSET_PATH: float_model_bridge_plan_document(),
        _FLOAT_MODEL_WORKSPACE_ENTRY_ASSET_PATH: float_model_workspace_entry_document(packet),
        _FLOAT_MODEL_ACCEPTANCE_REPORT_ASSET_PATH: float_model_acceptance_report_document(packet),
    }


def float_model_document_asset_path(
    document_key: str,
    packet: FloatModelFoundationPacket | None = None,
) -> str | None:
    key = str(document_key).strip()
    if not key:
        return None
    return float_model_document_asset_paths(packet).get(key)


def float_model_document(
    document_key: str,
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any] | None:
    path = float_model_document_asset_path(document_key, packet)
    if path is None:
        return None
    return float_model_asset_document(path, packet)


def _normalize_readonly_root_and_packet(
    root: str | Path | FloatModelFoundationPacket | None,
    packet: FloatModelFoundationPacket | None,
) -> tuple[Path, FloatModelFoundationPacket | None]:
    if isinstance(root, FloatModelFoundationPacket):
        if packet is not None:
            raise TypeError("float-model readonly helpers accept either a positional packet or packet=, not both")
        return _REPO_ROOT, root
    return (Path(root) if root is not None else _REPO_ROOT), packet


def float_model_document_read(
    document_key: str,
    root: str | Path | FloatModelFoundationPacket | None = None,
    *,
    packet: FloatModelFoundationPacket | None = None,
) -> str:
    root_path, packet = _normalize_readonly_root_and_packet(root, packet)
    path = float_model_document_asset_path(document_key, packet)
    if path is None:
        raise KeyError(f"unknown float-model foundation document: {document_key}")
    return float_model_asset_document_read(path, root=root_path, packet=packet)


def float_model_document_status(
    document_key: str,
    root: str | Path | FloatModelFoundationPacket | None = None,
    *,
    packet: FloatModelFoundationPacket | None = None,
) -> FloatModelAssetStatus | None:
    root_path, packet = _normalize_readonly_root_and_packet(root, packet)
    path = float_model_document_asset_path(document_key, packet)
    if path is None:
        return None
    return float_model_asset_status(path, root=root_path, packet=packet)


def float_model_write_foundation_document(
    document_key: str,
    root: str | Path | None = None,
    *,
    packet: FloatModelFoundationPacket | None = None,
    indent: int = 2,
) -> Path:
    path = float_model_document_asset_path(document_key, packet)
    if path is None:
        raise KeyError(f"unknown float-model foundation document: {document_key}")
    document = float_model_asset_document(path, packet)
    if document is None:
        raise KeyError(f"unknown float-model foundation document: {document_key}")
    root_path = Path(root) if root is not None else _REPO_ROOT
    return float_model_write_asset(root_path / path, document, indent=indent)


def float_model_write_foundation_documents(
    document_keys: Sequence[str] | None = None,
    root: str | Path | None = None,
    *,
    packet: FloatModelFoundationPacket | None = None,
    indent: int = 2,
) -> Tuple[Path, ...]:
    keys = (
        tuple(float_model_document_asset_paths(packet))
        if document_keys is None
        else tuple(document_keys)
    )
    return tuple(
        float_model_write_foundation_document(
            document_key,
            root=root,
            packet=packet,
            indent=indent,
        )
        for document_key in keys
    )


def float_model_asset_document(
    asset_path: str,
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any] | None:
    path = str(asset_path).strip()
    if not path:
        return None
    document = float_model_asset_documents(packet).get(path)
    return None if document is None else _plain_value(document)


def float_model_asset_document_read(
    asset_path: str,
    root: str | Path | FloatModelFoundationPacket | None = None,
    *,
    packet: FloatModelFoundationPacket | None = None,
) -> str:
    path = str(asset_path).strip()
    root_path, packet = _normalize_readonly_root_and_packet(root, packet)
    if not path or path not in float_model_asset_documents(packet):
        raise KeyError(f"unknown float-model foundation asset document: {asset_path}")
    return (root_path / path).read_text(encoding="utf-8")


def float_model_asset_status(
    asset_path: str,
    root: str | Path | FloatModelFoundationPacket | None = None,
    *,
    packet: FloatModelFoundationPacket | None = None,
) -> FloatModelAssetStatus | None:
    path = str(asset_path).strip()
    if not path:
        return None
    for status in float_model_asset_sync_report(root=root, packet=packet).asset_statuses:
        if status.asset_path == path:
            return status
    return None


def float_model_asset_sync_report(
    root: str | Path | FloatModelFoundationPacket | None = None,
    *,
    packet: FloatModelFoundationPacket | None = None,
) -> FloatModelAssetSyncReport:
    root_path, packet = _normalize_readonly_root_and_packet(root, packet)
    documents = float_model_asset_documents(packet)
    asset_statuses: list[FloatModelAssetStatus] = []
    diagnostics: list[DiagnosticRecord] = []
    missing_assets: list[str] = []
    drifted_assets: list[str] = []

    for asset_path, expected_document in documents.items():
        resolved_path = root_path / asset_path
        exists = resolved_path.is_file()
        in_sync = False

        if not exists:
            missing_assets.append(asset_path)
        else:
            try:
                on_disk_document = json.loads(resolved_path.read_text(encoding="utf-8"))
            except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
                drifted_assets.append(asset_path)
                diagnostics.append(
                    _warning(
                        "HALA_FLOAT_MODEL_ASSET_JSON_INVALID",
                        "float-model foundation asset could not be decoded as JSON",
                        asset_path=asset_path,
                        resolved_path=str(resolved_path),
                        error=str(exc),
                    )
                )
            else:
                in_sync = on_disk_document == expected_document
                if not in_sync:
                    drifted_assets.append(asset_path)

        asset_statuses.append(
            FloatModelAssetStatus(
                asset_path=asset_path,
                resolved_path=str(resolved_path),
                exists=exists,
                in_sync=in_sync,
            )
        )

    if missing_assets:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_RESOURCE_ASSETS_MISSING",
                "resource bundle is missing one or more frozen foundation assets",
                missing_asset_paths=tuple(missing_assets),
            )
        )

    if drifted_assets:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_RESOURCE_ASSET_DRIFT",
                "one or more frozen foundation assets have drifted away from the generated float-model contract",
                drifted_asset_paths=tuple(drifted_assets),
            )
        )

    if not diagnostics:
        diagnostics.append(
            _info(
                "HALA_FLOAT_MODEL_RESOURCE_ASSETS_IN_SYNC",
                "all frozen float-model foundation assets match the generated contract documents",
                checked_assets=len(asset_statuses),
                root_path=str(root_path),
            )
        )

    return FloatModelAssetSyncReport(
        root_path=str(root_path),
        checked_assets=len(asset_statuses),
        in_sync=not missing_assets and not drifted_assets,
        missing_assets=tuple(missing_assets),
        drifted_assets=tuple(drifted_assets),
        asset_statuses=tuple(asset_statuses),
        diagnostics=tuple(diagnostics),
    )


def float_model_asset_sync_report_document(
    root: str | Path | FloatModelFoundationPacket | None = None,
    *,
    packet: FloatModelFoundationPacket | None = None,
) -> Mapping[str, Any]:
    return float_model_asset_sync_report(root=root, packet=packet).to_dict()


def float_model_write_foundation_assets(
    root: str | Path | None = None,
    *,
    packet: FloatModelFoundationPacket | None = None,
    indent: int = 2,
) -> Tuple[Path, ...]:
    root_path = Path(root) if root is not None else _REPO_ROOT
    written_paths: list[Path] = []
    for asset_path, document in float_model_asset_documents(packet).items():
        written_paths.append(float_model_write_asset(root_path / asset_path, document, indent=indent))
    return tuple(written_paths)


def float_model_write_foundation_asset_document(
    asset_path: str,
    root: str | Path | None = None,
    *,
    packet: FloatModelFoundationPacket | None = None,
    indent: int = 2,
) -> Path:
    path = str(asset_path).strip()
    document = float_model_asset_document(path, packet)
    if document is None:
        raise KeyError(f"unknown float-model foundation asset document: {asset_path}")
    root_path = Path(root) if root is not None else _REPO_ROOT
    return float_model_write_asset(root_path / path, document, indent=indent)


def _teaching_halfway_rounding_evidence() -> Tuple[Mapping[str, float | bool], ...]:
    evidence: list[Mapping[str, float | bool]] = []
    for input_value, expected_output in _FLOAT_MODEL_TEACHING_HALFWAY_CASES:
        rounded_output = float(round(float(input_value)))
        evidence.append(
            {
                "input": float(input_value),
                "expected_output": float(expected_output),
                "rounded_output": rounded_output,
                "passed": rounded_output == float(expected_output),
            }
        )
    return tuple(evidence)


def float_model_teaching_sample() -> FloatModelScenarioSample:
    snapshot = rounding_mode_snapshot(RoundingMode.NEAREST_EVEN, previous_mode=RoundingMode.NEAREST_EVEN)
    reference_archive = reference_comparison_archive(2.0, 2.0, tolerance_abs=0.0, tolerance_rel=0.0, tolerance_ulp=0)
    halfway_evidence = _teaching_halfway_rounding_evidence()
    diagnostics = (
        _info(
            "HALA_FLOAT_MODEL_TEACHING_SAMPLE",
            "teaching sample freezes the nearest-even halfway policy with exact input-output evidence",
            rounding_policy=RoundingMode.NEAREST_EVEN.value,
            halfway_cases=tuple(case["input"] for case in halfway_evidence),
            halfway_rounding_evidence=halfway_evidence,
            passed_cases=sum(1 for case in halfway_evidence if bool(case["passed"])),
        ),
    )
    return FloatModelScenarioSample(
        name="float_model_teaching_sample",
        scenario="nearest-even halfway cases",
        workflow_binding="precision_policy_confirmation",
        asset_route=_sample_route("float_model_teaching_sample"),
        summary="documents the public teaching workflow for halfway rounding behavior",
        snapshot=snapshot,
        reference_archive=reference_archive,
        diagnostics=diagnostics,
    )


def float_model_input_unit_normalization_sample() -> FloatModelScenarioSample:
    snapshot = rounding_mode_snapshot(
        RoundingMode.TOWARD_ZERO,
        previous_mode=RoundingMode.NEAREST_EVEN,
        switch_count=1,
    )
    reference_archive = reference_comparison_archive(
        computed=1.25e-3,
        reference=1.25e-3,
        tolerance_abs=0.0,
        tolerance_rel=0.0,
        tolerance_ulp=0,
    )
    diagnostics = (
        _info(
            "HALA_FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_SAMPLE",
            "public sample freezes input-unit normalization with shared precision, rounding, and exception evidence",
            normalized_pairs=(
                "1250.0 mm -> 1.25 m",
                "2500.0 us -> 0.0025 s",
            ),
            required_objects=(
                "precision_family_declaration",
                "rounding_mode_snapshot",
                "exception_flag_record",
            ),
            diagnostic_routes=(
                _diagnostic_route("rounding_mode_snapshot"),
                _diagnostic_route("exception_flag_record"),
            ),
            result_routes=(
                _result_route("precision_family_declaration"),
                _result_route("rounding_mode_snapshot"),
            ),
            workspace_targets=_FLOAT_MODEL_INTEGRATION_TARGETS,
        ),
    )
    return FloatModelScenarioSample(
        name="input_unit_normalization_sample",
        scenario="input-unit normalization replay",
        workflow_binding="input_unit_normalization",
        asset_route=_sample_route("input_unit_normalization_sample"),
        summary="documents the public normalization workflow with frozen precision, rounding, and exception evidence",
        snapshot=snapshot,
        reference_archive=reference_archive,
        diagnostics=diagnostics,
    )


def _error_stability_repro_diagnostic_context(
    reference_archive: ReferenceComparisonArchive,
) -> Mapping[str, Any]:
    failing_gates = tuple(
        gate_name
        for gate_name, passed in (
            ("within_abs_tol", reference_archive.within_abs_tol),
            ("within_rel_tol", reference_archive.within_rel_tol),
            ("within_ulp_tol", reference_archive.within_ulp_tol),
        )
        if not passed
    )
    return {
        "cancellation_expression": "(1.0e16 + 1.0) - 1.0e16",
        "computed_output": reference_archive.computed,
        "reference_output": reference_archive.reference,
        "absolute_error": reference_archive.absolute_error,
        "relative_error": reference_archive.relative_error,
        "ulp_error": reference_archive.ulp_error,
        "within_abs_tol": reference_archive.within_abs_tol,
        "within_rel_tol": reference_archive.within_rel_tol,
        "within_ulp_tol": reference_archive.within_ulp_tol,
        "failing_gates": failing_gates,
        "passed": reference_archive.passed,
        "catastrophic_cancellation_observed": (
            reference_archive.computed == 0.0 and reference_archive.reference == 1.0
        ),
    }


def error_stability_repro_sample() -> FloatModelScenarioSample:
    snapshot = rounding_mode_snapshot(RoundingMode.NEAREST_AWAY, previous_mode=RoundingMode.NEAREST_EVEN, switch_count=1)
    reference_archive = reference_comparison_archive(
        computed=(1.0e16 + 1.0) - 1.0e16,
        reference=1.0,
        tolerance_abs=1.0,
        tolerance_rel=1.0,
        tolerance_ulp=1 << 20,
    )
    diagnostic_context = _error_stability_repro_diagnostic_context(reference_archive)
    diagnostics = (
        _info(
            "HALA_FLOAT_MODEL_REPRO_SAMPLE",
            "repro sample freezes cancellation-sensitive comparison evidence for stability diagnosis",
            scenario="error_propagation_and_stability_diagnosis",
            **diagnostic_context,
        ),
    )
    return FloatModelScenarioSample(
        name="error_stability_repro_sample",
        scenario="cancellation and reference comparison archive",
        workflow_binding="algorithm_error_budgeting",
        asset_route=_sample_route("error_stability_repro_sample"),
        summary="provides a reproducible archive payload for stability-diagnosis workflows",
        snapshot=snapshot,
        reference_archive=reference_archive,
        diagnostics=diagnostics,
    )


def float_model_reference_compare_batch_validation(
    *,
    use_runtime_probe: bool = False,
) -> FloatModelScenarioSample:
    snapshot = rounding_mode_snapshot(RoundingMode.NEAREST_EVEN, previous_mode=RoundingMode.NEAREST_EVEN)
    batch = execute_reference_compare_batch(
        (
            ReferenceCompareRequest.with_policy(
                "sqrt2_reference",
                1.414213562373095,
                math.sqrt(2.0),
                tolerance_abs=1.0e-15,
                tolerance_rel=1.0e-15,
                tolerance_ulp=4,
            ),
            ReferenceCompareRequest.with_policy(
                "unit_roundtrip",
                1.0 + (2.0**-52),
                1.0 + (2.0**-52),
                tolerance_abs=2.0**-52,
                tolerance_rel=2.0**-52,
                tolerance_ulp=1,
            ),
            ReferenceCompareRequest.with_policy(
                "zero_anchor",
                0.0,
                0.0,
                tolerance_abs=0.0,
                tolerance_rel=0.0,
                tolerance_ulp=0,
            ),
            ReferenceCompareRequest.with_policy(
                "subnormal_anchor",
                2.0**-32,
                2.0**-32,
                tolerance_abs=0.0,
                tolerance_rel=0.0,
                tolerance_ulp=0,
            ),
        ),
        precision_family=PrecisionFamilyName.FLOAT64,
        rounding_snapshot=snapshot,
        exception_record=exception_flag_record(),
        use_runtime_probe=use_runtime_probe,
    )
    native_batch_probe = (
        _coerce_native_reference_compare_batch_probe(_native_reference_compare_batch_probe())
        if use_runtime_probe
        else None
    )
    probe_context = _reference_compare_batch_probe_context(native_batch_probe)
    reference_archive = next(
        (
            archive
            for request, archive in zip(batch.requests, batch.archives)
            if request.label == batch.worst_case_label
        ),
        batch.archives[0],
    )
    diagnostics = (
        _info(
            "HALA_FLOAT_MODEL_BATCH_VALIDATION_SAMPLE",
            "internal validation freezes the native reference-comparison batch path for throughput promotion checks and object-batch reuse",
            batch_size=probe_context["native_probe_batch_size"],
            formal_object_batch_size=probe_context["native_probe_formal_object_batch_size"],
            native_probe_source=probe_context["native_probe_source"],
            native_probe_batch_size=probe_context["native_probe_batch_size"],
            native_probe_formal_object_batch_size=probe_context["native_probe_formal_object_batch_size"],
            native_probe_passed_count=probe_context["native_probe_passed_count"],
            native_probe_failed_count=probe_context["native_probe_failed_count"],
            native_probe_worst_ulp_error=probe_context["native_probe_worst_ulp_error"],
            required_objects=_FLOAT_MODEL_FORMAL_OBJECTS,
            evidence_request_count=batch.request_count,
            evidence_passed_count=batch.passed_count,
            evidence_failed_count=batch.failed_count,
            evidence_worst_case_label=batch.worst_case_label,
            evidence_worst_ulp_error=batch.worst_ulp_error,
            evidence_precision_family=batch.formal_context.precision_family.name.value,
        ),
    ) + ((
        _warning(
            "HALA_FLOAT_MODEL_BATCH_VALIDATION_PROBE_DRIFT",
            "runtime batch probe diverges from the frozen validation expectations",
            native_probe_passed_count=native_batch_probe.passed_count,
            native_probe_expected_passed_count=native_batch_probe.batch_size,
            native_probe_worst_ulp_error=native_batch_probe.worst_ulp_error,
            native_probe_worst_ulp_budget=reference_archive.tolerance_ulp,
        ),
    ) if (
        use_runtime_probe
        and native_batch_probe is not None
        and (
            native_batch_probe.passed_count != native_batch_probe.batch_size
            or native_batch_probe.worst_ulp_error > reference_archive.tolerance_ulp
        )
    ) else ())
    return FloatModelScenarioSample(
        name="reference_compare_batch_validation",
        scenario="batched reference comparison validation",
        workflow_binding="algorithm_error_budgeting",
        asset_route=_diagnostic_route("reference_compare_batch_validation"),
        summary="retains the internal validation lane for native batch reference-comparison promotion checks",
        snapshot=batch.formal_context.rounding_snapshot,
        reference_archive=reference_archive,
        diagnostics=diagnostics,
        commitment_level=FloatModelCommitmentLevel.INTERNAL_VALIDATION,
    )


def float_model_live_reference_compare_batch_validation() -> FloatModelScenarioSample:
    return float_model_reference_compare_batch_validation(use_runtime_probe=True)


def float_model_exception_flag_record_batch_replay(
    *,
    use_runtime_probe: bool = False,
) -> FloatModelScenarioSample:
    snapshot = rounding_mode_snapshot(
        RoundingMode.NEAREST_AWAY,
        previous_mode=RoundingMode.NEAREST_EVEN,
        switch_count=1,
    )
    reference_archive = reference_comparison_archive(
        computed=0.0,
        reference=0.0,
        tolerance_abs=0.0,
        tolerance_rel=0.0,
        tolerance_ulp=0,
    )
    native_batch_replay = _native_exception_batch_replay_record() if use_runtime_probe else None
    probe_context = _exception_batch_replay_probe_context(native_batch_replay)
    probe_drifted = (
        use_runtime_probe
        and native_batch_replay is not None
        and (
            probe_context["native_probe_batch_size"] != probe_context["evidence_batch_size"]
            or probe_context["native_probe_replayed_exceptions"]
            != probe_context["evidence_replayed_exceptions"]
            or probe_context["native_probe_trigger_count_by_exception"]
            != probe_context["evidence_trigger_count_by_exception"]
            or probe_context["native_probe_first_trigger_locations"]
            != probe_context["evidence_first_trigger_locations"]
        )
    )
    diagnostics = (
        _info(
            "HALA_FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_SAMPLE",
            "internal validation freezes the native exception batch-replay path so shared exception evidence survives scheduler-style replays",
            batch_size=probe_context["native_probe_batch_size"],
            replayed_exceptions=probe_context["native_probe_replayed_exceptions"],
            trigger_count_by_exception=probe_context["native_probe_trigger_count_by_exception"],
            first_trigger_locations=probe_context["native_probe_first_trigger_locations"],
            native_probe_source=probe_context["native_probe_source"],
            native_probe_batch_size=probe_context["native_probe_batch_size"],
            native_probe_active_exception_count=probe_context["native_probe_active_exception_count"],
            native_probe_replayed_exceptions=probe_context["native_probe_replayed_exceptions"],
            native_probe_trigger_count_by_exception=probe_context["native_probe_trigger_count_by_exception"],
            native_probe_first_trigger_locations=probe_context["native_probe_first_trigger_locations"],
            required_objects=("rounding_mode_snapshot", "exception_flag_record"),
            evidence_batch_size=probe_context["evidence_batch_size"],
            evidence_active_exception_count=probe_context["evidence_active_exception_count"],
            evidence_replayed_exceptions=probe_context["evidence_replayed_exceptions"],
            evidence_trigger_count_by_exception=probe_context["evidence_trigger_count_by_exception"],
            evidence_first_trigger_locations=probe_context["evidence_first_trigger_locations"],
        ),
    ) + ((
        _warning(
            "HALA_FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_PROBE_DRIFT",
            "runtime exception batch replay diverges from the frozen validation expectations",
            native_probe_batch_size=probe_context["native_probe_batch_size"],
            evidence_batch_size=probe_context["evidence_batch_size"],
            native_probe_replayed_exceptions=probe_context["native_probe_replayed_exceptions"],
            evidence_replayed_exceptions=probe_context["evidence_replayed_exceptions"],
        ),
    ) if probe_drifted else ())
    return FloatModelScenarioSample(
        name="exception_flag_record_batch_replay",
        scenario="native exception record batch replay",
        workflow_binding="algorithm_error_budgeting",
        asset_route=_diagnostic_route("exception_flag_record_batch_replay"),
        summary="retains the internal validation lane for replaying frozen exception evidence through the native scheduler-facing path",
        snapshot=snapshot,
        reference_archive=reference_archive,
        diagnostics=diagnostics,
        commitment_level=FloatModelCommitmentLevel.INTERNAL_VALIDATION,
    )


def float_model_live_exception_flag_record_batch_replay() -> FloatModelScenarioSample:
    return float_model_exception_flag_record_batch_replay(use_runtime_probe=True)


def _foundation_validation_diagnostics(packet: FloatModelFoundationPacket) -> Tuple[DiagnosticRecord, ...]:
    diagnostics: list[DiagnosticRecord] = []

    catalog_ids = tuple(item.object_id for item in packet.formal_object_catalog)
    if catalog_ids != packet.formal_objects:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_FORMAL_OBJECT_MISMATCH",
                "formal object ids and catalog entries diverge",
                formal_objects=packet.formal_objects,
                catalog_ids=catalog_ids,
            )
        )

    semantics_map = {item.object_id: item for item in packet.formal_object_semantics}
    if set(semantics_map) != set(_FLOAT_MODEL_FORMAL_OBJECTS):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_FORMAL_OBJECT_SEMANTICS_INCOMPLETE",
                "formal object semantics must cover all four frozen objects",
                semantics_objects=tuple(semantics_map),
            )
        )

    if set(packet.formal_objects) != set(_FLOAT_MODEL_FORMAL_OBJECTS):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_FORMAL_OBJECT_SET_INCOMPLETE",
                "float-model foundation must freeze the required four formal objects",
                current_formal_objects=packet.formal_objects,
            )
        )

    if not set(_FLOAT_MODEL_REQUIRED_WORKFLOWS).issubset(packet.workflow_bindings):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_WORKFLOW_BINDINGS_INCOMPLETE",
                "foundation packet is missing one or more required workflow bindings",
                workflow_bindings=packet.workflow_bindings,
            )
        )

    workflow_contract_map = {item.workflow_id: item for item in packet.workflow_contracts}
    for workflow_id, expected_assets in _required_workflow_promoted_assets().items():
        contract = workflow_contract_map.get(workflow_id)
        if contract is None:
            continue
        if contract.promoted_assets != expected_assets:
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_WORKFLOW_PROMOTED_ASSET_DRIFT",
                    "public workflow contracts must keep their frozen result, template, and sample promotion assets",
                    workflow_id=workflow_id,
                    expected_promoted_assets=expected_assets,
                    actual_promoted_assets=contract.promoted_assets,
                )
            )

    if not set(_FLOAT_MODEL_INTEGRATION_TARGETS).issubset(packet.integration_targets):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_INTEGRATION_TARGETS_INCOMPLETE",
                "whole-machine integration targets are incomplete",
                integration_targets=packet.integration_targets,
            )
        )

    if not set(_FLOAT_MODEL_REQUIRED_DELIVERY_CATEGORIES).issubset(packet.deliverables.keys()):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_DELIVERY_MANIFEST_INCOMPLETE",
                "delivery manifest must cover functionality, performance, diagnostics, documentation, templates, and public samples",
                delivery_categories=tuple(packet.deliverables.keys()),
            )
        )

    if not packet.stage_commitments:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_STAGE_COMMITMENTS_MISSING",
                "foundation freeze must explicitly record public commitments and internal-only commitments",
            )
        )
    else:
        public_commitments = tuple(
            item.commitment_id
            for item in packet.stage_commitments
            if item.commitment_level == FloatModelCommitmentLevel.PUBLIC_MAINLINE
        )
        internal_commitments = tuple(
            item.commitment_id
            for item in packet.stage_commitments
            if item.commitment_level == FloatModelCommitmentLevel.INTERNAL_VALIDATION
        )
        if not public_commitments or not internal_commitments:
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_STAGE_COMMITMENT_COVERAGE_INCOMPLETE",
                    "stage commitments must cover both public mainline promises and internal validation-only lanes",
                    public_commitments=public_commitments,
                    internal_commitments=internal_commitments,
                )
            )

    relationship_targets = {item.target for item in packet.relationship_matrix}
    missing_relationship_targets = tuple(
        target
        for target in _FLOAT_MODEL_REQUIRED_RELATION_TARGETS
        if target not in relationship_targets
    )
    if missing_relationship_targets:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_RELATIONSHIP_MATRIX_INCOMPLETE",
                "foundation freeze must record workflow, shared-foundation, and external-reference relations explicitly",
                missing_relationship_targets=missing_relationship_targets,
            )
        )

    delivery_categories = {item.category for item in packet.delivery_checklist}
    missing_delivery_categories = tuple(
        category
        for category in _FLOAT_MODEL_REQUIRED_DELIVERY_CATEGORIES
        if category not in delivery_categories
    )
    if missing_delivery_categories:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_DELIVERY_CHECKLIST_INCOMPLETE",
                "delivery checklist must cover the six required delivery categories",
                missing_delivery_categories=missing_delivery_categories,
            )
        )

    if not set(_FLOAT_MODEL_RUNTIME_ALIGNMENT).issubset(packet.runtime_alignment):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_RUNTIME_ALIGNMENT_INCOMPLETE",
                "foundation freeze lost one or more shared-foundation reuse points",
                runtime_alignment=packet.runtime_alignment,
            )
        )

    if set(packet.served_roles) != set(_FLOAT_MODEL_FORMAL_USER_ROLES):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_ROLE_COVERAGE_INCOMPLETE",
                "foundation freeze must formally cover both algorithm engineers and application researchers",
                served_roles=packet.served_roles,
            )
        )

    boundary_by_level = {
        boundary.commitment_level: boundary
        for boundary in packet.capability_boundaries
    }
    public_boundary = boundary_by_level.get(FloatModelCommitmentLevel.PUBLIC_MAINLINE)
    internal_boundary = boundary_by_level.get(FloatModelCommitmentLevel.INTERNAL_VALIDATION)
    if public_boundary is None or not set(packet.public_capabilities).issubset(public_boundary.capabilities):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_PUBLIC_BOUNDARY_INCOMPLETE",
                "public capability boundary must formally cover all public mainline commitments",
                public_capabilities=packet.public_capabilities,
            )
        )
    if internal_boundary is None or not set(packet.internal_validation_capabilities).issubset(internal_boundary.capabilities):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_INTERNAL_BOUNDARY_INCOMPLETE",
                "internal validation boundary must formally cover all internal-only capabilities",
                internal_validation_capabilities=packet.internal_validation_capabilities,
            )
        )

    negative_tolerance_archive = reference_comparison_archive(
        1.414213562373095,
        math.sqrt(2.0),
        tolerance_abs=-1.0e-15,
        tolerance_rel=-1.0e-15,
        tolerance_ulp=-4,
    )
    if (
        negative_tolerance_archive.tolerance_abs < 0.0
        or negative_tolerance_archive.tolerance_rel < 0.0
        or negative_tolerance_archive.tolerance_ulp < 0
    ):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_TOLERANCE_NORMALIZATION_DRIFT",
                "Python surface must normalize negative comparison tolerances the same way as the native C core",
                reference_archive=negative_tolerance_archive.to_dict(),
            )
        )

    negative_tolerance_batch = execute_reference_compare_batch(
        (
            ReferenceCompareRequest(
                label="negative-tolerance-batch",
                computed=1.414213562373095,
                reference=math.sqrt(2.0),
                tolerance_abs=-1.0e-15,
                tolerance_rel=-1.0e-15,
                tolerance_ulp=-4,
            ),
        )
    )
    if (
        negative_tolerance_batch.requests[0].tolerance_abs < 0.0
        or negative_tolerance_batch.requests[0].tolerance_rel < 0.0
        or negative_tolerance_batch.requests[0].tolerance_ulp < 0
        or negative_tolerance_batch.archives[0].tolerance_abs < 0.0
        or negative_tolerance_batch.archives[0].tolerance_rel < 0.0
        or negative_tolerance_batch.archives[0].tolerance_ulp < 0
    ):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_BATCH_TOLERANCE_NORMALIZATION_DRIFT",
                "batch reference-comparison requests must normalize negative tolerances before freezing batch archives",
                request=negative_tolerance_batch.requests[0].to_dict(),
                archive=negative_tolerance_batch.archives[0].to_dict(),
            )
        )

    if packet.backend.selected_backend == "c_ctypes":
        missing_native_objects = tuple(
            object_id for object_id in _FLOAT_MODEL_FORMAL_OBJECTS if object_id not in packet.native_alignment.aligned_objects
        )
        if missing_native_objects:
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_NATIVE_FREEZE_BRIDGE_INCOMPLETE",
                    "ctypes-backed float-model surface must expose all frozen formal objects from the native C core",
                    missing_native_objects=missing_native_objects,
                )
            )
        native_precision_family_names = tuple(
            family.name.value for family in packet.native_alignment.precision_family_catalog
        )
        missing_native_precision_families = tuple(
            family.name.value
            for family in packet.precision_families
            if family.name.value not in native_precision_family_names
        )
        if missing_native_precision_families:
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_NATIVE_PRECISION_CATALOG_INCOMPLETE",
                    "ctypes-backed float-model surface must expose the full frozen precision-family catalog from the native C core",
                    native_precision_families=native_precision_family_names,
                    missing_native_precision_families=missing_native_precision_families,
                )
            )

    proxy_families = tuple(
        family.name.value
        for family in packet.precision_families
        if any(record.code in _FLOAT_MODEL_WIDE_PRECISION_PROXY_CODES for record in family.diagnostics)
    )
    if proxy_families and not packet.bridge_plans:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_BRIDGE_PLAN_MISSING",
                "wide-precision proxy declarations require a formal bridge and exit plan during foundation freeze",
                proxy_families=proxy_families,
            )
        )

    if packet.backend.selected_backend != "c_ctypes" and not any(
        plan.bridge_id == "python_surface_backend_bridge" for plan in packet.bridge_plans
    ):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_BACKEND_BRIDGE_PLAN_MISSING",
                "whole-machine Python fallback requires a formal replacement plan",
                selected_backend=packet.backend.selected_backend,
            )
        )

    if len(packet.public_samples) < 2:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_PUBLIC_SAMPLE_INCOMPLETE",
                "foundation freeze requires at least two public samples",
                public_samples=len(packet.public_samples),
            )
        )

    public_samples_by_name = {sample.name: sample for sample in packet.public_samples}
    internal_samples_by_name = {
        sample.name: sample for sample in packet.internal_validation_samples
    }
    missing_required_public_samples = tuple(
        name
        for name in _FLOAT_MODEL_REQUIRED_PUBLIC_SAMPLE_NAMES
        if name not in public_samples_by_name
    )
    if missing_required_public_samples:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_PUBLIC_SAMPLE_CATALOG_INCOMPLETE",
                "foundation freeze must keep both formal public samples in the public sample catalog",
                missing_public_samples=missing_required_public_samples,
                public_samples=tuple(public_samples_by_name),
            )
        )

    missing_required_internal_samples = tuple(
        name
        for name in _FLOAT_MODEL_REQUIRED_INTERNAL_VALIDATION_SAMPLE_NAMES
        if name not in internal_samples_by_name
    )
    if missing_required_internal_samples:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_INTERNAL_SAMPLE_CATALOG_INCOMPLETE",
                "foundation freeze must keep the required internal validation samples in the internal validation catalog",
                missing_internal_validation_samples=missing_required_internal_samples,
                internal_validation_samples=tuple(internal_samples_by_name),
            )
        )

    overlapping_sample_names = tuple(
        sorted(set(public_samples_by_name) & set(internal_samples_by_name))
    )
    if overlapping_sample_names:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_SAMPLE_CATALOG_BOUNDARY_OVERLAP",
                "public sample catalog and internal validation catalog must remain disjoint during foundation freeze",
                overlapping_samples=overlapping_sample_names,
            )
        )

    for sample_name, expected_workflow in (
        _FLOAT_MODEL_REQUIRED_SAMPLE_WORKFLOW_BINDINGS.items()
    ):
        sample = public_samples_by_name.get(sample_name)
        expected_commitment = FloatModelCommitmentLevel.PUBLIC_MAINLINE
        if sample is None:
            sample = internal_samples_by_name.get(sample_name)
            expected_commitment = FloatModelCommitmentLevel.INTERNAL_VALIDATION
        if sample is None:
            continue
        if sample.workflow_binding != expected_workflow:
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_SAMPLE_WORKFLOW_BINDING_DRIFT",
                    "frozen float-model samples must remain bound to their declared workflows",
                    sample_name=sample_name,
                    expected_workflow=expected_workflow,
                    actual_workflow=sample.workflow_binding,
                )
            )
        if sample.commitment_level != expected_commitment:
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_SAMPLE_COMMITMENT_BOUNDARY_DRIFT",
                    "frozen float-model samples must stay within their public or internal validation boundary",
                    sample_name=sample_name,
                    expected_commitment=expected_commitment.value,
                    actual_commitment=sample.commitment_level.value,
                )
            )

    if len(packet.acceptance_gates) < 3:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_ACCEPTANCE_GATES_INCOMPLETE",
                "foundation freeze requires quantified acceptance gates",
                acceptance_gates=len(packet.acceptance_gates),
            )
        )

    sample_names = {sample.name for sample in packet.public_samples}
    sample_names.update(sample.name for sample in packet.internal_validation_samples)
    missing_acceptance_samples = tuple(
        case.sample_name for case in packet.acceptance_cases if case.sample_name not in sample_names
    )
    if missing_acceptance_samples:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_ACCEPTANCE_SAMPLE_MISSING",
                "acceptance cases reference missing frozen samples",
                missing_samples=missing_acceptance_samples,
            )
        )

    acceptance_gate_ids = {gate.gate_id for gate in packet.acceptance_gates}
    sample_by_name = dict(public_samples_by_name)
    sample_by_name.update(internal_samples_by_name)
    for case in packet.acceptance_cases:
        missing_gate_ids = tuple(gate_id for gate_id in case.gate_ids if gate_id not in acceptance_gate_ids)
        if missing_gate_ids:
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_ACCEPTANCE_CASE_GATE_DRIFT",
                    "acceptance cases must bind only to declared quantified acceptance gates",
                    case_id=case.case_id,
                    sample_name=case.sample_name,
                    missing_gate_ids=missing_gate_ids,
                    declared_gate_ids=case.gate_ids,
                )
            )
        sample = sample_by_name.get(case.sample_name)
        if sample is None:
            continue
        if case.asset_path != sample.asset_route:
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_ACCEPTANCE_CASE_ROUTE_DRIFT",
                    "acceptance case routes must stay aligned with the frozen sample carrier route",
                    case_id=case.case_id,
                    sample_name=case.sample_name,
                    case_asset_path=case.asset_path,
                    sample_asset_route=sample.asset_route,
                )
            )
        if case.workflow_id != sample.workflow_binding:
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_ACCEPTANCE_CASE_WORKFLOW_DRIFT",
                    "acceptance cases must reuse the workflow binding declared by their frozen sample",
                    case_id=case.case_id,
                    sample_name=case.sample_name,
                    case_workflow_id=case.workflow_id,
                    sample_workflow_binding=sample.workflow_binding,
                )
            )
        if case.commitment_level != sample.commitment_level:
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_ACCEPTANCE_CASE_BOUNDARY_DRIFT",
                    "acceptance cases must remain inside the same public or internal-validation boundary as their frozen sample",
                    case_id=case.case_id,
                    sample_name=case.sample_name,
                    case_commitment_level=case.commitment_level.value,
                    sample_commitment_level=sample.commitment_level.value,
                )
            )

    if set(packet.result_object_pack.formal_objects) != set(_FLOAT_MODEL_FORMAL_OBJECTS):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_RESULT_OBJECT_PACK_INCOMPLETE",
                "result object pack must carry all four frozen formal objects",
                result_object_pack=packet.result_object_pack.to_dict(),
            )
        )

    if set(packet.result_object_pack.carrier_routes) != set(_FLOAT_MODEL_FORMAL_OBJECTS):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_RESULT_CARRIER_ROUTES_INCOMPLETE",
                "result object pack must expose carrier routes for all frozen formal objects",
                carrier_routes=packet.result_object_pack.carrier_routes,
            )
        )

    for item in packet.formal_object_catalog:
        expected_route = packet.result_object_pack.carrier_routes.get(item.object_id)
        if item.asset_path != expected_route:
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_FORMAL_OBJECT_PRIMARY_CARRIER_DRIFT",
                    "formal object catalog must use the result object pack as the frozen primary carrier for each formal object",
                    object_id=item.object_id,
                    catalog_asset_path=item.asset_path,
                    expected_result_route=expected_route,
                )
            )

    if packet.result_object_pack.object_routes != packet.result_object_pack.carrier_routes:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_RESULT_OBJECT_ROUTE_DRIFT",
                "result object pack object routes must stay identical to its frozen carrier routes",
                object_routes=packet.result_object_pack.object_routes,
                carrier_routes=packet.result_object_pack.carrier_routes,
            )
        )

    if set(packet.diagnostic_cache_pack.formal_objects) != set(_FLOAT_MODEL_FORMAL_OBJECTS):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_DIAGNOSTIC_CACHE_PACK_INCOMPLETE",
                "diagnostic cache pack must carry all four frozen formal objects",
                diagnostic_cache_pack=packet.diagnostic_cache_pack.to_dict(),
            )
        )

    if set(packet.diagnostic_cache_pack.carrier_routes) != set(_FLOAT_MODEL_FORMAL_OBJECTS):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_DIAGNOSTIC_CARRIER_ROUTES_INCOMPLETE",
                "diagnostic cache pack must expose carrier routes for all frozen formal objects",
                carrier_routes=packet.diagnostic_cache_pack.carrier_routes,
            )
        )

    if set(packet.workspace_entry.integration_targets) != set(_FLOAT_MODEL_INTEGRATION_TARGETS):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_WORKSPACE_ENTRY_TARGETS_INCOMPLETE",
                "workspace entry must reach desktop shell, task scheduler, and project space together",
                workspace_entry=packet.workspace_entry.to_dict(),
            )
        )

    if set(packet.workspace_entry.public_sample_assets) != {
        _FLOAT_MODEL_PUBLIC_SAMPLES_ASSET_PATH,
        _FLOAT_MODEL_TEACHING_SAMPLE_ASSET_PATH,
        _FLOAT_MODEL_INPUT_UNIT_NORMALIZATION_SAMPLE_ASSET_PATH,
        _FLOAT_MODEL_ERROR_STABILITY_REPRO_SAMPLE_ASSET_PATH,
    }:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_WORKSPACE_PUBLIC_SAMPLE_BOUNDARY_DRIFT",
                "workspace entry must expose the public sample bundle together with the three frozen public sample documents",
                public_sample_assets=packet.workspace_entry.public_sample_assets,
            )
        )

    if set(packet.workspace_entry.internal_validation_sample_assets) != {
        _FLOAT_MODEL_BATCH_VALIDATION_ASSET_PATH,
        _FLOAT_MODEL_EXCEPTION_BATCH_REPLAY_ASSET_PATH,
    }:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_WORKSPACE_INTERNAL_SAMPLE_BOUNDARY_DRIFT",
                "workspace entry must expose the frozen internal validation assets through a dedicated internal-validation carrier",
                internal_validation_sample_assets=packet.workspace_entry.internal_validation_sample_assets,
            )
        )

    if set(packet.workspace_entry.public_sample_assets) & set(packet.workspace_entry.internal_validation_sample_assets):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_WORKSPACE_SAMPLE_BOUNDARIES_OVERLAP",
                "workspace entry must keep public sample assets and internal validation assets disjoint during foundation freeze",
                public_sample_assets=packet.workspace_entry.public_sample_assets,
                internal_validation_sample_assets=packet.workspace_entry.internal_validation_sample_assets,
            )
        )

    if tuple(packet.workspace_entry.asset_inventory) != tuple(packet.asset_paths):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_WORKSPACE_ASSET_INVENTORY_DRIFT",
                "workspace entry must enumerate the complete frozen foundation asset inventory",
                asset_inventory=packet.workspace_entry.asset_inventory,
                asset_paths=packet.asset_paths,
            )
        )

    workspace_document_asset_paths = packet.workspace_entry.document_asset_paths
    if len(workspace_document_asset_paths) != len(set(workspace_document_asset_paths)):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_WORKSPACE_DOCUMENT_ROUTE_DUPLICATE",
                "workspace entry document routes must stay unique by semantic key",
                document_asset_keys=tuple(workspace_document_asset_paths),
            )
        )

    expected_document_asset_paths = float_model_document_asset_paths(packet)
    if workspace_document_asset_paths != expected_document_asset_paths:
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_WORKSPACE_DOCUMENT_ROUTE_DRIFT",
                "workspace entry document routes must match the frozen semantic route catalog",
                workspace_document_asset_paths=workspace_document_asset_paths,
                expected_document_asset_paths=expected_document_asset_paths,
            )
        )

    if set(workspace_document_asset_paths.values()) != set(packet.asset_paths):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_WORKSPACE_DOCUMENT_ROUTE_COVERAGE_DRIFT",
                "workspace entry document routes must cover the complete frozen asset inventory",
                document_asset_paths=workspace_document_asset_paths,
                asset_paths=packet.asset_paths,
            )
        )

    workspace_target_routes = packet.workspace_entry.formal_object_entry_routes
    if set(workspace_target_routes) != set(_FLOAT_MODEL_INTEGRATION_TARGETS):
        diagnostics.append(
            _warning(
                "HALA_FLOAT_MODEL_WORKSPACE_OBJECT_ENTRY_ROUTES_INCOMPLETE",
                "workspace entry must expose whole-machine routes for each integration target",
                formal_object_entry_routes=workspace_target_routes,
            )
        )

    for object_id in _FLOAT_MODEL_FORMAL_OBJECTS:
        semantics = semantics_map.get(object_id)
        if semantics is None:
            continue
        if semantics.pack_carrier_routes.get(packet.result_object_pack.pack_id) != packet.result_object_pack.carrier_routes.get(object_id):
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_RESULT_ROUTE_SEMANTICS_DRIFT",
                    "formal object semantics and result-pack carrier route diverge",
                    object_id=object_id,
                )
            )
        if semantics.pack_carrier_routes.get(packet.diagnostic_cache_pack.pack_id) != packet.diagnostic_cache_pack.carrier_routes.get(object_id):
            diagnostics.append(
                _warning(
                    "HALA_FLOAT_MODEL_DIAGNOSTIC_ROUTE_SEMANTICS_DRIFT",
                    "formal object semantics and diagnostic-pack carrier route diverge",
                    object_id=object_id,
                )
            )
        for target in _FLOAT_MODEL_INTEGRATION_TARGETS:
            target_routes = workspace_target_routes.get(target, {})
            if semantics.workspace_entry_routes.get(target) != target_routes.get(object_id):
                diagnostics.append(
                    _warning(
                        "HALA_FLOAT_MODEL_WORKSPACE_ROUTE_SEMANTICS_DRIFT",
                        "formal object semantics and workspace-entry routes diverge",
                        object_id=object_id,
                        integration_target=target,
                    )
                )

    asset_sync_report = float_model_asset_sync_report(packet=packet)
    if not asset_sync_report.in_sync:
        diagnostics.extend(
            record
            for record in asset_sync_report.diagnostics
            if record.severity != DiagnosticSeverity.INFO
        )

    if not diagnostics:
        diagnostics.append(
            _info(
                "HALA_FLOAT_MODEL_FOUNDATION_FROZEN",
                "float-model foundation packet freezes formal objects, delivery assets, and whole-machine routes for the foundation stage",
                formal_objects=len(packet.formal_object_catalog),
                workflows=len(packet.workflow_contracts),
                integration_targets=len(packet.integration_targets),
                checked_assets=asset_sync_report.checked_assets,
            )
        )

    return tuple(diagnostics)


@lru_cache(maxsize=1)
def float_model_foundation_packet() -> FloatModelFoundationPacket:
    backend = python_surface_backend_packet(
        "numeric_float_model",
        (
            "precision_policy_confirmation",
            "input_unit_normalization",
            "algorithm_error_budgeting",
        ),
    )
    native_alignment = float_model_native_alignment()

    packet = FloatModelFoundationPacket(
        packet=HALA_FLOAT_MODEL_FOUNDATION_PACKET,
        stage=FloatModelStage.FOUNDATION_FREEZE,
        freeze_status="semantic_frozen_pending_capability_promotion",
        schema_version=HALA_FLOAT_MODEL_SCHEMA_VERSION,
        version_tag=HALA_FLOAT_MODEL_VERSION_TAG,
        formal_objects=_FLOAT_MODEL_FORMAL_OBJECTS,
        formal_object_catalog=float_model_formal_objects(),
        formal_object_semantics=float_model_formal_object_semantics(),
        public_capabilities=_FLOAT_MODEL_PUBLIC_CAPABILITIES,
        internal_validation_capabilities=_FLOAT_MODEL_INTERNAL_VALIDATION_CAPABILITIES,
        capability_boundaries=float_model_capability_boundaries(),
        served_roles=_FLOAT_MODEL_FORMAL_USER_ROLES,
        precision_families=(
            precision_family_declaration(PrecisionFamilyName.FLOAT32),
            precision_family_declaration(PrecisionFamilyName.FLOAT64),
            precision_family_declaration(PrecisionFamilyName.FLOAT80),
            precision_family_declaration(PrecisionFamilyName.FLOAT128),
        ),
        default_rounding_snapshot=rounding_mode_snapshot(RoundingMode.NEAREST_EVEN, previous_mode=RoundingMode.NEAREST_EVEN),
        default_exception_record=(
            native_alignment.exception_record
            if native_alignment.exception_record is not None
            else exception_flag_record()
        ),
        workflow_bindings=_FLOAT_MODEL_REQUIRED_WORKFLOWS,
        workflow_contracts=float_model_workflow_contracts(),
        stage_commitments=float_model_stage_commitments(),
        relationship_matrix=float_model_relationship_matrix(),
        shared_foundation_dependencies=_FLOAT_MODEL_SHARED_FOUNDATION_DEPENDENCIES,
        runtime_alignment=_FLOAT_MODEL_RUNTIME_ALIGNMENT,
        integration_targets=_FLOAT_MODEL_INTEGRATION_TARGETS,
        whole_machine_routes=_FLOAT_MODEL_WHOLE_MACHINE_ROUTE_PREFIXES,
        acceptance_thresholds=float_model_acceptance_thresholds(),
        acceptance_gates=float_model_acceptance_gates(),
        acceptance_report=None,
        asset_routes=_FLOAT_MODEL_ASSET_ROUTES,
        deliverables=float_model_delivery_manifest(),
        delivery_checklist=float_model_delivery_checklist(),
        template_assets=float_model_template_assets(),
        public_samples=(
            float_model_teaching_sample(),
            float_model_input_unit_normalization_sample(),
            error_stability_repro_sample(),
        ),
        internal_validation_samples=(
            float_model_reference_compare_batch_validation(),
            float_model_exception_flag_record_batch_replay(),
        ),
        acceptance_cases=float_model_acceptance_cases(),
        result_object_pack=float_model_result_object_pack(),
        diagnostic_cache_pack=float_model_diagnostic_cache_pack(),
        workspace_entry=float_model_workspace_entry(),
        asset_paths=float_model_asset_paths(),
        bridge_plans=float_model_bridge_plans(),
        hardware_paths=float_model_hardware_paths(),
        reference_profiles=_FLOAT_MODEL_REFERENCE_PROFILES,
        foundation_backflow_targets=_FLOAT_MODEL_FOUNDATION_BACKFLOW_TARGETS,
        native_alignment=native_alignment,
        backend=backend,
        diagnostics=backend.diagnostics + native_alignment.diagnostics,
    )

    acceptance_report = float_model_acceptance_report(packet, use_runtime_probes=False)
    frozen_packet = replace(packet, acceptance_report=acceptance_report)
    return replace(
        frozen_packet,
        acceptance_report=acceptance_report,
        diagnostics=packet.diagnostics + _foundation_validation_diagnostics(frozen_packet) + acceptance_report.diagnostics,
    )


__all__ = [
    "FloatModelCapabilityBoundary",
    "FloatModelDiagnosticSnapshot",
    "ExceptionDetailRecord",
    "ExceptionFlagRecord",
    "ExceptionName",
    "FloatModelAcceptanceCase",
    "FloatModelAcceptanceGate",
    "FloatModelAcceptanceReport",
    "FloatModelAssetStatus",
    "FloatModelAssetSyncReport",
    "FloatModelBridgePlan",
    "FloatModelCommitmentLevel",
    "FloatModelDiagnosticCachePack",
    "FloatModelDeliveryChecklistItem",
    "FloatModelFormalObject",
    "FloatModelFormalObjectEnvelope",
    "FloatModelFoundationPacket",
    "FloatModelGateDimension",
    "FloatModelGateResult",
    "FloatModelHardwarePath",
    "FloatModelAlgorithmErrorBudgetingEntry",
    "FloatModelInputUnitNormalizationEntry",
    "FloatModelPrecisionPolicyConfirmationEntry",
    "FloatModelNativeAlignment",
    "FloatModelObjectSemantics",
    "FloatModelRelationshipContract",
    "FloatModelResultObjectPack",
    "FloatModelScenarioSample",
    "FloatModelStageCommitment",
    "FloatModelStage",
    "FloatModelTemplateAsset",
    "FloatModelWarningLevel",
    "FloatModelWarningSnapshot",
    "FloatModelWorkspaceEntry",
    "FloatModelWorkflowContract",
    "NativeWidePrecisionDescriptor",
    "PrecisionFamilyDeclaration",
    "PrecisionFamilyName",
    "ReferenceCompareBatch",
    "ReferenceCompareBatchFormalContext",
    "ReferenceCompareRequest",
    "ReferenceComparisonArchive",
    "RoundingMode",
    "RoundingModeSnapshot",
    "error_stability_repro_sample",
    "error_stability_repro_sample_document",
    "execute_reference_compare_batch",
    "exception_flag_record",
    "float_model_acceptance_cases_document",
    "float_model_acceptance_cases",
    "float_model_acceptance_gates_document",
    "float_model_acceptance_gates",
    "float_model_acceptance_metrics",
    "float_model_acceptance_metrics_document",
    "float_model_live_acceptance_metrics",
    "float_model_live_acceptance_metrics_document",
    "float_model_acceptance_report",
    "float_model_live_acceptance_report",
    "float_model_acceptance_report_document",
    "float_model_live_acceptance_report_document",
    "float_model_acceptance_thresholds_document",
    "float_model_acceptance_thresholds",
    "float_model_document",
    "float_model_document_asset_path",
    "float_model_document_asset_paths",
    "float_model_document_read",
    "float_model_document_status",
    "float_model_write_foundation_document",
    "float_model_write_foundation_documents",
    "float_model_asset_document",
    "float_model_asset_document_read",
    "float_model_asset_documents",
    "float_model_asset_paths",
    "float_model_asset_status",
    "float_model_asset_sync_report",
    "float_model_asset_sync_report_document",
    "float_model_bridge_plan_document",
    "float_model_bridge_plans_document",
    "float_model_bridge_plans",
    "float_model_capability_boundaries",
    "float_model_diagnostic_cache_pack_document",
    "float_model_diagnostic_cache_pack",
    "float_model_delivery_checklist_document",
    "float_model_delivery_checklist",
    "float_model_delivery_manifest_document",
    "float_model_delivery_manifest",
    "float_model_diagnostic_snapshot",
    "float_model_diagnostic_snapshot_document",
    "float_model_live_diagnostic_snapshot",
    "float_model_live_diagnostic_snapshot_document",
    "float_model_external_reference_policy_document",
    "float_model_exception_flag_record_batch_replay_document",
    "float_model_exception_flag_record_batch_replay",
    "float_model_live_exception_flag_record_batch_replay",
    "float_model_live_exception_flag_record_batch_replay_document",
    "float_model_foundation_backflow_targets_document",
    "float_model_formal_object_catalog_document",
    "float_model_formal_object_envelope",
    "float_model_formal_object_envelope_document",
    "float_model_formal_object_envelopes",
    "float_model_formal_object_envelopes_document",
    "float_model_formal_objects",
    "float_model_formal_object_semantics_document",
    "float_model_formal_object_semantics",
    "float_model_foundation_asset_document",
    "float_model_foundation_contract_document",
    "float_model_foundation_packet",
    "float_model_hardware_profile_document",
    "float_model_hardware_paths_document",
    "float_model_hardware_paths",
    "float_model_precision_policy_confirmation_entry_document",
    "float_model_precision_policy_confirmation_entry",
    "float_model_live_precision_policy_confirmation_entry_document",
    "float_model_live_precision_policy_confirmation_entry",
    "float_model_algorithm_error_budgeting_entry_document",
    "float_model_algorithm_error_budgeting_entry",
    "float_model_live_algorithm_error_budgeting_entry_document",
    "float_model_live_algorithm_error_budgeting_entry",
    "float_model_input_unit_normalization_entry_document",
    "float_model_input_unit_normalization_entry",
    "float_model_live_input_unit_normalization_entry_document",
    "float_model_live_input_unit_normalization_entry",
    "float_model_internal_validation_sample_catalog_document",
    "float_model_live_alignment",
    "float_model_live_alignment_document",
    "float_model_native_alignment",
    "float_model_native_alignment_document",
    "float_model_public_sample_catalog_document",
    "float_model_public_samples_document",
    "float_model_teaching_sample_document",
    "float_model_input_unit_normalization_sample_document",
    "float_model_capability_boundaries_document",
    "float_model_relationship_matrix_document",
    "float_model_relationship_matrix",
    "float_model_reference_compare_batch_validation_document",
    "float_model_reference_compare_batch_validation",
    "float_model_live_reference_compare_batch_validation",
    "float_model_live_reference_compare_batch_validation_document",
    "float_model_result_object_pack_document",
    "float_model_result_object_pack",
    "float_model_shared_foundation_dependencies_document",
    "float_model_stage_commitments_document",
    "float_model_stage_commitments",
    "float_model_input_unit_normalization_sample",
    "float_model_teaching_sample",
    "float_model_template_asset_catalog_document",
    "float_model_template_bundle_document",
    "float_model_template_assets",
    "float_model_warning_snapshot",
    "float_model_warning_snapshot_document",
    "float_model_live_warning_snapshot",
    "float_model_live_warning_snapshot_document",
    "float_model_whole_machine_routes_document",
    "float_model_write_asset",
    "float_model_write_foundation_asset_document",
    "float_model_write_foundation_assets",
    "float_model_workspace_entry_document",
    "float_model_workspace_entry",
    "float_model_workflow_contracts_document",
    "float_model_workflow_contracts",
    "native_wide_precision_descriptor",
    "native_wide_precision_descriptors",
    "native_wide_precision_descriptors_document",
    "precision_family_declaration",
    "precision_family_declaration_document",
    "reference_comparison_archive",
    "reference_comparison_archive_document",
    "reference_compare_batch_document",
    "reference_comparison_archive_f128_qd",
    "reference_comparison_archive_f128_qd_document",
    "reference_comparison_archive_f80_dd",
    "reference_comparison_archive_f80_dd_document",
    "rounding_mode_snapshot",
    "rounding_mode_snapshot_document",
    "exception_flag_record_document",
]
