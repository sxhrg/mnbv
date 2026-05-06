"""Foundation objects for Direction 07 descriptive and robust statistics."""

from __future__ import annotations

import ctypes
import json
from dataclasses import dataclass, fields
from enum import Enum
from functools import lru_cache
from pathlib import Path
from time import perf_counter
from typing import Any, Dict, Mapping, Optional, Sequence, Tuple

import numpy as np

from hala._paths import hala_project_root, hala_resource_root
from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity, describe_dense
from hala.core.results import merge_diagnostics
from hala.stats.distributions import chi2 as _chi2
from hala.stats.distributions import norm as _norm
from hala.stats.distributions import t as _student_t


HALA_STATS_FOUNDATION_PACKET = "P1-STATS-DIRECTION07-FOUNDATION-001"
HALA_STATS_OBJECT_SCHEMA_VERSION = 1
HALA_STATS_OBJECT_VERSION_TAG = "hala.stats.descriptive_robust.v1"
HALA_STATS_OBJECT_SEMANTIC_VERSION = "1.0.0"
HALA_STATS_CAPABILITY_COMMITMENT_PACKET = "P1-STATS-CAPABILITY-COMMITMENT-001"
HALA_STATS_BACKFLOW_CONTRACT_PACKET = "P1-STATS-FOUNDATION-BACKFLOW-001"
HALA_STATS_RESULT_PACKAGE_PACKET = "P1-STATS-RESULT-OBJECT-PACKAGE-001"
HALA_STATS_CACHE_PACKAGE_PACKET = "P1-STATS-ESTIMATION-TEST-CACHE-PACKAGE-001"
HALA_STATS_INTERPRETATION_PACKET = "P1-STATS-RESULT-INTERPRETATION-001"
HALA_STATS_SAMPLE_PACKAGE_PACKET = "P1-STATS-PUBLIC-SAMPLE-PACKAGE-001"
HALA_STATS_INTERNAL_SAMPLE_PACKAGE_PACKET = "P1-STATS-INTERNAL-SAMPLE-PACKAGE-001"
HALA_STATS_ACCEPTANCE_PACKET = "P1-STATS-ACCEPTANCE-SUITE-001"
HALA_STATS_WORKFLOW_ENTRY_PACKET = "P1-STATS-WORKFLOW-ENTRY-001"
HALA_STATS_WORKFLOW_STAGE = "foundation_freeze"
HALA_STATS_FORMAL_OBJECT_PACKET = "P1-STATS-FORMAL-OBJECTS-001"
HALA_STATS_STAGE_CHECKLIST_PACKET = "P1-STATS-FOUNDATION-STAGE-CHECKLIST-001"
HALA_STATS_FOUNDATION_MANIFEST_ASSET_PATH = "assets/stats_foundation_freeze.json"
HALA_STATS_FOUNDATION_INTERNAL_SEED_ASSET_NAME = "stats_foundation_freeze_internal_seed.json"
HALA_STATS_CAPABILITY_COMMITMENT_ASSET_PATH = "documentation/stats_capability_commitment_contract.json"
HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH = "documentation/stats_foundation_backflow_contract.json"
HALA_STATS_STAGE_CHECKLIST_ASSET_PATH = "documentation/stats_foundation_stage_checklist.json"
HALA_STATS_RESULT_PACKAGE_CONTRACT_ASSET_PATH = (
    "documentation/stats_result_object_package_contract.json"
)
HALA_STATS_BASELINE_PROFILE_ASSET_PATH = (
    "performance_profiles/stats_result_object_package_baseline.json"
)
HALA_STATS_RESULT_PACKAGE_ENTRY_EXPORT = "result_package"
HALA_STATS_RESULT_PACKAGE_ASSET_BUNDLE_EXPORT = (
    "hala_stats_result_object_asset_bundle"
)
HALA_STATS_RESULT_PACKAGE_ASSET_WRITER_EXPORT = (
    "hala_stats_write_result_object_assets"
)
HALA_STATS_RESULT_PACKAGE_WRITTEN_ASSET_PATH = (
    "stats_result_object_package/result_object_package.json"
)
HALA_STATS_RESULT_INTERPRETATION_WRITTEN_ASSET_PATH = (
    "stats_result_object_package/result_interpretation.json"
)
HALA_STATS_INTERNAL_HARDWARE_PROFILE_ASSET_PATH = (
    "performance_profiles/hardware_promotion_evaluation.json"
)
HALA_STATS_INTERNAL_BENCHMARK_ASSET_PATH = (
    "public_samples/internal_weighted_summary_benchmark_v1.json"
)
HALA_STATS_INTERNAL_BENCHMARK_PACKAGE_ASSET_PATH = (
    "public_samples/internal_weighted_summary_benchmark_package_v1.json"
)
_INTERNAL_ACCEPTANCE_CASE_FALLBACKS = (
    {
        "case_id": "internal_weighted_summary_benchmark_v1",
        "sample_id": "internal_weighted_summary_benchmark_v1",
        "title": "Internal Weighted Summary Benchmark",
        "workflow_stage": HALA_STATS_WORKFLOW_STAGE,
        "workflow_role": "internal_validation",
        "scenario": (
            "Internal weighted summary and diagnostic baseline for bridge replacement and "
            "promotion checks."
        ),
        "outlier_method": "zscore",
        "public": False,
        "expected_tags": (
            "internal_validation",
            "weighted_summary",
            "bridge_exit",
        ),
        "workflow_lanes": (
            "data_ingestion_and_cleaning_normalization",
            "model_selection_and_inference_configuration",
        ),
        "thresholds": {
            "numerical_stability_maximum_drift": 1e-06,
        },
        "schema_version": HALA_STATS_OBJECT_SCHEMA_VERSION,
        "version_tag": HALA_STATS_OBJECT_VERSION_TAG,
        "asset_path": HALA_STATS_INTERNAL_BENCHMARK_ASSET_PATH,
        "values": (
            1.1,
            1.3,
            1.8,
            2.0,
            2.2,
            2.4,
            2.7,
            2.9,
            3.1,
            3.5,
            3.8,
            4.0,
            4.4,
            4.8,
            5.2,
            5.5,
        ),
        "weights": (
            1.0,
            1.1,
            1.2,
            1.3,
            1.4,
            1.5,
            1.6,
            1.7,
            1.8,
            1.9,
            2.0,
            2.1,
            2.2,
            2.3,
            2.4,
            2.5,
        ),
    },
)
# Keep the exact pairwise robust estimators below the working-set size that
# repeatedly tripped the Windows installed-wheel regression lane. Larger inputs
# still use the deterministic subsample path immediately below.
_PAIRWISE_EXACT_LIMIT = 1024
_PAIRWISE_SUBSAMPLE_LIMIT = 1024
_PAIRWISE_MAX_BUFFER_BYTES = 4 * 1024 * 1024
_DEFAULT_PERCENTILES = (5.0, 10.0, 25.0, 50.0, 75.0, 90.0, 95.0)
_STATS_OUTLIER_METHODS = ("iqr", "zscore", "modified_zscore", "grubbs")
_STATS_DEFAULT_OUTLIER_METHOD = "iqr"
_STATS_INTEGRATION_TARGETS = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)
_STATS_REQUIRED_DELIVERABLE_CATEGORIES = (
    "function",
    "performance",
    "diagnostic",
    "documentation",
    "template",
    "public_sample",
    "workspace_entry",
)
_STATS_RUNTIME_ALIGNMENT = (
    "runtime.error_model",
    "runtime.diagnostic_tags",
    "memory.object_pool",
    "array.tensor_sparse_container",
    "numeric.special_function_core",
)
_STATS_REFERENCE_PROFILES = (
    "matlab_statistics_and_machine_learning_toolbox_workflow_reference",
    "r_methodology_capability_threshold",
    "scipy_stats_result_interpretation_threshold",
)
_STATS_FOUNDATION_BACKFLOW_TARGETS = (
    "document_02.shared_statistical_summary_contracts",
    "document_02.shared_diagnostic_contracts",
    "document_02.shared_workflow_templates",
    "document_02.shared_performance_baselines",
)
_STATS_FOUNDATION_COMPOSITE_NATIVE_SYMBOLS = {
    "summary": "hala_stat_summary_compute",
    "weighted_summary": "hala_stat_summary_weighted",
    "robust_metrics": "hala_robust_metrics_compute",
    "distribution_compare": "hala_dist_compare_card_compute",
    "outlier_iqr": "hala_outlier_detect_iqr",
    "outlier_zscore": "hala_outlier_detect_zscore",
    "outlier_modified_zscore": "hala_outlier_detect_modified_zscore",
    "outlier_grubbs": "hala_outlier_detect_grubbs",
    "outlier_free": "hala_outlier_record_free",
}
_STATS_FOUNDATION_COMPOSITE_FORMAL_OBJECT_REQUIREMENTS = {
    "statistical_summary_object": ("summary", "weighted_summary"),
    "robust_metrics_table": ("robust_metrics",),
    "distribution_compare_card": ("distribution_compare",),
    "outlier_sample_record": (
        "outlier_iqr",
        "outlier_zscore",
        "outlier_modified_zscore",
        "outlier_grubbs",
        "outlier_free",
    ),
}
_STATS_FOUNDATION_LOW_LEVEL_NATIVE_SYMBOLS = {
    "mean_all": "hala_mean_all",
    "median": "hala_median",
    "percentile": "hala_percentile",
    "skewness": "hala_skewness",
    "kurtosis": "hala_kurtosis",
    "geometric_mean": "hala_geometric_mean",
    "harmonic_mean": "hala_harmonic_mean",
    "trimmed_mean": "hala_trimmed_mean",
    "winsorized_mean": "hala_winsorized_mean",
    "mad": "hala_mad",
    "biweight_midvariance": "hala_biweight_midvariance",
    "qn_scale": "hala_qn_scale",
    "sn_scale": "hala_sn_scale",
    "huber_m_estimate": "hala_huber_m_estimate",
    "hodges_lehmann": "hala_hodges_lehmann",
    "tau_scale": "hala_tau_scale",
    "jarque_bera": "hala_jarque_bera",
    "anderson_darling": "hala_anderson_darling",
    "shapiro_wilk": "hala_shapiro_wilk",
    "lilliefors": "hala_lilliefors",
}
_STATS_FOUNDATION_LOW_LEVEL_SUMMARY_REQUIREMENTS = (
    "mean_all",
    "median",
    "percentile",
    "skewness",
    "kurtosis",
)
_STATS_FOUNDATION_LOW_LEVEL_ROBUST_REQUIREMENTS = (
    "median",
    "percentile",
    "trimmed_mean",
    "mad",
    "biweight_midvariance",
    "qn_scale",
    "sn_scale",
    "huber_m_estimate",
    "hodges_lehmann",
    "tau_scale",
)
_STABILITY_TRANSLATION_OFFSET_FLOOR = 1.0e6
_STABILITY_TRANSLATION_OFFSET_MAX = 1.0e10
_HALA_NATIVE_F64 = 1
_HALA_NATIVE_MAX_NDIM = 32


class _HalaArray(ctypes.Structure):
    pass


_HalaArrayPtr = ctypes.POINTER(_HalaArray)


_HalaArray._fields_ = [
    ("data", ctypes.c_void_p),
    ("shape", ctypes.c_int64 * _HALA_NATIVE_MAX_NDIM),
    ("strides", ctypes.c_int64 * _HALA_NATIVE_MAX_NDIM),
    ("ndim", ctypes.c_int32),
    ("size", ctypes.c_int64),
    ("dtype", ctypes.c_int32),
    ("refcount", ctypes.c_int32),
    ("flags", ctypes.c_uint32),
    ("base", _HalaArrayPtr),
]


class _HalaStatSummaryNative(ctypes.Structure):
    _fields_ = [
        ("count", ctypes.c_int64),
        ("missing_count", ctypes.c_int64),
        ("mean", ctypes.c_double),
        ("variance", ctypes.c_double),
        ("std_dev", ctypes.c_double),
        ("std_err", ctypes.c_double),
        ("min", ctypes.c_double),
        ("max", ctypes.c_double),
        ("range", ctypes.c_double),
        ("median", ctypes.c_double),
        ("q1", ctypes.c_double),
        ("q3", ctypes.c_double),
        ("iqr", ctypes.c_double),
        ("skewness", ctypes.c_double),
        ("kurtosis", ctypes.c_double),
        ("cv", ctypes.c_double),
        ("geometric_mean", ctypes.c_double),
        ("harmonic_mean", ctypes.c_double),
        ("trimmed_mean", ctypes.c_double),
        ("winsorized_mean", ctypes.c_double),
        ("mad", ctypes.c_double),
        ("aad", ctypes.c_double),
    ]


class _HalaRobustMetricsNative(ctypes.Structure):
    _fields_ = [
        ("median", ctypes.c_double),
        ("mad", ctypes.c_double),
        ("biweight_midvar", ctypes.c_double),
        ("qn_scale", ctypes.c_double),
        ("sn_scale", ctypes.c_double),
        ("huber_location", ctypes.c_double),
        ("huber_scale", ctypes.c_double),
        ("trimmed_mean_10", ctypes.c_double),
        ("trimmed_mean_20", ctypes.c_double),
        ("winsorized_var", ctypes.c_double),
        ("hodges_lehmann", ctypes.c_double),
        ("tau_scale", ctypes.c_double),
    ]


class _HalaHuberResultNative(ctypes.Structure):
    _fields_ = [
        ("location", ctypes.c_double),
        ("scale", ctypes.c_double),
    ]


class _HalaDistCompareCardNative(ctypes.Structure):
    _fields_ = [
        ("ks_statistic", ctypes.c_double),
        ("ks_pvalue", ctypes.c_double),
        ("sw_statistic", ctypes.c_double),
        ("sw_pvalue", ctypes.c_double),
        ("ad_statistic", ctypes.c_double),
        ("jb_statistic", ctypes.c_double),
        ("jb_pvalue", ctypes.c_double),
        ("lilliefors_stat", ctypes.c_double),
        ("lilliefors_pvalue", ctypes.c_double),
        ("is_normal_5pct", ctypes.c_int),
    ]


class _HalaOutlierRecordNative(ctypes.Structure):
    _fields_ = [
        ("indices", ctypes.POINTER(ctypes.c_int64)),
        ("values", ctypes.POINTER(ctypes.c_double)),
        ("scores", ctypes.POINTER(ctypes.c_double)),
        ("count", ctypes.c_int64),
        ("lower_fence", ctypes.c_double),
        ("upper_fence", ctypes.c_double),
        ("method", ctypes.c_int),
    ]


def _configure_stats_foundation_native_bridge(lib: Any) -> Optional[Any]:
    if getattr(lib, "_hala_stats_foundation_bridge_unavailable", False):
        return None
    if getattr(lib, "_hala_stats_foundation_signatures_ready", False):
        return lib
    if not hasattr(lib, "hala_array_from_data") or not hasattr(lib, "hala_array_decref"):
        setattr(lib, "_hala_stats_foundation_bridge_unavailable", True)
        return None

    try:
        lib.hala_array_from_data.argtypes = [
            ctypes.c_void_p,
            ctypes.c_int32,
            ctypes.POINTER(ctypes.c_int64),
            ctypes.c_int32,
        ]
        lib.hala_array_from_data.restype = _HalaArrayPtr
        lib.hala_array_decref.argtypes = [_HalaArrayPtr]
        lib.hala_array_decref.restype = None

        capabilities = {
            name: hasattr(lib, symbol)
            for name, symbol in _STATS_FOUNDATION_COMPOSITE_NATIVE_SYMBOLS.items()
        }
        if capabilities["summary"]:
            lib.hala_stat_summary_compute.argtypes = [_HalaArrayPtr]
            lib.hala_stat_summary_compute.restype = _HalaStatSummaryNative
        if capabilities["weighted_summary"]:
            lib.hala_stat_summary_weighted.argtypes = [_HalaArrayPtr, _HalaArrayPtr]
            lib.hala_stat_summary_weighted.restype = _HalaStatSummaryNative
        if capabilities["robust_metrics"]:
            lib.hala_robust_metrics_compute.argtypes = [_HalaArrayPtr]
            lib.hala_robust_metrics_compute.restype = _HalaRobustMetricsNative
        if capabilities["distribution_compare"]:
            lib.hala_dist_compare_card_compute.argtypes = [_HalaArrayPtr]
            lib.hala_dist_compare_card_compute.restype = _HalaDistCompareCardNative
        if capabilities["outlier_iqr"]:
            lib.hala_outlier_detect_iqr.argtypes = [_HalaArrayPtr, ctypes.c_double]
            lib.hala_outlier_detect_iqr.restype = _HalaOutlierRecordNative
        if capabilities["outlier_zscore"]:
            lib.hala_outlier_detect_zscore.argtypes = [_HalaArrayPtr, ctypes.c_double]
            lib.hala_outlier_detect_zscore.restype = _HalaOutlierRecordNative
        if capabilities["outlier_modified_zscore"]:
            lib.hala_outlier_detect_modified_zscore.argtypes = [_HalaArrayPtr, ctypes.c_double]
            lib.hala_outlier_detect_modified_zscore.restype = _HalaOutlierRecordNative
        if capabilities["outlier_grubbs"]:
            lib.hala_outlier_detect_grubbs.argtypes = [_HalaArrayPtr, ctypes.c_double]
            lib.hala_outlier_detect_grubbs.restype = _HalaOutlierRecordNative
        if capabilities["outlier_free"]:
            lib.hala_outlier_record_free.argtypes = [ctypes.POINTER(_HalaOutlierRecordNative)]
            lib.hala_outlier_record_free.restype = None
        if hasattr(lib, "hala_mean_all"):
            lib.hala_mean_all.argtypes = [_HalaArrayPtr]
            lib.hala_mean_all.restype = ctypes.c_double
        if hasattr(lib, "hala_median"):
            lib.hala_median.argtypes = [_HalaArrayPtr]
            lib.hala_median.restype = ctypes.c_double
        if hasattr(lib, "hala_percentile"):
            lib.hala_percentile.argtypes = [_HalaArrayPtr, ctypes.c_double]
            lib.hala_percentile.restype = ctypes.c_double
        if hasattr(lib, "hala_skewness"):
            lib.hala_skewness.argtypes = [_HalaArrayPtr]
            lib.hala_skewness.restype = ctypes.c_double
        if hasattr(lib, "hala_kurtosis"):
            lib.hala_kurtosis.argtypes = [_HalaArrayPtr]
            lib.hala_kurtosis.restype = ctypes.c_double
        if hasattr(lib, "hala_geometric_mean"):
            lib.hala_geometric_mean.argtypes = [_HalaArrayPtr]
            lib.hala_geometric_mean.restype = ctypes.c_double
        if hasattr(lib, "hala_harmonic_mean"):
            lib.hala_harmonic_mean.argtypes = [_HalaArrayPtr]
            lib.hala_harmonic_mean.restype = ctypes.c_double
        if hasattr(lib, "hala_trimmed_mean"):
            lib.hala_trimmed_mean.argtypes = [_HalaArrayPtr, ctypes.c_double]
            lib.hala_trimmed_mean.restype = ctypes.c_double
        if hasattr(lib, "hala_winsorized_mean"):
            lib.hala_winsorized_mean.argtypes = [_HalaArrayPtr, ctypes.c_double]
            lib.hala_winsorized_mean.restype = ctypes.c_double
        if hasattr(lib, "hala_biweight_midvariance"):
            lib.hala_biweight_midvariance.argtypes = [_HalaArrayPtr]
            lib.hala_biweight_midvariance.restype = ctypes.c_double
        if hasattr(lib, "hala_qn_scale"):
            lib.hala_qn_scale.argtypes = [_HalaArrayPtr]
            lib.hala_qn_scale.restype = ctypes.c_double
        if hasattr(lib, "hala_sn_scale"):
            lib.hala_sn_scale.argtypes = [_HalaArrayPtr]
            lib.hala_sn_scale.restype = ctypes.c_double
        if hasattr(lib, "hala_mad"):
            lib.hala_mad.argtypes = [_HalaArrayPtr]
            lib.hala_mad.restype = ctypes.c_double
        if hasattr(lib, "hala_huber_m_estimate"):
            lib.hala_huber_m_estimate.argtypes = [_HalaArrayPtr, ctypes.c_double]
            lib.hala_huber_m_estimate.restype = _HalaHuberResultNative
        if hasattr(lib, "hala_hodges_lehmann"):
            lib.hala_hodges_lehmann.argtypes = [_HalaArrayPtr]
            lib.hala_hodges_lehmann.restype = ctypes.c_double
        if hasattr(lib, "hala_tau_scale"):
            lib.hala_tau_scale.argtypes = [_HalaArrayPtr]
            lib.hala_tau_scale.restype = ctypes.c_double
    except (AttributeError, OSError):
        setattr(lib, "_hala_stats_foundation_bridge_unavailable", True)
        return None

    setattr(lib, "_hala_stats_foundation_available", capabilities)
    setattr(lib, "_hala_stats_foundation_signatures_ready", True)
    return lib


@lru_cache(maxsize=1)
def _stats_foundation_native_lib() -> Optional[Any]:
    try:
        from hala.backends._clib import get_lib
    except ImportError:
        return None
    lib = get_lib()
    if lib is None:
        return None
    return _configure_stats_foundation_native_bridge(lib)


def _native_symbol_status(
    lib: Optional[Any],
    symbols: Mapping[str, str],
) -> Dict[str, bool]:
    return {
        name: bool(lib is not None and hasattr(lib, symbol))
        for name, symbol in symbols.items()
    }


def hala_stats_foundation_native_bridge_status() -> Dict[str, Any]:
    lib = _stats_foundation_native_lib()
    composite_capabilities = _native_symbol_status(
        None,
        _STATS_FOUNDATION_COMPOSITE_NATIVE_SYMBOLS,
    )
    if lib is not None:
        composite_capabilities.update(
            {
                name: bool(getattr(lib, "_hala_stats_foundation_available", {}).get(name, False))
                for name in _STATS_FOUNDATION_COMPOSITE_NATIVE_SYMBOLS
            }
        )
    low_level_entrypoints = _native_symbol_status(lib, _STATS_FOUNDATION_LOW_LEVEL_NATIVE_SYMBOLS)
    array_bridge_ready = bool(
        lib is not None
        and hasattr(lib, "hala_array_from_data")
        and hasattr(lib, "hala_array_decref")
    )
    available_composite = [
        name for name, enabled in composite_capabilities.items() if enabled
    ]
    missing_composite = [
        name for name, enabled in composite_capabilities.items() if not enabled
    ]
    available_low_level = [
        name for name, enabled in low_level_entrypoints.items() if enabled
    ]
    missing_low_level = [
        name for name, enabled in low_level_entrypoints.items() if not enabled
    ]
    low_level_assisted_formal_objects = {
        "statistical_summary_object": all(
            low_level_entrypoints.get(name, False)
            for name in _STATS_FOUNDATION_LOW_LEVEL_SUMMARY_REQUIREMENTS
        ),
        "robust_metrics_table": all(
            low_level_entrypoints.get(name, False)
            for name in _STATS_FOUNDATION_LOW_LEVEL_ROBUST_REQUIREMENTS
        ),
        "distribution_compare_card": False,
        "outlier_sample_record": False,
    }
    low_level_formal_object_bridge_coverage = {
        "statistical_summary_object": {
            "required_entrypoints": list(_STATS_FOUNDATION_LOW_LEVEL_SUMMARY_REQUIREMENTS),
            "ready": low_level_assisted_formal_objects["statistical_summary_object"],
        },
        "robust_metrics_table": {
            "required_entrypoints": list(_STATS_FOUNDATION_LOW_LEVEL_ROBUST_REQUIREMENTS),
            "ready": low_level_assisted_formal_objects["robust_metrics_table"],
        },
    }
    composite_formal_object_bridge_coverage = {
        object_id: {
            "required_capabilities": list(requirements),
            "ready": bool(
                array_bridge_ready
                and all(composite_capabilities.get(name, False) for name in requirements)
            ),
        }
        for object_id, requirements in _STATS_FOUNDATION_COMPOSITE_FORMAL_OBJECT_REQUIREMENTS.items()
    }
    composite_backed_formal_objects = {
        object_id: bool(coverage["ready"])
        for object_id, coverage in composite_formal_object_bridge_coverage.items()
    }
    return {
        "packet_id": HALA_STATS_FOUNDATION_PACKET,
        "workflow_stage": HALA_STATS_WORKFLOW_STAGE,
        "native_library_loaded": lib is not None,
        "array_bridge_ready": array_bridge_ready,
        "composite_bridge_ready": array_bridge_ready and not missing_composite,
        "composite_native_symbols": dict(_STATS_FOUNDATION_COMPOSITE_NATIVE_SYMBOLS),
        "composite_capabilities": composite_capabilities,
        "available_composite_capabilities": available_composite,
        "missing_composite_capabilities": missing_composite,
        "low_level_native_symbols": dict(_STATS_FOUNDATION_LOW_LEVEL_NATIVE_SYMBOLS),
        "low_level_entrypoints": low_level_entrypoints,
        "available_low_level_entrypoints": available_low_level,
        "missing_low_level_entrypoints": missing_low_level,
        "low_level_assisted_formal_objects": low_level_assisted_formal_objects,
        "low_level_formal_object_bridge_coverage": low_level_formal_object_bridge_coverage,
        "available_low_level_assisted_formal_objects": [
            name
            for name, enabled in low_level_assisted_formal_objects.items()
            if enabled
        ],
        "missing_low_level_assisted_formal_objects": [
            name
            for name, enabled in low_level_assisted_formal_objects.items()
            if not enabled
        ],
        "composite_formal_object_bridge_coverage": composite_formal_object_bridge_coverage,
        "composite_backed_formal_objects": composite_backed_formal_objects,
        "available_composite_backed_formal_objects": [
            name
            for name, enabled in composite_backed_formal_objects.items()
            if enabled
        ],
        "missing_composite_backed_formal_objects": [
            name
            for name, enabled in composite_backed_formal_objects.items()
            if not enabled
        ],
    }


def _native_vector_to_hala(lib: Any, value: np.ndarray) -> Tuple[_HalaArrayPtr, np.ndarray]:
    vector = np.ascontiguousarray(np.asarray(value, dtype=np.float64).reshape(-1))
    shape = (ctypes.c_int64 * 1)(int(vector.size))
    handle = lib.hala_array_from_data(
        vector.ctypes.data_as(ctypes.c_void_p),
        ctypes.c_int32(1),
        shape,
        ctypes.c_int32(_HALA_NATIVE_F64),
    )
    if not handle:
        raise RuntimeError("failed to create native stats input array")
    return handle, vector


def _native_array_decref(lib: Any, handle: Optional[_HalaArrayPtr]) -> None:
    if lib is None or not handle:
        return
    lib.hala_array_decref(handle)


def _native_low_level_statistic(
    name: str,
    value: Any,
    *extra_args: float,
) -> Optional[float]:
    lib = _stats_foundation_native_lib()
    if lib is None:
        return None
    symbol = _STATS_FOUNDATION_LOW_LEVEL_NATIVE_SYMBOLS.get(name)
    if symbol is None or not hasattr(lib, symbol):
        return None

    vector = np.asarray(value, dtype=np.float64).reshape(-1)
    if vector.size == 0 or not np.all(np.isfinite(vector)):
        return None

    handle = None
    try:
        handle, native_vector = _native_vector_to_hala(lib, vector)
        func = getattr(lib, symbol)
        result = func(handle, *extra_args) if extra_args else func(handle)
        value = float(result)
    except (AttributeError, OSError, TypeError, ValueError):
        return None
    finally:
        _native_array_decref(lib, handle)

    if native_vector.size != vector.size:
        return None
    return value


def _native_low_level_huber(
    value: Any,
    tuning_constant: float = 1.345,
) -> Optional[Tuple[float, float]]:
    lib = _stats_foundation_native_lib()
    if lib is None or not hasattr(lib, "hala_huber_m_estimate"):
        return None

    vector = np.asarray(value, dtype=np.float64).reshape(-1)
    if vector.size == 0 or not np.all(np.isfinite(vector)):
        return None

    handle = None
    try:
        handle, native_vector = _native_vector_to_hala(lib, vector)
        result = lib.hala_huber_m_estimate(handle, ctypes.c_double(float(tuning_constant)))
        location = float(result.location)
        scale = float(result.scale)
    except (AttributeError, OSError, TypeError, ValueError):
        return None
    finally:
        _native_array_decref(lib, handle)

    if native_vector.size != vector.size or not np.isfinite(location):
        return None
    return location, scale


def _native_low_level_summary_object(
    prepared: "_PreparedVector",
    clean: np.ndarray,
    requested_percentiles: Tuple[float, ...],
    diagnostics: Tuple[DiagnosticRecord, ...],
) -> Optional["StatisticalSummaryObject"]:
    required_values = {
        "mean_all": _native_low_level_statistic("mean_all", clean),
        "median": _native_low_level_statistic("median", clean),
        "percentile_25": _native_low_level_statistic("percentile", clean, 25.0),
        "percentile_75": _native_low_level_statistic("percentile", clean, 75.0),
        "skewness": _native_low_level_statistic("skewness", clean),
        "kurtosis": _native_low_level_statistic("kurtosis", clean),
    }
    if any(value is None for value in required_values.values()):
        return None

    mean_value = float(required_values["mean_all"])
    median_value = float(required_values["median"])
    q1 = float(required_values["percentile_25"])
    q3 = float(required_values["percentile_75"])
    if clean.size <= 1:
        variance = 0.0
    else:
        centered = clean - mean_value
        variance = float(np.dot(centered, centered) / float(clean.size - 1))
    std_dev = float(np.sqrt(max(variance, 0.0)))
    std_err = float(std_dev / np.sqrt(clean.size)) if clean.size > 0 else 0.0
    minimum = float(np.min(clean))
    maximum = float(np.max(clean))

    percentile_map: Dict[str, float] = {}
    for percentile in requested_percentiles:
        native_percentile = _native_low_level_statistic("percentile", clean, float(percentile))
        if native_percentile is None:
            native_percentile = float(np.percentile(clean, percentile, method="linear"))
        percentile_map[_label_percentile(percentile)] = float(native_percentile)

    geometric = _geometric_mean(clean)
    harmonic = _harmonic_mean(clean)
    trimmed = _trimmed_mean(clean, 0.05)
    winsorized = _winsorized_mean(clean, 0.05)
    mad_value = _raw_mad(clean, center=median_value)
    aad_value = _aad(clean, mean_value)
    cv = float(std_dev / abs(mean_value)) if abs(mean_value) > 1e-300 else float("nan")

    return StatisticalSummaryObject(
        packet_id=HALA_STATS_FOUNDATION_PACKET,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        workflow_stage=HALA_STATS_WORKFLOW_STAGE,
        sample_count=prepared.sample_count,
        effective_count=prepared.effective_count,
        missing_count=prepared.missing_count,
        nonfinite_count=prepared.nonfinite_count,
        weighted=False,
        weight_sum=None,
        mean=mean_value,
        variance=variance,
        std_dev=std_dev,
        std_err=std_err,
        minimum=minimum,
        maximum=maximum,
        data_range=maximum - minimum,
        median=median_value,
        q1=q1,
        q3=q3,
        iqr=q3 - q1,
        skewness=float(required_values["skewness"]),
        kurtosis=float(required_values["kurtosis"]),
        cv=cv,
        geometric_mean=geometric,
        harmonic_mean=harmonic,
        trimmed_mean_05=trimmed,
        winsorized_mean_05=winsorized,
        mad=mad_value,
        aad=aad_value,
        percentiles=percentile_map,
        diagnostics=diagnostics,
    )


def _native_summary_percentiles(
    clean: np.ndarray,
    requested_percentiles: Tuple[float, ...],
    native_summary: _HalaStatSummaryNative,
    *,
    weights: Optional[np.ndarray],
) -> Dict[str, float]:
    percentile_map: Dict[str, float] = {}
    if weights is None:
        for percentile in requested_percentiles:
            if percentile == 25.0:
                value = native_summary.q1
            elif percentile == 50.0:
                value = native_summary.median
            elif percentile == 75.0:
                value = native_summary.q3
            else:
                value = float(np.percentile(clean, percentile, method="linear"))
            percentile_map[_label_percentile(percentile)] = float(value)
        return percentile_map

    sorter = np.argsort(clean)
    sorted_values = clean[sorter]
    sorted_weights = weights[sorter]
    for percentile in requested_percentiles:
        if percentile == 25.0:
            value = native_summary.q1
        elif percentile == 50.0:
            value = native_summary.median
        elif percentile == 75.0:
            value = native_summary.q3
        else:
            value = _weighted_quantile(sorted_values, sorted_weights, percentile / 100.0)
        percentile_map[_label_percentile(percentile)] = float(value)
    return percentile_map


def _native_stats_statistical_summary(
    prepared: "_PreparedVector",
    clean: np.ndarray,
    requested_percentiles: Tuple[float, ...],
    diagnostics: Tuple[DiagnosticRecord, ...],
    *,
    effective_weights: Optional[np.ndarray],
) -> Optional["StatisticalSummaryObject"]:
    lib = _stats_foundation_native_lib()
    if lib is None:
        return None
    capabilities = getattr(lib, "_hala_stats_foundation_available", {})
    if effective_weights is None:
        if not capabilities.get("summary", False):
            return None
    else:
        if not capabilities.get("weighted_summary", False):
            return None
        if clean.size != effective_weights.size:
            return None
        if float(np.sum(effective_weights)) <= 0.0:
            return None

    data_handle = None
    weight_handle = None
    try:
        data_handle, native_clean = _native_vector_to_hala(lib, clean)
        weight_sum = None
        weighted = effective_weights is not None
        if effective_weights is None:
            native_summary = lib.hala_stat_summary_compute(data_handle)
            effective_count = prepared.effective_count
            percentile_map = _native_summary_percentiles(
                native_clean,
                requested_percentiles,
                native_summary,
                weights=None,
            )
        else:
            weight_handle, native_weights = _native_vector_to_hala(lib, effective_weights)
            native_summary = lib.hala_stat_summary_weighted(data_handle, weight_handle)
            weight_sum = float(np.sum(native_weights))
            effective_count = int(native_clean.size)
            percentile_map = _native_summary_percentiles(
                native_clean,
                requested_percentiles,
                native_summary,
                weights=native_weights,
            )
        return StatisticalSummaryObject(
            packet_id=HALA_STATS_FOUNDATION_PACKET,
            semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
            workflow_stage=HALA_STATS_WORKFLOW_STAGE,
            sample_count=prepared.sample_count,
            effective_count=effective_count,
            missing_count=prepared.missing_count,
            nonfinite_count=prepared.nonfinite_count,
            weighted=weighted,
            weight_sum=weight_sum,
            mean=float(native_summary.mean),
            variance=float(native_summary.variance),
            std_dev=float(native_summary.std_dev),
            std_err=float(native_summary.std_err),
            minimum=float(native_summary.min),
            maximum=float(native_summary.max),
            data_range=float(native_summary.range),
            median=float(native_summary.median),
            q1=float(native_summary.q1),
            q3=float(native_summary.q3),
            iqr=float(native_summary.iqr),
            skewness=float(native_summary.skewness),
            kurtosis=float(native_summary.kurtosis),
            cv=float(native_summary.cv),
            geometric_mean=float(native_summary.geometric_mean),
            harmonic_mean=float(native_summary.harmonic_mean),
            trimmed_mean_05=float(native_summary.trimmed_mean),
            winsorized_mean_05=float(native_summary.winsorized_mean),
            mad=float(native_summary.mad),
            aad=float(native_summary.aad),
            percentiles=percentile_map,
            diagnostics=diagnostics,
        )
    except Exception:
        return None
    finally:
        _native_array_decref(lib, weight_handle)
        _native_array_decref(lib, data_handle)


def _native_stats_outlier_sample_record(
    prepared: "_PreparedVector",
    diagnostics: Tuple[DiagnosticRecord, ...],
    *,
    method: str,
    threshold: Optional[float],
    alpha: float,
) -> Optional["OutlierSampleRecord"]:
    lib = _stats_foundation_native_lib()
    if lib is None:
        return None

    method_capability = {
        "iqr": "outlier_iqr",
        "zscore": "outlier_zscore",
        "modified_zscore": "outlier_modified_zscore",
        "grubbs": "outlier_grubbs",
    }
    capabilities = getattr(lib, "_hala_stats_foundation_available", {})
    capability = method_capability.get(method)
    if capability is None or not capabilities.get(capability, False):
        return None
    if not capabilities.get("outlier_free", False):
        return None
    if method == "grubbs" and prepared.clean.size < 3:
        return None

    data_handle = None
    native_record = None
    try:
        data_handle, native_clean = _native_vector_to_hala(lib, prepared.clean)
        if method == "iqr":
            native_record = lib.hala_outlier_detect_iqr(
                data_handle,
                ctypes.c_double(1.5 if threshold is None else float(threshold)),
            )
        elif method == "zscore":
            native_record = lib.hala_outlier_detect_zscore(
                data_handle,
                ctypes.c_double(3.0 if threshold is None else float(threshold)),
            )
        elif method == "modified_zscore":
            native_record = lib.hala_outlier_detect_modified_zscore(
                data_handle,
                ctypes.c_double(3.5 if threshold is None else float(threshold)),
            )
        else:
            native_record = lib.hala_outlier_detect_grubbs(
                data_handle,
                ctypes.c_double(alpha),
            )

        samples = []
        for offset in range(int(native_record.count)):
            clean_index = int(native_record.indices[offset])
            if clean_index < 0 or clean_index >= prepared.clean_indices.size:
                return None
            value_item = float(native_record.values[offset])
            side = (
                "low"
                if np.isfinite(native_record.lower_fence) and value_item < native_record.lower_fence
                else "high"
            )
            samples.append(
                OutlierSample(
                    index=int(prepared.clean_indices[clean_index]),
                    value=value_item,
                    score=float(native_record.scores[offset]),
                    side=side,
                )
            )
        return OutlierSampleRecord(
            packet_id=HALA_STATS_FOUNDATION_PACKET,
            semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
            workflow_stage=HALA_STATS_WORKFLOW_STAGE,
            sample_count=prepared.sample_count,
            effective_count=prepared.effective_count,
            method=method,
            threshold_lower=float(native_record.lower_fence),
            threshold_upper=float(native_record.upper_fence),
            outlier_count=len(samples),
            outlier_fraction=(len(samples) / native_clean.size) if native_clean.size > 0 else 0.0,
            samples=tuple(samples),
            diagnostics=diagnostics,
        )
    except Exception:
        return None
    finally:
        if native_record is not None and capabilities.get("outlier_free", False):
            try:
                lib.hala_outlier_record_free(ctypes.byref(native_record))
            except Exception:
                pass
        _native_array_decref(lib, data_handle)


def _native_stats_robust_metrics_table(
    prepared: "_PreparedVector",
    diagnostics: Tuple[DiagnosticRecord, ...],
) -> Optional["RobustMetricsTable"]:
    clean = prepared.clean
    if clean.size == 0 or _requires_pairwise_subsample(int(clean.size)):
        return None

    lib = _stats_foundation_native_lib()
    capabilities = getattr(lib, "_hala_stats_foundation_available", {}) if lib is not None else {}
    if lib is None or not capabilities.get("robust_metrics", False):
        return None

    data_handle = None
    try:
        data_handle, _ = _native_vector_to_hala(lib, clean)
        native_metrics = lib.hala_robust_metrics_compute(data_handle)
        q1, q3 = (float(item) for item in np.percentile(clean, [25.0, 75.0], method="linear"))
        return RobustMetricsTable(
            packet_id=HALA_STATS_FOUNDATION_PACKET,
            semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
            workflow_stage=HALA_STATS_WORKFLOW_STAGE,
            sample_count=prepared.sample_count,
            effective_count=prepared.effective_count,
            median=float(native_metrics.median),
            mad=float(native_metrics.mad),
            normalized_mad=1.4826 * float(native_metrics.mad),
            biweight_midvariance=float(native_metrics.biweight_midvar),
            qn_scale=float(native_metrics.qn_scale),
            sn_scale=float(native_metrics.sn_scale),
            huber_location=float(native_metrics.huber_location),
            huber_scale=float(native_metrics.huber_scale),
            trimmed_mean_10=float(native_metrics.trimmed_mean_10),
            trimmed_mean_20=float(native_metrics.trimmed_mean_20),
            winsorized_variance_20=float(native_metrics.winsorized_var),
            hodges_lehmann=float(native_metrics.hodges_lehmann),
            tau_scale=float(native_metrics.tau_scale),
            iqr=q3 - q1,
            tukey_lower_fence=q1 - 1.5 * (q3 - q1),
            tukey_upper_fence=q3 + 1.5 * (q3 - q1),
            diagnostics=diagnostics,
        )
    except Exception:
        return None
    finally:
        _native_array_decref(lib, data_handle)


def _native_low_level_robust_metrics_table(
    prepared: "_PreparedVector",
    diagnostics: Tuple[DiagnosticRecord, ...],
) -> Optional["RobustMetricsTable"]:
    clean = prepared.clean
    if clean.size == 0 or _requires_pairwise_subsample(int(clean.size)):
        return None

    required_values = {
        "median": _native_low_level_statistic("median", clean),
        "percentile_25": _native_low_level_statistic("percentile", clean, 25.0),
        "percentile_75": _native_low_level_statistic("percentile", clean, 75.0),
        "mad": _native_low_level_statistic("mad", clean),
        "biweight_midvariance": _native_low_level_statistic("biweight_midvariance", clean),
        "qn_scale": _native_low_level_statistic("qn_scale", clean),
        "sn_scale": _native_low_level_statistic("sn_scale", clean),
        "trimmed_mean_10": _native_low_level_statistic("trimmed_mean", clean, 0.10),
        "trimmed_mean_20": _native_low_level_statistic("trimmed_mean", clean, 0.20),
        "hodges_lehmann": _native_low_level_statistic("hodges_lehmann", clean),
        "tau_scale": _native_low_level_statistic("tau_scale", clean),
    }
    huber = _native_low_level_huber(clean, 1.345)
    if any(value is None for value in required_values.values()) or huber is None:
        return None

    q1 = float(required_values["percentile_25"])
    q3 = float(required_values["percentile_75"])
    mad_value = float(required_values["mad"])
    huber_location, huber_scale = huber
    return RobustMetricsTable(
        packet_id=HALA_STATS_FOUNDATION_PACKET,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        workflow_stage=HALA_STATS_WORKFLOW_STAGE,
        sample_count=prepared.sample_count,
        effective_count=prepared.effective_count,
        median=float(required_values["median"]),
        mad=mad_value,
        normalized_mad=1.4826 * mad_value,
        biweight_midvariance=float(required_values["biweight_midvariance"]),
        qn_scale=float(required_values["qn_scale"]),
        sn_scale=float(required_values["sn_scale"]),
        huber_location=huber_location,
        huber_scale=huber_scale,
        trimmed_mean_10=float(required_values["trimmed_mean_10"]),
        trimmed_mean_20=float(required_values["trimmed_mean_20"]),
        winsorized_variance_20=_winsorized_variance(clean, 0.20),
        hodges_lehmann=float(required_values["hodges_lehmann"]),
        tau_scale=float(required_values["tau_scale"]),
        iqr=q3 - q1,
        tukey_lower_fence=q1 - 1.5 * (q3 - q1),
        tukey_upper_fence=q3 + 1.5 * (q3 - q1),
        diagnostics=diagnostics,
    )


def _native_stats_distribution_compare_card(
    prepared: "_PreparedVector",
    diagnostics: Tuple[DiagnosticRecord, ...],
) -> Optional["DistributionCompareCard"]:
    clean = prepared.clean
    if clean.size == 0 or clean.size < 3:
        return None

    std_dev = float(np.std(clean, ddof=1))
    if not np.isfinite(std_dev) or std_dev <= 1e-300:
        return None

    lib = _stats_foundation_native_lib()
    capabilities = getattr(lib, "_hala_stats_foundation_available", {}) if lib is not None else {}
    if lib is None or not capabilities.get("distribution_compare", False):
        return None

    data_handle = None
    try:
        standardized = np.asarray((clean - float(np.mean(clean))) / std_dev, dtype=np.float64)
        data_handle, _ = _native_vector_to_hala(lib, standardized)
        native_card = lib.hala_dist_compare_card_compute(data_handle)
        ks_statistic = float(native_card.ks_statistic)
        ks_pvalue = _ks_pvalue_from_statistic(ks_statistic, int(clean.size))
        ad_statistic = float(native_card.ad_statistic)
        ad_pvalue = _anderson_darling_pvalue(ad_statistic)
        pvalues = (
            ks_pvalue,
            float(native_card.sw_pvalue),
            ad_pvalue,
            float(native_card.jb_pvalue),
            float(native_card.lilliefors_pvalue),
        )
        return DistributionCompareCard(
            packet_id=HALA_STATS_FOUNDATION_PACKET,
            semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
            workflow_stage=HALA_STATS_WORKFLOW_STAGE,
            sample_count=prepared.sample_count,
            effective_count=prepared.effective_count,
            reference_distribution="normal",
            ks_statistic=ks_statistic,
            ks_pvalue=ks_pvalue,
            shapiro_wilk_statistic=float(native_card.sw_statistic),
            shapiro_wilk_pvalue=float(native_card.sw_pvalue),
            anderson_darling_statistic=ad_statistic,
            anderson_darling_pvalue=ad_pvalue,
            jarque_bera_statistic=float(native_card.jb_statistic),
            jarque_bera_pvalue=float(native_card.jb_pvalue),
            lilliefors_statistic=float(native_card.lilliefors_stat),
            lilliefors_pvalue=float(native_card.lilliefors_pvalue),
            normality_consensus_05=bool(all(np.isfinite(pvalue) and pvalue >= 0.05 for pvalue in pvalues)),
            diagnostics=diagnostics,
        )
    except Exception:
        return None
    finally:
        _native_array_decref(lib, data_handle)


class StatsStage(str, Enum):
    FOUNDATION_FREEZE = "foundation_freeze"
    FIRST_USABLE = "first_usable_capability"
    CROSS_MODULE = "cross_module_coordination"
    PERFORMANCE_CLOSURE = "performance_closure"


class StatsCommitmentLevel(str, Enum):
    PUBLIC_MAINLINE = "public_mainline"
    INTERNAL_VALIDATION = "internal_validation"


class StatsGateDimension(str, Enum):
    FUNCTIONAL_COMPLETENESS = "functional_completeness"
    NUMERICAL_STABILITY = "numerical_stability"
    PERFORMANCE_CEILING = "performance_ceiling"


def _project_root() -> Path:
    return hala_project_root(__file__)


def _asset_path() -> Path:
    return hala_resource_root(
        __file__,
        "hala-stats",
        "assets",
        "stats_foundation_freeze.json",
    )


def _resource_root() -> Path:
    return hala_resource_root(__file__, "hala-stats")


def _foundation_seed_path() -> Path:
    return hala_resource_root(
        __file__,
        "hala-stats",
        "assets",
        HALA_STATS_FOUNDATION_INTERNAL_SEED_ASSET_NAME,
    )


@lru_cache(maxsize=1)
def _foundation_asset() -> Dict[str, Any]:
    asset_path = _asset_path()
    if not asset_path.exists():
        asset_path = _foundation_seed_path()
    with asset_path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _diagnostic_record_from_asset(payload: Mapping[str, Any]) -> DiagnosticRecord:
    return DiagnosticRecord(
        code=str(payload.get("code", "")),
        severity=DiagnosticSeverity(str(payload.get("severity", DiagnosticSeverity.INFO.value))),
        message=str(payload.get("message", "")),
        context={str(key): value for key, value in dict(payload.get("context", {})).items()},
    )

@lru_cache(maxsize=2)
def _frozen_acceptance_report(public_only: bool) -> "StatsAcceptanceReport":
    acceptance_path = _resource_root() / "acceptance_reports" / "stats_foundation_freeze_regression.json"
    with acceptance_path.open("r", encoding="utf-8") as handle:
        payload = json.load(handle)

    sample_ids = tuple(case.case_id for case in hala_stats_acceptance_cases(public_only=public_only))
    if not sample_ids:
        sample_ids = tuple(str(value) for value in payload.get("sample_ids", ()))

    return StatsAcceptanceReport(
        packet_id=str(payload.get("packet_id", HALA_STATS_ACCEPTANCE_PACKET)),
        semantic_version=str(payload.get("semantic_version", HALA_STATS_OBJECT_SEMANTIC_VERSION)),
        workflow_stage=str(payload.get("workflow_stage", HALA_STATS_WORKFLOW_STAGE)),
        functionality_score=float(payload.get("functionality_score", 0.0)),
        numerical_stability_drift=float(payload.get("numerical_stability_drift", 0.0)),
        performance_observations_per_second=float(payload.get("performance_observations_per_second", 0.0)),
        functionality_pass=bool(payload.get("functionality_pass", False)),
        numerical_stability_pass=bool(payload.get("numerical_stability_pass", False)),
        performance_pass=bool(payload.get("performance_pass", False)),
        sample_ids=sample_ids,
        diagnostics=tuple(
            _diagnostic_record_from_asset(item) for item in payload.get("diagnostics", ())
        ),
        schema_version=int(payload.get("schema_version", HALA_STATS_OBJECT_SCHEMA_VERSION)),
        version_tag=str(payload.get("version_tag", HALA_STATS_OBJECT_VERSION_TAG)),
        asset_path=str(
            payload.get("asset_path", "acceptance_reports/stats_foundation_freeze_regression")
        ),
    )


def _plain_value(value: Any) -> Any:
    if hasattr(value, "to_dict"):
        return value.to_dict()
    if isinstance(value, tuple):
        return [_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_plain_value(item) for item in value]
    if isinstance(value, dict):
        return {key: _plain_value(item) for key, item in value.items()}
    if isinstance(value, np.generic):
        return value.item()
    return value


def _dataclass_to_dict(value: Any) -> Dict[str, Any]:
    return _json_asset_value(
        {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}
    )


def _json_asset_value(value: Any) -> Any:
    plain = _plain_value(value)
    if isinstance(plain, float):
        return plain if np.isfinite(plain) else None
    if isinstance(plain, list):
        return [_json_asset_value(item) for item in plain]
    if isinstance(plain, tuple):
        return [_json_asset_value(item) for item in plain]
    if isinstance(plain, dict):
        return {str(key): _json_asset_value(item) for key, item in plain.items()}
    return plain


def _workspace_record(kind: str, payload: Any, *, asset_path: Optional[str] = None) -> Dict[str, Any]:
    record = {
        "artifact_family": "stats",
        "artifact_kind": kind,
        "version_tag": HALA_STATS_OBJECT_VERSION_TAG,
        "payload": payload.to_dict(),
    }
    if asset_path is not None:
        record["asset_path"] = asset_path
    return record


def _label_percentile(percentile: float) -> str:
    rounded = round(float(percentile), 8)
    if float(int(rounded)) == rounded:
        return f"{int(rounded)}%"
    return f"{rounded:g}%"


def _sample_package_asset_relative_path(case_id: str) -> str:
    stem = case_id[:-3] if case_id.endswith("_v1") else case_id
    return f"public_samples/{stem}_package_v1.json"


def _supplemented_acceptance_case_items(*, public_only: bool) -> Tuple[Mapping[str, Any], ...]:
    asset = _foundation_asset()
    items = [dict(item) for item in asset.get("acceptance_cases", ())]
    if public_only:
        return tuple(item for item in items if bool(item.get("public", False)))

    case_ids = {str(item.get("case_id", "")) for item in items}
    has_internal_case = any(not bool(item.get("public", False)) for item in items)
    if has_internal_case:
        return tuple(items)

    benchmark_asset = _resource_root() / HALA_STATS_INTERNAL_BENCHMARK_ASSET_PATH
    supplemental_items: Tuple[Mapping[str, Any], ...]
    if benchmark_asset.exists():
        with benchmark_asset.open("r", encoding="utf-8") as handle:
            supplemental_items = (json.load(handle),)
    else:
        supplemental_items = _INTERNAL_ACCEPTANCE_CASE_FALLBACKS

    for item in supplemental_items:
        case_id = str(item.get("case_id", ""))
        if case_id and case_id not in case_ids:
            items.append(dict(item))
            case_ids.add(case_id)
    return tuple(items)


def _canonical_public_result_package() -> StatsResultObjectPackage:
    for case in hala_stats_acceptance_cases(public_only=True):
        if case.public:
            return _result_package_from_acceptance_case(case)
    raise RuntimeError("expected at least one public stats acceptance case")


def _canonical_public_result_object_asset_bundle() -> Dict[str, Dict[str, Any]]:
    return hala_stats_result_object_asset_bundle(_canonical_public_result_package())


def _workflow_entry_relative_asset_path(workflow_id: str) -> str:
    normalized_workflow_id = str(workflow_id).strip()
    if not normalized_workflow_id:
        raise ValueError("workflow_id must not be empty")
    return _runtime_asset_export_relative_path(
        f"workspace_entry/{normalized_workflow_id}_workflow_entry",
        default_name=f"{normalized_workflow_id}_workflow_entry",
    )


def _canonical_workflow_entry_case(
    workflow_id: str,
    *,
    public_only: bool,
) -> "StatsAcceptanceCase":
    for case in hala_stats_acceptance_cases(public_only=public_only):
        if workflow_id in case.workflow_lanes:
            return case
    raise RuntimeError(
        f"expected at least one acceptance case for frozen stats workflow_id: {workflow_id}"
    )


def _normalize_percentiles(percentiles: Optional[Sequence[float]]) -> Tuple[float, ...]:
    if percentiles is None:
        percentiles = _DEFAULT_PERCENTILES
    unique = []
    seen = set()
    for percentile in percentiles:
        value = float(percentile)
        if value < 0.0 or value > 100.0:
            raise ValueError("percentiles must lie in [0, 100]")
        key = round(value, 8)
        if key in seen:
            continue
        seen.add(key)
        unique.append(value)
    for required in (25.0, 50.0, 75.0):
        key = round(required, 8)
        if key not in seen:
            unique.append(required)
    unique.sort()
    return tuple(unique)


def _raw_mad(data: np.ndarray, *, center: Optional[float] = None) -> float:
    if data.size == 0:
        return float("nan")
    if center is None:
        center = float(np.median(data))
    return float(np.median(np.abs(data - center)))


def _aad(data: np.ndarray, mean_value: float) -> float:
    if data.size == 0:
        return float("nan")
    return float(np.mean(np.abs(data - mean_value)))


def _trimmed_mean(data: np.ndarray, proportion: float) -> float:
    if data.size == 0:
        return float("nan")
    if proportion < 0.0 or proportion >= 0.5:
        return float("nan")
    sorted_data = np.sort(data)
    cut = int(np.floor(proportion * sorted_data.size))
    if cut == 0:
        return float(np.mean(sorted_data))
    if 2 * cut >= sorted_data.size:
        return float("nan")
    return float(np.mean(sorted_data[cut:sorted_data.size - cut]))


def _winsorized_view(data: np.ndarray, proportion: float) -> np.ndarray:
    if data.size == 0:
        return np.asarray([], dtype=np.float64)
    sorted_data = np.sort(data)
    cut = int(np.floor(proportion * sorted_data.size))
    if cut <= 0:
        return sorted_data.copy()
    lo = sorted_data[cut]
    hi = sorted_data[sorted_data.size - 1 - cut]
    clipped = sorted_data.copy()
    clipped[:cut] = lo
    clipped[sorted_data.size - cut :] = hi
    return clipped


def _winsorized_mean(data: np.ndarray, proportion: float) -> float:
    winsorized = _winsorized_view(data, proportion)
    if winsorized.size == 0:
        return float("nan")
    return float(np.mean(winsorized))


def _winsorized_variance(data: np.ndarray, proportion: float) -> float:
    winsorized = _winsorized_view(data, proportion)
    if winsorized.size == 0:
        return float("nan")
    if winsorized.size == 1:
        return 0.0
    return float(np.var(winsorized, ddof=1))


def _geometric_mean(data: np.ndarray) -> float:
    if data.size == 0 or np.any(data <= 0.0):
        return float("nan")
    return float(np.exp(np.mean(np.log(data))))


def _harmonic_mean(data: np.ndarray) -> float:
    if data.size == 0:
        return float("nan")
    if np.any(data == 0.0):
        return 0.0
    inv_sum = np.sum(1.0 / data)
    if np.abs(inv_sum) < 1e-300:
        return float("nan")
    return float(data.size / inv_sum)


def _moment_skewness(data: np.ndarray, mean_value: float) -> float:
    if data.size == 0:
        return float("nan")
    centered = data - mean_value
    pm2 = np.mean(centered * centered)
    if pm2 <= 1e-30:
        return 0.0
    pm3 = np.mean(centered * centered * centered)
    return float(pm3 / (pm2 ** 1.5))


def _moment_kurtosis(data: np.ndarray, mean_value: float) -> float:
    if data.size == 0:
        return float("nan")
    centered = data - mean_value
    pm2 = np.mean(centered * centered)
    if pm2 <= 1e-30:
        return 0.0
    pm4 = np.mean(centered ** 4)
    return float(pm4 / (pm2 * pm2) - 3.0)


def _weighted_quantile(values: np.ndarray, weights: np.ndarray, probability: float) -> float:
    if values.size == 0:
        return float("nan")
    if values.size == 1:
        return float(values[0])
    probability = float(np.clip(probability, 0.0, 1.0))
    sorter = np.argsort(values)
    values = values[sorter]
    weights = weights[sorter]
    positive_mask = weights > 0.0
    values = values[positive_mask]
    weights = weights[positive_mask]
    if values.size == 0:
        return float("nan")
    if values.size == 1:
        return float(values[0])
    total = float(np.sum(weights))
    if total <= 0.0:
        return float("nan")
    # Center the cumulative-weight knots so equal weights collapse back to the
    # ordinary linear percentile grid while preserving invariance to global
    # rescaling of the weights.
    cumulative = np.cumsum(weights) - 0.5 * weights
    left = float(cumulative[0])
    right = float(cumulative[-1])
    if right - left <= 1e-300:
        return float(values[-1])
    normalized_knots = (cumulative - left) / (right - left)
    return float(
        np.interp(
            probability,
            normalized_knots,
            values,
            left=float(values[0]),
            right=float(values[-1]),
        )
    )


def _sample_variance(data: np.ndarray) -> float:
    if data.size <= 1:
        return 0.0
    return float(np.var(data, ddof=1))


def _weighted_mean(data: np.ndarray, weights: np.ndarray) -> float:
    total_weight = float(np.sum(weights))
    if total_weight <= 0.0:
        return float("nan")
    return float(np.dot(data, weights) / total_weight)


def _weighted_sample_variance(data: np.ndarray, weights: np.ndarray, mean_value: float) -> float:
    total_weight = float(np.sum(weights))
    if total_weight <= 0.0:
        return float("nan")
    w2_sum = float(np.dot(weights, weights))
    denominator = total_weight - w2_sum / total_weight
    if denominator <= 1e-300:
        return 0.0
    centered = data - mean_value
    return float(np.dot(weights, centered * centered) / denominator)


def _weighted_effective_count(weights: np.ndarray) -> float:
    total_weight = float(np.sum(weights))
    if total_weight <= 0.0:
        return 0.0
    return float((total_weight * total_weight) / np.dot(weights, weights))


def _positive_weight_observations(
    data: np.ndarray,
    weights: np.ndarray,
) -> Tuple[np.ndarray, np.ndarray]:
    if data.size != weights.size:
        raise ValueError("data and weights must have the same length")
    positive_mask = weights > 0.0
    return (
        np.asarray(data[positive_mask], dtype=np.float64),
        np.asarray(weights[positive_mask], dtype=np.float64),
    )


def _weighted_geometric_mean(data: np.ndarray, weights: np.ndarray) -> float:
    values, effective_weights = _positive_weight_observations(data, weights)
    if values.size == 0:
        return float("nan")
    if np.any(values <= 0.0):
        return float("nan")
    total_weight = float(np.sum(effective_weights))
    if total_weight <= 0.0:
        return float("nan")
    return float(np.exp(np.dot(effective_weights, np.log(values)) / total_weight))


def _weighted_harmonic_mean(data: np.ndarray, weights: np.ndarray) -> float:
    values, effective_weights = _positive_weight_observations(data, weights)
    if values.size == 0:
        return float("nan")
    if np.any(values == 0.0):
        return 0.0
    denominator = float(np.dot(effective_weights, 1.0 / values))
    if abs(denominator) < 1e-300:
        return float("nan")
    return float(np.sum(effective_weights) / denominator)


def _trim_weighted_tails(sorted_weights: np.ndarray, proportion: float) -> np.ndarray:
    if proportion < 0.0 or proportion >= 0.5:
        return np.asarray([], dtype=np.float64)
    adjusted = np.asarray(sorted_weights, dtype=np.float64).copy()
    total_weight = float(np.sum(adjusted))
    if total_weight <= 0.0:
        return adjusted
    tail_weight = proportion * total_weight

    remaining = tail_weight
    for index in range(adjusted.size):
        if remaining <= 1e-300:
            break
        removed = min(float(adjusted[index]), remaining)
        adjusted[index] -= removed
        remaining -= removed

    remaining = tail_weight
    for index in range(adjusted.size - 1, -1, -1):
        if remaining <= 1e-300:
            break
        removed = min(float(adjusted[index]), remaining)
        adjusted[index] -= removed
        remaining -= removed
    return adjusted


def _weighted_trimmed_mean(data: np.ndarray, weights: np.ndarray, proportion: float) -> float:
    values, effective_weights = _positive_weight_observations(data, weights)
    if values.size == 0:
        return float("nan")
    sorter = np.argsort(values)
    sorted_values = values[sorter]
    sorted_weights = effective_weights[sorter]
    trimmed_weights = _trim_weighted_tails(sorted_weights, proportion)
    remaining_weight = float(np.sum(trimmed_weights))
    if remaining_weight <= 1e-300:
        return float("nan")
    return float(np.dot(sorted_values, trimmed_weights) / remaining_weight)


def _weighted_winsorized_mean(data: np.ndarray, weights: np.ndarray, proportion: float) -> float:
    values, effective_weights = _positive_weight_observations(data, weights)
    if values.size == 0:
        return float("nan")
    if proportion < 0.0 or proportion >= 0.5:
        return float("nan")
    lower = _weighted_quantile(values, effective_weights, proportion)
    upper = _weighted_quantile(values, effective_weights, 1.0 - proportion)
    clipped = np.clip(values, lower, upper)
    return _weighted_mean(clipped, effective_weights)


def _weighted_mad(data: np.ndarray, weights: np.ndarray, *, center: float) -> float:
    values, effective_weights = _positive_weight_observations(data, weights)
    if values.size == 0:
        return float("nan")
    return _weighted_quantile(np.abs(values - center), effective_weights, 0.5)


def _weighted_aad(data: np.ndarray, weights: np.ndarray, mean_value: float) -> float:
    values, effective_weights = _positive_weight_observations(data, weights)
    if values.size == 0:
        return float("nan")
    return _weighted_mean(np.abs(values - mean_value), effective_weights)


def _weighted_winsorized_variance(
    data: np.ndarray,
    weights: np.ndarray,
    proportion: float,
) -> float:
    values, effective_weights = _positive_weight_observations(data, weights)
    if values.size == 0:
        return float("nan")
    if proportion < 0.0 or proportion >= 0.5:
        return float("nan")
    lower = _weighted_quantile(values, effective_weights, proportion)
    upper = _weighted_quantile(values, effective_weights, 1.0 - proportion)
    clipped = np.clip(values, lower, upper)
    clipped_mean = _weighted_mean(clipped, effective_weights)
    return _weighted_sample_variance(clipped, effective_weights, clipped_mean)


def _weighted_biweight_midvariance(
    data: np.ndarray,
    weights: np.ndarray,
    median_value: float,
    mad_value: float,
) -> float:
    values, effective_weights = _positive_weight_observations(data, weights)
    if values.size == 0:
        return float("nan")
    if mad_value <= 1e-300:
        return 0.0
    c = 9.0
    u = (values - median_value) / (c * mad_value)
    mask = np.abs(u) < 1.0
    if not np.any(mask):
        return 0.0
    filtered = values[mask] - median_value
    filtered_weights = effective_weights[mask]
    u = u[mask]
    one_minus_u2 = 1.0 - u * u
    numerator = float(
        np.dot(filtered_weights, filtered * filtered * (one_minus_u2 ** 4))
    )
    denominator = float(
        np.dot(filtered_weights, one_minus_u2 * (1.0 - 5.0 * u * u))
    )
    if abs(denominator) <= 1e-300:
        return 0.0
    return float(np.sum(filtered_weights) * numerator / (denominator * denominator))


def _weighted_huber_location_scale(
    data: np.ndarray,
    weights: np.ndarray,
    tuning_constant: float = 1.345,
) -> Tuple[float, float]:
    values, effective_weights = _positive_weight_observations(data, weights)
    if values.size == 0:
        return float("nan"), float("nan")
    location = _weighted_quantile(values, effective_weights, 0.5)
    scale = 1.4826 * _weighted_mad(values, effective_weights, center=location)
    if scale <= 1e-300:
        return location, 0.0
    for _ in range(100):
        residual = (values - location) / scale
        abs_residual = np.abs(residual)
        huber_weights = np.ones_like(values)
        mask = abs_residual > tuning_constant
        huber_weights[mask] = tuning_constant / abs_residual[mask]
        combined_weights = effective_weights * huber_weights
        weight_sum = float(np.sum(combined_weights))
        if weight_sum <= 1e-300:
            break
        next_location = float(np.dot(combined_weights, values) / weight_sum)
        diff = values - next_location
        clipped = np.clip(diff / scale, -tuning_constant, tuning_constant)
        next_scale = float(
            np.sqrt(_weighted_mean((scale * clipped) ** 2, effective_weights))
        )
        if (
            abs(next_location - location) < 1e-10
            and abs(next_scale - scale) < 1e-10
        ):
            location = next_location
            scale = max(next_scale, 0.0)
            break
        location = next_location
        scale = max(next_scale, 1e-12)
    return location, scale


def _weighted_distribution_surrogate(data: np.ndarray, weights: np.ndarray) -> np.ndarray:
    values, effective_weights = _positive_weight_observations(data, weights)
    if values.size == 0:
        return np.asarray([], dtype=np.float64)
    sorter = np.argsort(values)
    values = np.asarray(values[sorter], dtype=np.float64)
    effective_weights = np.asarray(effective_weights[sorter], dtype=np.float64)
    if values.size == 1:
        return values.copy()
    if np.allclose(effective_weights, effective_weights[0], rtol=1e-12, atol=1e-12):
        return values.copy()

    effective_sample_size = _weighted_effective_count(effective_weights)
    target_count = int(np.clip(np.rint(effective_sample_size), 1.0, float(values.size)))
    if target_count <= 1:
        return np.asarray([_weighted_quantile(values, effective_weights, 0.5)], dtype=np.float64)

    cumulative = np.cumsum(effective_weights) - 0.5 * effective_weights
    left = float(cumulative[0])
    right = float(cumulative[-1])
    if right - left <= 1e-300:
        return np.full(target_count, values[-1], dtype=np.float64)
    normalized_knots = (cumulative - left) / (right - left)
    probabilities = (np.arange(target_count, dtype=np.float64) + 0.5) / target_count
    return np.asarray(
        np.interp(
            probabilities,
            normalized_knots,
            values,
            left=float(values[0]),
            right=float(values[-1]),
        ),
        dtype=np.float64,
    )


def _median(data: np.ndarray) -> float:
    if data.size == 0:
        return float("nan")
    return float(np.median(data))


def _stability_translation_offset(data: np.ndarray) -> float:
    if data.size == 0:
        return _STABILITY_TRANSLATION_OFFSET_FLOOR
    magnitude = float(max(np.max(np.abs(data)), 1.0))
    if data.size > 1:
        spread = float(max(np.std(data, ddof=1), 1.0))
    else:
        spread = float(max(abs(float(data[0])), 1.0))
    return float(
        min(
            max(max(magnitude, spread) * 1.0e8, _STABILITY_TRANSLATION_OFFSET_FLOOR),
            _STABILITY_TRANSLATION_OFFSET_MAX,
        )
    )


def _measure_result_package_throughput(
    sample: np.ndarray,
    *,
    weights: Optional[np.ndarray] = None,
    outlier_method: str = "iqr",
    warmup_runs: int = 1,
    measured_runs: int = 3,
) -> float:
    safe_sample = np.asarray(sample, dtype=np.float64).reshape(-1)
    if safe_sample.size == 0:
        return 0.0
    safe_weights: Optional[np.ndarray]
    if weights is None:
        safe_weights = None
    else:
        safe_weights = np.asarray(weights, dtype=np.float64).reshape(-1)
        if safe_weights.size != safe_sample.size:
            raise ValueError("weights must have the same flattened length as the sample")
    for _ in range(max(warmup_runs, 0)):
        hala_stats_result_object_package(
            safe_sample,
            weights=safe_weights,
            outlier_method=outlier_method,
        )
    best_rate = 0.0
    for _ in range(max(measured_runs, 1)):
        start = perf_counter()
        hala_stats_result_object_package(
            safe_sample,
            weights=safe_weights,
            outlier_method=outlier_method,
        )
        elapsed = max(perf_counter() - start, 1e-9)
        best_rate = max(best_rate, float(safe_sample.size / elapsed))
    return best_rate


def _subsample_pairwise(data: np.ndarray) -> np.ndarray:
    if not _requires_pairwise_subsample(int(data.size)):
        return np.asarray(data, dtype=np.float64)
    positions = np.linspace(
        0,
        data.size - 1,
        _pairwise_subsample_count(int(data.size)),
        dtype=np.int64,
    )
    return np.asarray(data[positions], dtype=np.float64)


def _pair_count(n: int, *, include_diagonal: bool) -> int:
    if include_diagonal:
        return (n * (n + 1)) // 2
    return (n * (n - 1)) // 2


def _requires_pairwise_subsample(sample_count: int) -> bool:
    if sample_count > _PAIRWISE_EXACT_LIMIT:
        return True
    pairwise_bytes = _pair_count(sample_count, include_diagonal=True) * np.dtype(np.float64).itemsize
    return pairwise_bytes > _PAIRWISE_MAX_BUFFER_BYTES


def _pairwise_subsample_count(sample_count: int) -> int:
    return min(sample_count, _PAIRWISE_SUBSAMPLE_LIMIT)


def _order_statistic_probability(rank: int, total_count: int) -> float:
    if total_count <= 1:
        return 0.0
    clamped_rank = min(max(int(rank), 1), int(total_count))
    return float((clamped_rank - 1) / (total_count - 1))


def _weighted_pairwise_analysis_view(
    data: np.ndarray,
    weights: np.ndarray,
) -> Tuple[np.ndarray, np.ndarray]:
    values, effective_weights = _positive_weight_observations(data, weights)
    if values.size == 0:
        return values, effective_weights
    if not _requires_pairwise_subsample(int(values.size)):
        return values, effective_weights
    surrogate = _weighted_distribution_surrogate(values, effective_weights)
    return surrogate, np.ones_like(surrogate, dtype=np.float64)


def _pairwise_abs_differences(data: np.ndarray) -> np.ndarray:
    n = int(data.size)
    pair_count = _pair_count(n, include_diagonal=False)
    diffs = np.empty(pair_count, dtype=np.float64)
    offset = 0
    for index, value in enumerate(data):
        tail = data[index + 1 :]
        count = int(tail.size)
        if count == 0:
            continue
        diffs[offset : offset + count] = np.abs(tail - value)
        offset += count
    return diffs


def _weighted_pairwise_abs_differences(
    data: np.ndarray,
    weights: np.ndarray,
) -> Tuple[np.ndarray, np.ndarray]:
    n = int(data.size)
    pair_count = _pair_count(n, include_diagonal=False)
    diffs = np.empty(pair_count, dtype=np.float64)
    pair_weights = np.empty(pair_count, dtype=np.float64)
    offset = 0
    for index, value in enumerate(data):
        tail = data[index + 1 :]
        tail_weights = weights[index + 1 :]
        count = int(tail.size)
        if count == 0:
            continue
        diffs[offset : offset + count] = np.abs(tail - value)
        pair_weights[offset : offset + count] = weights[index] * tail_weights
        offset += count
    return diffs, pair_weights


def _pairwise_half_averages(data: np.ndarray) -> np.ndarray:
    n = int(data.size)
    pair_count = _pair_count(n, include_diagonal=True)
    averages = np.empty(pair_count, dtype=np.float64)
    offset = 0
    for index, value in enumerate(data):
        tail = data[index:]
        count = int(tail.size)
        averages[offset : offset + count] = 0.5 * (value + tail)
        offset += count
    return averages


def _weighted_pairwise_half_averages(
    data: np.ndarray,
    weights: np.ndarray,
) -> Tuple[np.ndarray, np.ndarray]:
    n = int(data.size)
    pair_count = _pair_count(n, include_diagonal=True)
    averages = np.empty(pair_count, dtype=np.float64)
    pair_weights = np.empty(pair_count, dtype=np.float64)
    offset = 0
    for index, value in enumerate(data):
        tail = data[index:]
        tail_weights = weights[index:]
        count = int(tail.size)
        averages[offset : offset + count] = 0.5 * (value + tail)
        pair_weights[offset : offset + count] = weights[index] * tail_weights
        offset += count
    return averages, pair_weights


def _qn_scale(data: np.ndarray) -> float:
    data = _subsample_pairwise(data)
    n = data.size
    if n < 2:
        return float("nan")
    h = n // 2 + 1
    k = h * (h - 1) // 2
    diffs = _pairwise_abs_differences(data)
    if diffs.size == 0:
        return 0.0
    index = min(max(k - 1, 0), diffs.size - 1)
    value = float(np.partition(diffs, index)[index]) * 2.2219
    if n <= 9:
        cn_small = (0.0, 0.0, 0.0, 0.743, 1.851, 0.954, 1.351, 0.993, 1.198, 1.005)
        correction = cn_small[n] if n < len(cn_small) else 1.0
        if correction <= 0.0:
            correction = 1.0
    elif n % 2 == 1:
        correction = 1.0
    else:
        correction = 1.0 / (1.0 - 0.76 / n + 0.28 / (n * n))
    return value * correction


def _weighted_qn_scale(data: np.ndarray, weights: np.ndarray) -> float:
    values, effective_weights = _weighted_pairwise_analysis_view(data, weights)
    n = values.size
    if n < 2:
        return float("nan")
    h = n // 2 + 1
    k = h * (h - 1) // 2
    diffs, pair_weights = _weighted_pairwise_abs_differences(values, effective_weights)
    if diffs.size == 0:
        return 0.0
    probability = _order_statistic_probability(k, int(diffs.size))
    value = _weighted_quantile(diffs, pair_weights, probability) * 2.2219
    if n <= 9:
        cn_small = (0.0, 0.0, 0.0, 0.743, 1.851, 0.954, 1.351, 0.993, 1.198, 1.005)
        correction = cn_small[n] if n < len(cn_small) else 1.0
        if correction <= 0.0:
            correction = 1.0
    elif n % 2 == 1:
        correction = 1.0
    else:
        correction = 1.0 / (1.0 - 0.76 / n + 0.28 / (n * n))
    return value * correction


def _sn_scale(data: np.ndarray) -> float:
    data = _subsample_pairwise(data)
    n = data.size
    if n < 2:
        return float("nan")
    medians = np.empty(n, dtype=np.float64)
    for i in range(n):
        medians[i] = np.median(np.abs(data - data[i]))
    value = 1.1926 * float(np.median(medians))
    if 2 <= n <= 9:
        cn_small = (0.0, 0.743, 1.851, 0.954, 1.351, 0.993, 1.198, 1.005, 0.994)
        correction = cn_small[n - 2]
    elif n % 2 == 1:
        correction = 1.0
    else:
        correction = 1.0 / (1.0 - 0.76 / n + 0.28 / (n * n))
    return value * correction


def _weighted_sn_scale(data: np.ndarray, weights: np.ndarray) -> float:
    values, effective_weights = _weighted_pairwise_analysis_view(data, weights)
    n = values.size
    if n < 2:
        return float("nan")
    medians = np.empty(n, dtype=np.float64)
    for index, value in enumerate(values):
        medians[index] = _weighted_quantile(
            np.abs(values - value),
            effective_weights,
            0.5,
        )
    value = 1.1926 * _weighted_quantile(medians, effective_weights, 0.5)
    if 2 <= n <= 9:
        cn_small = (0.0, 0.743, 1.851, 0.954, 1.351, 0.993, 1.198, 1.005, 0.994)
        correction = cn_small[n - 2]
    elif n % 2 == 1:
        correction = 1.0
    else:
        correction = 1.0 / (1.0 - 0.76 / n + 0.28 / (n * n))
    return value * correction


def _biweight_midvariance(data: np.ndarray, median_value: float, mad_value: float) -> float:
    if data.size == 0:
        return float("nan")
    if mad_value <= 1e-300:
        return 0.0
    c = 9.0
    u = (data - median_value) / (c * mad_value)
    mask = np.abs(u) < 1.0
    if not np.any(mask):
        return 0.0
    filtered = data[mask] - median_value
    u = u[mask]
    one_minus_u2 = 1.0 - u * u
    numerator = np.sum(filtered * filtered * (one_minus_u2 ** 4))
    denominator = np.sum(one_minus_u2 * (1.0 - 5.0 * u * u))
    if np.abs(denominator) <= 1e-300:
        return 0.0
    return float(data.size * numerator / (denominator * denominator))


def _huber_location_scale(data: np.ndarray, tuning_constant: float = 1.345) -> Tuple[float, float]:
    if data.size == 0:
        return float("nan"), float("nan")
    location = _median(data)
    scale = 1.4826 * _raw_mad(data, center=location)
    if scale <= 1e-300:
        return location, 0.0
    for _ in range(100):
        residual = (data - location) / scale
        abs_residual = np.abs(residual)
        weights = np.ones_like(data)
        mask = abs_residual > tuning_constant
        weights[mask] = tuning_constant / abs_residual[mask]
        weight_sum = float(np.sum(weights))
        if weight_sum <= 1e-300:
            break
        next_location = float(np.dot(weights, data) / weight_sum)
        diff = data - next_location
        clipped = np.clip(diff / scale, -tuning_constant, tuning_constant)
        next_scale = float(np.sqrt(np.mean((scale * clipped) ** 2)))
        if np.abs(next_location - location) < 1e-10 and np.abs(next_scale - scale) < 1e-10:
            location = next_location
            scale = max(next_scale, 0.0)
            break
        location = next_location
        scale = max(next_scale, 1e-12)
    return location, scale


def _hodges_lehmann(data: np.ndarray) -> float:
    data = _subsample_pairwise(data)
    if data.size == 0:
        return float("nan")
    averages = _pairwise_half_averages(data)
    return float(np.median(averages))


def _weighted_hodges_lehmann(data: np.ndarray, weights: np.ndarray) -> float:
    values, effective_weights = _weighted_pairwise_analysis_view(data, weights)
    if values.size == 0:
        return float("nan")
    averages, pair_weights = _weighted_pairwise_half_averages(values, effective_weights)
    return _weighted_quantile(averages, pair_weights, 0.5)


def _tau_scale(data: np.ndarray) -> float:
    data = _subsample_pairwise(data)
    if data.size == 0:
        return float("nan")
    median_value = _median(data)
    raw_mad = _raw_mad(data, center=median_value)
    s0 = 1.4826 * raw_mad
    if s0 <= 1e-300:
        return 0.0
    c1 = 4.5
    c2 = 3.0
    t = (data - median_value) / (c1 * s0)
    mask = np.abs(t) < 1.0
    if np.any(mask):
        w1 = (1.0 - t[mask] * t[mask]) ** 2
        location = float(np.dot(w1, data[mask]) / np.sum(w1))
    else:
        location = median_value
    u = (data - location) / s0
    rho = np.minimum(u * u, c2 * c2)
    tau2 = (s0 * s0 / data.size) * float(np.sum(rho))
    return float(np.sqrt(tau2))


def _weighted_tau_scale(data: np.ndarray, weights: np.ndarray) -> float:
    values, effective_weights = _weighted_pairwise_analysis_view(data, weights)
    if values.size == 0:
        return float("nan")
    median_value = _weighted_quantile(values, effective_weights, 0.5)
    raw_mad = _weighted_mad(values, effective_weights, center=median_value)
    s0 = 1.4826 * raw_mad
    if s0 <= 1e-300:
        return 0.0
    c1 = 4.5
    c2 = 3.0
    t = (values - median_value) / (c1 * s0)
    mask = np.abs(t) < 1.0
    if np.any(mask):
        w1 = (1.0 - t[mask] * t[mask]) ** 2
        location = _weighted_mean(values[mask], effective_weights[mask] * w1)
    else:
        location = median_value
    u = (values - location) / s0
    rho = np.minimum(u * u, c2 * c2)
    tau2 = (s0 * s0) * _weighted_mean(rho, effective_weights)
    return float(np.sqrt(tau2))


def _jarque_bera(data: np.ndarray) -> Tuple[float, float]:
    n = data.size
    if n < 3:
        return float("nan"), float("nan")
    mean_value = float(np.mean(data))
    skew = _moment_skewness(data, mean_value)
    kurt = _moment_kurtosis(data, mean_value)
    statistic = (n / 6.0) * (skew * skew + (kurt * kurt) / 4.0)
    pvalue = 1.0 - float(_chi2.cdf(statistic, 2))
    return float(statistic), float(np.clip(pvalue, 0.0, 1.0))


def _anderson_darling_pvalue(statistic: float) -> float:
    if not np.isfinite(statistic):
        return float("nan")
    if statistic >= 0.6:
        pvalue = np.exp(1.2937 - 5.709 * statistic + 0.0186 * statistic * statistic)
    elif statistic >= 0.34:
        pvalue = np.exp(0.9177 - 4.279 * statistic - 1.38 * statistic * statistic)
    elif statistic >= 0.2:
        pvalue = 1.0 - np.exp(-8.318 + 42.796 * statistic - 59.938 * statistic * statistic)
    else:
        pvalue = 1.0 - np.exp(-13.436 + 101.14 * statistic - 223.73 * statistic * statistic)
    return float(np.clip(pvalue, 0.0, 1.0))


def _anderson_darling_normal(data: np.ndarray) -> Tuple[float, float]:
    n = data.size
    if n < 8:
        return float("nan"), float("nan")
    mean_value = float(np.mean(data))
    sd = float(np.std(data, ddof=1))
    if sd <= 1e-300:
        return 0.0, 1.0
    z = np.sort((data - mean_value) / sd)
    cdf_values = np.clip(_norm.cdf(z), 1e-15, 1.0 - 1e-15)
    reversed_cdf = np.clip(_norm.cdf(z[::-1]), 1e-15, 1.0 - 1e-15)
    coefficients = 2.0 * np.arange(1, n + 1, dtype=np.float64) - 1.0
    statistic = -n - float(np.sum(coefficients * (np.log(cdf_values) + np.log(1.0 - reversed_cdf))) / n)
    statistic *= 1.0 + 0.75 / n + 2.25 / (n * n)
    return float(statistic), _anderson_darling_pvalue(float(statistic))


def _shapiro_wilk(data: np.ndarray) -> Tuple[float, float]:
    n = min(int(data.size), 5000)
    if n < 3:
        return float("nan"), float("nan")
    ordered = np.sort(np.asarray(data[:n], dtype=np.float64))
    mean_value = float(np.mean(ordered))
    ss = float(np.sum((ordered - mean_value) ** 2))
    if ss <= 1e-300:
        return 1.0, 1.0
    probabilities = (np.arange(1, n + 1, dtype=np.float64) - 0.375) / (n + 0.25)
    m = np.asarray(_norm.ppf(probabilities), dtype=np.float64)
    norm = float(np.sqrt(np.sum(m * m)))
    if norm <= 1e-300:
        return 1.0, 1.0
    a = m / norm
    ax_sum = float(np.dot(a, ordered))
    statistic = float(np.clip((ax_sum * ax_sum) / ss, 0.0, 1.0))
    log_n = float(np.log(n))
    if n <= 11:
        nn = float(n)
        mu = -1.2725 + 1.0521 * nn - 0.26763 * nn * nn + 0.02250 * nn * nn * nn
        sigma = float(np.exp(0.5440 - 0.39978 * nn + 0.025054 * nn * nn))
        y = -float(np.log(max(1.0 - statistic, 1e-15)))
    else:
        mu = -1.5861 - 0.31082 * log_n - 0.083751 * log_n * log_n + 0.0038915 * log_n * log_n * log_n
        sigma = float(np.exp(-0.4803 - 0.082676 * log_n + 0.0030302 * log_n * log_n))
        y = float(np.log(max(1.0 - statistic, 1e-15)))
    if sigma <= 1e-300:
        return statistic, 1.0
    z = (y - mu) / sigma
    pvalue = 1.0 - float(_norm.cdf(z))
    return statistic, float(np.clip(pvalue, 0.0, 1.0))


def _lilliefors(data: np.ndarray) -> Tuple[float, float]:
    n = data.size
    if n < 4:
        return float("nan"), float("nan")
    mean_value = float(np.mean(data))
    sd = float(np.std(data, ddof=1))
    if sd <= 1e-300:
        return 0.0, 1.0
    z = np.sort((data - mean_value) / sd)
    empirical = np.arange(1, n + 1, dtype=np.float64) / n
    empirical_prev = np.arange(0, n, dtype=np.float64) / n
    normal_cdf = np.asarray(_norm.cdf(z), dtype=np.float64)
    statistic = float(np.max(np.maximum(np.abs(empirical - normal_cdf), np.abs(empirical_prev - normal_cdf))))
    scaled = statistic * np.sqrt(n)
    if scaled > 2.5:
        return statistic, 0.0
    pvalue = np.exp(
        -7.01256 * statistic * statistic * (n + 2.78019)
        + 2.99587 * statistic * np.sqrt(n + 2.78019)
        - 0.122119
        + 0.974598 / np.sqrt(n)
        + 1.67997 / n
    )
    return statistic, float(np.clip(pvalue, 0.0, 1.0))


def _ks_pvalue_from_statistic(statistic: float, sample_count: int) -> float:
    if sample_count <= 0 or not np.isfinite(statistic):
        return float("nan")
    sqrt_n = float(np.sqrt(sample_count))
    lam = (sqrt_n + 0.12 + 0.11 / max(sqrt_n, 1.0)) * statistic
    if lam < 0.27:
        pvalue = 1.0
    elif lam < 1.0:
        q = np.exp(-1.233701 / (lam * lam))
        pvalue = 1.0 - 2.506628 / lam * (q - q ** 9 + q ** 25)
    else:
        q = np.exp(-2.0 * lam * lam)
        pvalue = 2.0 * (q - q ** 4 + q ** 9)
    return float(np.clip(pvalue, 0.0, 1.0))


def _ks_normal_with_estimated_parameters(data: np.ndarray) -> Tuple[float, float]:
    n = data.size
    if n == 0:
        return float("nan"), float("nan")
    mean_value = float(np.mean(data))
    sd = float(np.std(data, ddof=1)) if n > 1 else 0.0
    if sd <= 1e-300:
        return 0.0, 1.0
    ordered = np.sort(data)
    empirical = np.arange(1, n + 1, dtype=np.float64) / n
    empirical_prev = np.arange(0, n, dtype=np.float64) / n
    theoretical = np.asarray(_norm.cdf(ordered, loc=mean_value, scale=sd), dtype=np.float64)
    d_plus = np.max(empirical - theoretical)
    d_minus = np.max(theoretical - empirical_prev)
    statistic = float(max(d_plus, d_minus))
    return statistic, _ks_pvalue_from_statistic(statistic, int(n))


@dataclass(frozen=True)
class StatisticalSummaryObject:
    packet_id: str
    semantic_version: str
    workflow_stage: str
    sample_count: int
    effective_count: int
    missing_count: int
    nonfinite_count: int
    weighted: bool
    weight_sum: Optional[float]
    mean: float
    variance: float
    std_dev: float
    std_err: float
    minimum: float
    maximum: float
    data_range: float
    median: float
    q1: float
    q3: float
    iqr: float
    skewness: float
    kurtosis: float
    cv: float
    geometric_mean: float
    harmonic_mean: float
    trimmed_mean_05: float
    winsorized_mean_05: float
    mad: float
    aad: float
    percentiles: Mapping[str, float]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG
    asset_path: str = "stats_result_object_package/statistical_summary_object"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("statistical_summary_object", self, asset_path=self.asset_path)

    def to_legacy_dict(
        self,
        percentiles: Optional[Sequence[float]] = None,
        *,
        include_diagnostics: bool = False,
    ) -> Dict[str, Any]:
        requested = _normalize_percentiles(percentiles)
        result = {
            "count": self.effective_count,
            "sample_count": self.sample_count,
            "missing_count": self.missing_count,
            "nonfinite_count": self.nonfinite_count,
            "mean": self.mean,
            "std": self.std_dev,
            "variance": self.variance,
            "min": self.minimum,
            "max": self.maximum,
            "median": self.median,
            "q1": self.q1,
            "q3": self.q3,
            "iqr": self.iqr,
        }
        for percentile in requested:
            label = _label_percentile(percentile)
            value = self.percentiles.get(label)
            if value is None:
                continue
            result[label] = value
        if include_diagnostics:
            result["diagnostics"] = [record.to_dict() for record in self.diagnostics]
        return result


@dataclass(frozen=True)
class RobustMetricsTable:
    packet_id: str
    semantic_version: str
    workflow_stage: str
    sample_count: int
    effective_count: int
    median: float
    mad: float
    normalized_mad: float
    biweight_midvariance: float
    qn_scale: float
    sn_scale: float
    huber_location: float
    huber_scale: float
    trimmed_mean_10: float
    trimmed_mean_20: float
    winsorized_variance_20: float
    hodges_lehmann: float
    tau_scale: float
    iqr: float
    tukey_lower_fence: float
    tukey_upper_fence: float
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG
    asset_path: str = "stats_result_object_package/robust_metrics_table"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("robust_metrics_table", self, asset_path=self.asset_path)


@dataclass(frozen=True)
class DistributionCompareCard:
    packet_id: str
    semantic_version: str
    workflow_stage: str
    sample_count: int
    effective_count: int
    reference_distribution: str
    ks_statistic: float
    ks_pvalue: float
    shapiro_wilk_statistic: float
    shapiro_wilk_pvalue: float
    anderson_darling_statistic: float
    anderson_darling_pvalue: float
    jarque_bera_statistic: float
    jarque_bera_pvalue: float
    lilliefors_statistic: float
    lilliefors_pvalue: float
    normality_consensus_05: bool
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG
    asset_path: str = "stats_result_object_package/distribution_compare_card"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("distribution_compare_card", self, asset_path=self.asset_path)


@dataclass(frozen=True)
class OutlierSample:
    index: int
    value: float
    score: float
    side: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class OutlierSampleRecord:
    packet_id: str
    semantic_version: str
    workflow_stage: str
    sample_count: int
    effective_count: int
    method: str
    threshold_lower: float
    threshold_upper: float
    outlier_count: int
    outlier_fraction: float
    samples: Tuple[OutlierSample, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG
    asset_path: str = "stats_result_object_package/outlier_sample_record"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("outlier_sample_record", self, asset_path=self.asset_path)


@dataclass(frozen=True)
class StatsEstimationTestCachePackage:
    packet_id: str
    semantic_version: str
    workflow_stage: str
    quantiles: Mapping[str, float]
    robust_location: float
    robust_scale: float
    normality_consensus_05: bool
    primary_test_statistics: Mapping[str, float]
    primary_test_pvalues: Mapping[str, float]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG
    asset_path: str = "estimation_and_test_cache_package"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("stats_estimation_test_cache_package", self, asset_path=self.asset_path)


@dataclass(frozen=True)
class StatsResultObjectPackage:
    packet_id: str
    semantic_version: str
    workflow_stage: str
    topic: str
    summary: StatisticalSummaryObject
    robust_metrics: RobustMetricsTable
    distribution_compare: DistributionCompareCard
    outlier_record: OutlierSampleRecord
    cache_package: StatsEstimationTestCachePackage
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG
    asset_path: str = "stats_result_object_package"
    workspace_targets: Tuple[str, ...] = _STATS_INTEGRATION_TARGETS

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("stats_result_object_package", self, asset_path=self.asset_path)


@dataclass(frozen=True)
class StatsResultInterpretation:
    packet_id: str
    semantic_version: str
    workflow_stage: str
    topic: str
    weighted: bool
    location_method: str
    scale_method: str
    normality_status: str
    outlier_status: str
    center_value: float
    spread_value: float
    anomaly_fraction: float
    summary_text: str
    workflow_hints: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG
    asset_path: str = "stats_result_object_package/result_interpretation"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("stats_result_interpretation", self, asset_path=self.asset_path)


@dataclass(frozen=True)
class StatsPublicSamplePackage:
    packet_id: str
    semantic_version: str
    workflow_stage: str
    sample_id: str
    title: str
    workflow_role: str
    description: str
    values: Tuple[float, ...]
    result_package: StatsResultObjectPackage
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("stats_public_sample_package", self)


@dataclass(frozen=True)
class StatsInternalSamplePackage:
    packet_id: str
    semantic_version: str
    workflow_stage: str
    sample_id: str
    title: str
    workflow_role: str
    description: str
    public: bool
    expected_tags: Tuple[str, ...]
    workflow_lanes: Tuple[str, ...]
    outlier_method: str
    values: Tuple[float, ...]
    result_package: StatsResultObjectPackage
    diagnostics: Tuple[DiagnosticRecord, ...]
    weights: Tuple[float, ...] = ()
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        payload = _dataclass_to_dict(self)
        if len(self.weights) == 0:
            payload.pop("weights", None)
        return payload

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("stats_internal_sample_package", self)


@dataclass(frozen=True)
class StatsAcceptanceThresholds:
    packet_id: str = HALA_STATS_ACCEPTANCE_PACKET
    semantic_version: str = HALA_STATS_OBJECT_SEMANTIC_VERSION
    workflow_stage: str = HALA_STATS_WORKFLOW_STAGE
    functionality_minimum: float = 1.0
    numerical_stability_maximum_drift: float = 1e-6
    performance_minimum_observations_per_second: float = 2000.0
    required_formal_objects: int = 4
    required_workflows: int = 3
    required_asset_routes: int = 3
    required_stage_deliverable_categories: int = len(_STATS_REQUIRED_DELIVERABLE_CATEGORIES)
    required_shared_reuse_points: int = 4
    required_backflow_targets: int = 4

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class StatsAcceptanceReport:
    packet_id: str
    semantic_version: str
    workflow_stage: str
    functionality_score: float
    numerical_stability_drift: float
    performance_observations_per_second: float
    functionality_pass: bool
    numerical_stability_pass: bool
    performance_pass: bool
    sample_ids: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG
    asset_path: str = "acceptance_reports/stats_foundation_freeze_regression"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("stats_acceptance_report", self, asset_path=self.asset_path)


@dataclass(frozen=True)
class StatsFormalObject:
    object_id: str
    display_name: str
    asset_path: str
    commitment: StatsCommitmentLevel
    required_by_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class StatsWorkflowContract:
    workflow_id: str
    display_name: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    commitment: StatsCommitmentLevel

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class StatsAcceptanceGate:
    gate_id: str
    dimension: StatsGateDimension
    metric_id: str
    comparator: str
    threshold: float
    unit: str
    evidence_assets: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class StatsAcceptanceCase:
    case_id: str
    stage: StatsStage
    title: str
    workflow_role: str
    scenario: str
    values: Tuple[float, ...]
    weights: Tuple[float, ...]
    outlier_method: str
    expected_tags: Tuple[str, ...]
    workflow_lanes: Tuple[str, ...]
    thresholds: Mapping[str, float]
    public: bool
    asset_path: str
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class StatsAcceptanceSuite:
    suite_id: str
    stage: StatsStage
    thresholds: StatsAcceptanceThresholds
    gates: Tuple[StatsAcceptanceGate, ...]
    cases: Tuple[StatsAcceptanceCase, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class StatsTemplateAsset:
    template_id: str
    scenario: str
    workflow_id: str
    asset_path: str
    commitment: StatsCommitmentLevel
    reference_profile: str

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class StatsStageDeliverable:
    deliverable_id: str
    category: str
    asset_path: str
    stage: StatsStage
    commitment: StatsCommitmentLevel
    primary_audience: Tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class StatsBridgePlan:
    bridge_id: str
    external_system: str
    scope: str
    replacement_plan: str
    exit_condition: str
    target_stage: StatsStage

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class StatsSharedFoundationReusePoint:
    reuse_id: str
    foundation_owner: str
    foundation_asset: str
    reuse_kind: str
    purpose: str
    required_objects: Tuple[str, ...]
    workflow_lanes: Tuple[str, ...]
    diagnostic_tags: Tuple[str, ...]
    writeback_target: str
    commitment: StatsCommitmentLevel
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class StatsCapabilityCommitment:
    capability_id: str
    current_commitment: StatsCommitmentLevel
    target_commitment: StatsCommitmentLevel
    current_stage: StatsStage
    promotion_stage: Optional[StatsStage]
    purpose: str
    direct_workflows: Tuple[str, ...]
    integration_targets: Tuple[str, ...]
    shared_foundation_dependencies: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    promotion_rule: str
    exit_condition: str
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class StatsFoundationPacket:
    packet: str
    stage: StatsStage
    semantic_version: str
    version_tag: str
    public_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    capability_commitments: Tuple[StatsCapabilityCommitment, ...]
    integration_targets: Tuple[str, ...]
    runtime_alignment: Tuple[str, ...]
    reference_profiles: Tuple[str, ...]
    formal_objects: Tuple[StatsFormalObject, ...]
    workflows: Tuple[StatsWorkflowContract, ...]
    acceptance_suite: StatsAcceptanceSuite
    template_assets: Tuple[StatsTemplateAsset, ...]
    stage_deliverables: Tuple[StatsStageDeliverable, ...]
    bridge_plans: Tuple[StatsBridgePlan, ...]
    public_samples: Tuple[StatsPublicSamplePackage, ...]
    shared_foundation_alignment: Mapping[str, str]
    shared_foundation_reuse_points: Tuple[StatsSharedFoundationReusePoint, ...]
    foundation_backflow_targets: Tuple[str, ...]
    hardware_evaluation_lanes: Tuple[str, ...]
    external_bridge_policy: Mapping[str, str]
    workspace_entry_id: str
    workspace_entry_asset_path: str
    asset_paths: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    formal_object_packet: str = HALA_STATS_FORMAL_OBJECT_PACKET
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("stats_foundation_packet", self, asset_path="assets/stats_foundation_freeze.json")


@dataclass(frozen=True)
class StatsFoundationStageChecklist:
    checklist_id: str
    packet_id: str
    foundation_packet: str
    topic: str
    workflow_stage: str
    semantic_version: str
    version_tag: str
    public_mainline_capabilities: Tuple[str, ...]
    internal_validation_capabilities: Tuple[str, ...]
    promotion_schedule: Mapping[str, Optional[str]]
    workflow_closure: Tuple[StatsWorkflowContract, ...]
    relationship_register: Mapping[str, str]
    runtime_alignment: Tuple[str, ...]
    shared_foundation_alignment: Mapping[str, str]
    required_deliverable_categories: Tuple[str, ...]
    deliverable_category_assets: Mapping[str, Tuple[str, ...]]
    bridge_routes: Tuple[StatsBridgePlan, ...]
    foundation_backflow_targets: Tuple[str, ...]
    public_asset_inventory: Mapping[str, str]
    internal_validation_asset_inventory: Mapping[str, str]
    integration_targets: Tuple[str, ...]
    acceptance_dimensions: Tuple[str, ...]
    asset_path: str = HALA_STATS_STAGE_CHECKLIST_ASSET_PATH
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("stats_foundation_stage_checklist", self, asset_path=self.asset_path)


@dataclass(frozen=True)
class StatsWorkspaceEntry:
    entry_id: str
    foundation_packet: StatsFoundationPacket
    public_samples: Tuple[StatsPublicSamplePackage, ...]
    acceptance_report: StatsAcceptanceReport
    result_package: Mapping[str, str]
    integration_targets: Tuple[str, ...]
    asset_inventory: Mapping[str, str]
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG
    asset_path: str = "desktop_shell.workspace/stats_descriptive_robust_workspace_entry"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("stats_workspace_entry", self, asset_path=self.asset_path)


@dataclass(frozen=True)
class StatsWorkflowEntry:
    packet_id: str
    semantic_version: str
    workflow_stage: str
    workflow_id: str
    display_name: str
    commitment: StatsCommitmentLevel
    relationship_note: str
    required_objects: Tuple[str, ...]
    outputs: Tuple[str, ...]
    template_assets: Tuple[str, ...]
    sample_case_assets: Tuple[str, ...]
    sample_package_assets: Tuple[str, ...]
    output_assets: Mapping[str, str]
    integration_targets: Tuple[str, ...]
    result_package: StatsResultObjectPackage
    diagnostics: Tuple[DiagnosticRecord, ...]
    schema_version: int = HALA_STATS_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_STATS_OBJECT_VERSION_TAG
    asset_path: str = "workspace_entry/stats_descriptive_robust_workflow_entry"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("stats_workflow_entry", self, asset_path=self.asset_path)


@dataclass(frozen=True)
class _PreparedVector:
    raw: np.ndarray
    clean: np.ndarray
    clean_indices: np.ndarray
    sample_count: int
    effective_count: int
    missing_count: int
    nonfinite_count: int
    diagnostics: Tuple[DiagnosticRecord, ...]


def _prepare_vector(value: Any, *, name: str) -> _PreparedVector:
    raw = np.asarray(value, dtype=np.float64).reshape(-1)
    descriptor = describe_dense(raw, name=name)
    if raw.size == 0:
        return _PreparedVector(
            raw=raw,
            clean=raw,
            clean_indices=np.asarray([], dtype=np.int64),
            sample_count=0,
            effective_count=0,
            missing_count=0,
            nonfinite_count=0,
            diagnostics=descriptor.diagnostics,
        )
    finite_mask = np.isfinite(raw)
    clean = raw[finite_mask]
    clean_indices = np.nonzero(finite_mask)[0].astype(np.int64)
    missing_count = int(np.isnan(raw).sum())
    nonfinite_count = int((~finite_mask).sum())
    diagnostics = list(descriptor.diagnostics)
    if missing_count > 0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_STATS_MISSING_VALUES_FILTERED",
                severity=DiagnosticSeverity.INFO,
                message=f"{name} contains missing values that were filtered before statistics were computed",
                context={"missing_count": missing_count},
            )
        )
    if nonfinite_count > missing_count:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_STATS_NONFINITE_VALUES_FILTERED",
                severity=DiagnosticSeverity.WARNING,
                message=f"{name} contains infinite values that were filtered before statistics were computed",
                context={"nonfinite_count": nonfinite_count},
            )
        )
    if clean.size == 0 and raw.size > 0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_STATS_NO_EFFECTIVE_OBSERVATIONS",
                severity=DiagnosticSeverity.WARNING,
                message=f"{name} has no finite observations after normalization",
                context={"sample_count": int(raw.size)},
            )
        )
    return _PreparedVector(
        raw=raw,
        clean=clean,
        clean_indices=clean_indices,
        sample_count=int(raw.size),
        effective_count=int(clean.size),
        missing_count=missing_count,
        nonfinite_count=nonfinite_count,
        diagnostics=tuple(diagnostics),
    )


def _prepare_weights(weights: Any, prepared: _PreparedVector) -> Tuple[np.ndarray, Tuple[DiagnosticRecord, ...]]:
    raw_weights = np.asarray(weights, dtype=np.float64).reshape(-1)
    if raw_weights.size != prepared.raw.size:
        raise ValueError("weights must have the same flattened length as the data")
    diagnostics = []
    if np.any(raw_weights < 0.0):
        raise ValueError("weights must be non-negative")
    weight_mask = np.isfinite(raw_weights)
    zero_mask = raw_weights == 0.0
    valid_mask = np.isfinite(prepared.raw) & weight_mask & ~zero_mask
    filtered_weights = raw_weights[valid_mask]
    if int(weight_mask.sum()) != raw_weights.size:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_STATS_WEIGHT_NONFINITE_FILTERED",
                severity=DiagnosticSeverity.WARNING,
                message="non-finite weights were filtered together with their paired observations",
                context={"filtered_weight_count": int(raw_weights.size - int(weight_mask.sum()))},
            )
        )
    if np.any(np.isfinite(prepared.raw) & zero_mask):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_STATS_WEIGHT_ZERO_FILTERED",
                severity=DiagnosticSeverity.INFO,
                message="zero-weight observations were excluded from the effective weighted sample",
                context={
                    "filtered_weight_count": int(np.count_nonzero(np.isfinite(prepared.raw) & zero_mask))
                },
            )
        )
    if filtered_weights.size == 0 or float(np.sum(filtered_weights)) <= 0.0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_STATS_WEIGHT_SUM_NONPOSITIVE",
                severity=DiagnosticSeverity.WARNING,
                message="weight sum is not positive after normalization",
                context={"effective_weight_count": int(filtered_weights.size)},
            )
        )
    return filtered_weights, tuple(diagnostics)


def _aligned_weighted_sample(
    prepared: _PreparedVector,
    weights: Any,
) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    raw_weights = np.asarray(weights, dtype=np.float64).reshape(-1)
    if raw_weights.size != prepared.raw.size:
        raise ValueError("weights must have the same flattened length as the data")
    aligned_mask = np.isfinite(prepared.raw) & np.isfinite(raw_weights) & (raw_weights > 0.0)
    return (
        np.asarray(prepared.raw[aligned_mask], dtype=np.float64),
        np.asarray(raw_weights[aligned_mask], dtype=np.float64),
        np.nonzero(aligned_mask)[0].astype(np.int64),
    )


def _foundation_manifest_payload(*, public_only: bool) -> Dict[str, Any]:
    manifest = _plain_value(_foundation_asset())
    manifest["acceptance_cases"] = [
        _acceptance_case_asset_payload(case)
        for case in hala_stats_acceptance_cases(public_only=public_only)
    ]
    manifest["template_assets"] = [
        item.to_dict() for item in _export_template_assets(public_only=public_only)
    ]
    manifest["stage_deliverables"] = [
        item.to_dict() for item in _export_stage_deliverables(public_only=public_only)
    ]
    manifest["packet"] = HALA_STATS_FOUNDATION_PACKET
    manifest["foundation_packet"] = HALA_STATS_FOUNDATION_PACKET
    manifest["formal_object_packet"] = HALA_STATS_FORMAL_OBJECT_PACKET
    manifest["stage_checklist_packet"] = HALA_STATS_STAGE_CHECKLIST_PACKET
    manifest["foundation_ready"] = hala_stats_foundation_freeze_ready()
    manifest["acceptance_thresholds"] = StatsAcceptanceThresholds().to_dict()
    manifest["acceptance_gates"] = [
        item.to_dict() for item in _export_acceptance_gates(public_only=public_only)
    ]
    manifest["capability_commitments"] = [
        item.to_dict() for item in hala_stats_capability_commitments()
    ]
    manifest["capability_commitment_contract_asset"] = HALA_STATS_CAPABILITY_COMMITMENT_ASSET_PATH
    manifest["shared_foundation_reuse_points"] = [
        item.to_dict() for item in hala_stats_shared_foundation_reuse_points()
    ]
    manifest["foundation_backflow_targets"] = list(hala_stats_foundation_backflow_targets())
    manifest["backflow_contract_asset"] = HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH
    manifest["stage_checklist_asset"] = HALA_STATS_STAGE_CHECKLIST_ASSET_PATH
    manifest["required_stage_deliverable_categories"] = list(
        _STATS_REQUIRED_DELIVERABLE_CATEGORIES
    )
    manifest["asset_paths"] = list(_foundation_asset_paths(public_only=public_only))
    return _json_asset_value(manifest)


def hala_stats_foundation_manifest() -> Dict[str, Any]:
    return _foundation_manifest_payload(public_only=True)


def hala_stats_internal_foundation_manifest() -> Dict[str, Any]:
    return _foundation_manifest_payload(public_only=False)


def _foundation_packet_alignment_ready() -> bool:
    asset = _foundation_asset()
    foundation_packet = hala_stats_foundation_packet()
    manifest_packet = str(asset.get("packet", HALA_STATS_FOUNDATION_PACKET))
    manifest_foundation_packet = str(
        asset.get("foundation_packet", HALA_STATS_FOUNDATION_PACKET)
    )
    manifest_formal_object_packet = str(
        asset.get("formal_object_packet", HALA_STATS_FORMAL_OBJECT_PACKET)
    )
    return (
        manifest_packet == HALA_STATS_FOUNDATION_PACKET
        and manifest_foundation_packet == HALA_STATS_FOUNDATION_PACKET
        and manifest_formal_object_packet == HALA_STATS_FORMAL_OBJECT_PACKET
        and foundation_packet.packet == HALA_STATS_FOUNDATION_PACKET
        and foundation_packet.formal_object_packet == HALA_STATS_FORMAL_OBJECT_PACKET
    )


def hala_stats_formal_objects() -> Tuple[StatsFormalObject, ...]:
    asset = _foundation_asset()
    return tuple(
        StatsFormalObject(
            object_id=str(item["object_id"]),
            display_name=str(item["display_name"]),
            asset_path=str(item["asset_path"]),
            commitment=StatsCommitmentLevel(str(item["commitment"])),
            required_by_workflows=tuple(str(value) for value in item.get("required_by_workflows", ())),
            integration_targets=tuple(str(value) for value in item.get("integration_targets", _STATS_INTEGRATION_TARGETS)),
        )
        for item in asset.get("formal_objects", ())
    )


def hala_stats_formal_object(object_id: str) -> Optional[StatsFormalObject]:
    for item in hala_stats_formal_objects():
        if item.object_id == object_id:
            return item
    return None


def hala_stats_workflow_contracts() -> Tuple[StatsWorkflowContract, ...]:
    asset = _foundation_asset()
    return tuple(
        StatsWorkflowContract(
            workflow_id=str(item["workflow_id"]),
            display_name=str(item["display_name"]),
            required_objects=tuple(str(value) for value in item.get("required_objects", ())),
            outputs=tuple(str(value) for value in item.get("outputs", ())),
            commitment=StatsCommitmentLevel(str(item.get("commitment", StatsCommitmentLevel.PUBLIC_MAINLINE.value))),
        )
        for item in asset.get("workflows_served", ())
    )


def hala_stats_workflow_contract(workflow_id: str) -> Optional[StatsWorkflowContract]:
    workflow_id = str(workflow_id)
    for workflow in hala_stats_workflow_contracts():
        if workflow.workflow_id == workflow_id:
            return workflow
    return None


def hala_stats_acceptance_gates() -> Tuple[StatsAcceptanceGate, ...]:
    asset = _foundation_asset()
    gates = [
        StatsAcceptanceGate(
            gate_id=str(item["gate_id"]),
            dimension=StatsGateDimension(str(item["dimension"])),
            metric_id=str(item["metric_id"]),
            comparator=str(item["comparator"]),
            threshold=float(item["threshold"]),
            unit=str(item["unit"]),
            evidence_assets=tuple(str(value) for value in item.get("evidence_assets", ())),
        )
        for item in asset.get("acceptance_gates", ())
    ]
    if not any(gate.gate_id == "shared_foundation_backflow_closure" for gate in gates):
        gates.append(
            StatsAcceptanceGate(
                gate_id="shared_foundation_backflow_closure",
                dimension=StatsGateDimension.FUNCTIONAL_COMPLETENESS,
                metric_id="shared_reuse_backflow_coverage_ratio",
                comparator=">=",
                threshold=1.0,
                unit="ratio",
                evidence_assets=(
                    HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH,
                    HALA_STATS_CAPABILITY_COMMITMENT_ASSET_PATH,
                    "performance_profiles/stats_result_object_package_baseline.json",
                ),
            )
        )
    if not any(gate.gate_id == "foundation_stage_checklist_closure" for gate in gates):
        gates.append(
            StatsAcceptanceGate(
                gate_id="foundation_stage_checklist_closure",
                dimension=StatsGateDimension.FUNCTIONAL_COMPLETENESS,
                metric_id="stage_deliverable_category_coverage_ratio",
                comparator=">=",
                threshold=1.0,
                unit="ratio",
                evidence_assets=(
                    HALA_STATS_STAGE_CHECKLIST_ASSET_PATH,
                    HALA_STATS_CAPABILITY_COMMITMENT_ASSET_PATH,
                    HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH,
                    "bridge_plans/external_reference_exit.json",
                ),
            )
        )
    return tuple(gates)


def _internal_validation_relative_asset_paths() -> Tuple[str, ...]:
    return (
        f"assets/{HALA_STATS_FOUNDATION_INTERNAL_SEED_ASSET_NAME}",
        HALA_STATS_INTERNAL_HARDWARE_PROFILE_ASSET_PATH,
        HALA_STATS_INTERNAL_BENCHMARK_ASSET_PATH,
        HALA_STATS_INTERNAL_BENCHMARK_PACKAGE_ASSET_PATH,
    )


def _export_acceptance_gates(*, public_only: bool) -> Tuple[StatsAcceptanceGate, ...]:
    gates = hala_stats_acceptance_gates()
    if not public_only:
        return gates
    internal_paths = set(_internal_validation_relative_asset_paths())
    return tuple(
        StatsAcceptanceGate(
            gate_id=gate.gate_id,
            dimension=gate.dimension,
            metric_id=gate.metric_id,
            comparator=gate.comparator,
            threshold=gate.threshold,
            unit=gate.unit,
            evidence_assets=tuple(
                path for path in gate.evidence_assets if path not in internal_paths
            ),
        )
        for gate in gates
    )


def hala_stats_acceptance_gate(
    gate_id: str,
    *,
    public_only: bool = True,
) -> Optional[StatsAcceptanceGate]:
    gate_id = str(gate_id)
    for gate in _export_acceptance_gates(public_only=public_only):
        if gate.gate_id == gate_id:
            return gate
    return None


def hala_stats_acceptance_cases(*, public_only: bool = False) -> Tuple[StatsAcceptanceCase, ...]:
    cases = []
    for item in _supplemented_acceptance_case_items(public_only=public_only):
        case = StatsAcceptanceCase(
            case_id=str(item["case_id"]),
            stage=StatsStage(str(item.get("stage", HALA_STATS_WORKFLOW_STAGE))),
            title=str(item["title"]),
            workflow_role=str(item["workflow_role"]),
            scenario=str(item["scenario"]),
            values=tuple(float(value) for value in item.get("values", ())),
            weights=tuple(float(value) for value in item.get("weights", ())),
            outlier_method=str(item.get("outlier_method", "iqr")),
            expected_tags=tuple(str(value) for value in item.get("expected_tags", ())),
            workflow_lanes=tuple(str(value) for value in item.get("workflow_lanes", ())),
            thresholds={str(key): float(value) for key, value in item.get("thresholds", {}).items()},
            public=bool(item.get("public", False)),
            asset_path=str(item["asset_path"]),
        )
        cases.append(case)
    return tuple(cases)


def hala_stats_acceptance_case(
    case_id: str,
    *,
    public_only: bool = True,
) -> Optional[StatsAcceptanceCase]:
    case_id = str(case_id)
    for case in hala_stats_acceptance_cases(public_only=public_only):
        if case.case_id == case_id:
            return case
    return None


def hala_stats_acceptance_suite_definition(
    *,
    thresholds: Optional[StatsAcceptanceThresholds] = None,
    public_only: bool = False,
) -> StatsAcceptanceSuite:
    return StatsAcceptanceSuite(
        suite_id="hala_stats_acceptance_suite_definition",
        stage=StatsStage.FOUNDATION_FREEZE,
        thresholds=thresholds or StatsAcceptanceThresholds(),
        gates=_export_acceptance_gates(public_only=public_only),
        cases=hala_stats_acceptance_cases(public_only=public_only),
    )


def hala_stats_template_assets() -> Tuple[StatsTemplateAsset, ...]:
    asset = _foundation_asset()
    return tuple(
        StatsTemplateAsset(
            template_id=str(item["template_id"]),
            scenario=str(item["scenario"]),
            workflow_id=str(item["workflow_id"]),
            asset_path=str(item["asset_path"]),
            commitment=StatsCommitmentLevel(str(item["commitment"])),
            reference_profile=str(item["reference_profile"]),
        )
        for item in asset.get("template_assets", ())
    )


def hala_stats_template_asset(
    template_id: str,
    *,
    public_only: bool = True,
) -> Optional[StatsTemplateAsset]:
    template_id = str(template_id)
    for template in _export_template_assets(public_only=public_only):
        if template.template_id == template_id:
            return template
    return None


def hala_stats_foundation_backflow_targets() -> Tuple[str, ...]:
    asset = _foundation_asset()
    configured = tuple(str(value) for value in asset.get("foundation_backflow_targets", ()))
    if configured:
        return configured
    return _STATS_FOUNDATION_BACKFLOW_TARGETS


def hala_stats_shared_foundation_reuse_points() -> Tuple[StatsSharedFoundationReusePoint, ...]:
    asset = _foundation_asset()
    items = asset.get("shared_foundation_reuse_points", ())
    if not items:
        items = (
            {
                "reuse_id": "shared_statistical_summary_contract",
                "foundation_owner": "document_02.shared_object_register",
                "foundation_asset": "stats_result_object_package/statistical_summary_object",
                "reuse_kind": "formal_object",
                "purpose": (
                    "Write back the frozen statistical summary carrier so modeling, cleaning, and inference "
                    "workflows reuse one summary-object contract."
                ),
                "required_objects": ("statistical_summary_object",),
                "workflow_lanes": (
                    "statistical_object_modeling_and_experiment_boundary_confirmation",
                    "data_ingestion_and_cleaning_normalization",
                    "model_selection_and_inference_configuration",
                ),
                "diagnostic_tags": ("HALA_STATS_FOUNDATION_FROZEN",),
                "writeback_target": "document_02.shared_statistical_summary_contracts",
                "commitment": StatsCommitmentLevel.PUBLIC_MAINLINE.value,
            },
            {
                "reuse_id": "shared_stats_diagnostic_contract",
                "foundation_owner": "runtime.error_model",
                "foundation_asset": "runtime.diagnostic_tags",
                "reuse_kind": "diagnostic_contract",
                "purpose": (
                    "Write back reusable diagnostic tags for empty-input, non-finite filtering, weight sanitation, "
                    "outlier-method boundary normalization, and workspace freeze signaling."
                ),
                "required_objects": (
                    "statistical_summary_object",
                    "robust_metrics_table",
                    "distribution_compare_card",
                    "outlier_sample_record",
                ),
                "workflow_lanes": (
                    "statistical_object_modeling_and_experiment_boundary_confirmation",
                    "data_ingestion_and_cleaning_normalization",
                    "model_selection_and_inference_configuration",
                ),
                "diagnostic_tags": (
                    "HALA_STATS_MISSING_VALUES_FILTERED",
                    "HALA_STATS_NONFINITE_VALUES_FILTERED",
                    "HALA_STATS_WEIGHT_NONFINITE_FILTERED",
                    "HALA_STATS_WEIGHT_SUM_NONPOSITIVE",
                    "HALA_STATS_OUTLIER_METHOD_DEFAULTED",
                    "HALA_STATS_WORKSPACE_ENTRY_FROZEN",
                ),
                "writeback_target": "document_02.shared_diagnostic_contracts",
                "commitment": StatsCommitmentLevel.PUBLIC_MAINLINE.value,
            },
            {
                "reuse_id": "shared_descriptive_robust_teaching_template",
                "foundation_owner": "document_02.shared_template_register",
                "foundation_asset": "templates/descriptive_robust_teaching_template.json",
                "reuse_kind": "workflow_template",
                "purpose": (
                    "Write back the teaching template that standardizes descriptive-summary, robust-metric, and "
                    "outlier-record handoff for repeated data-intake tasks."
                ),
                "required_objects": (
                    "statistical_summary_object",
                    "robust_metrics_table",
                    "outlier_sample_record",
                ),
                "workflow_lanes": (
                    "data_ingestion_and_cleaning_normalization",
                    "statistical_object_modeling_and_experiment_boundary_confirmation",
                ),
                "diagnostic_tags": ("HALA_STATS_CAPABILITY_BOUNDARY_FROZEN",),
                "writeback_target": "document_02.shared_workflow_templates",
                "commitment": StatsCommitmentLevel.PUBLIC_MAINLINE.value,
            },
            {
                "reuse_id": "shared_result_package_baseline_profile",
                "foundation_owner": "document_02.shared_benchmark_register",
                "foundation_asset": "performance_profiles/stats_result_object_package_baseline.json",
                "reuse_kind": "benchmark_profile",
                "purpose": (
                    "Write back the throughput floor and result-package benchmark so downstream modules reuse one "
                    "baseline for package-level performance commitments."
                ),
                "required_objects": (
                    "statistical_summary_object",
                    "robust_metrics_table",
                    "distribution_compare_card",
                    "outlier_sample_record",
                ),
                "workflow_lanes": (
                    "statistical_object_modeling_and_experiment_boundary_confirmation",
                    "data_ingestion_and_cleaning_normalization",
                    "model_selection_and_inference_configuration",
                ),
                "diagnostic_tags": ("HALA_STATS_ACCEPTANCE_PERFORMANCE_FAIL",),
                "writeback_target": "document_02.shared_performance_baselines",
                "commitment": StatsCommitmentLevel.PUBLIC_MAINLINE.value,
            },
        )
    return tuple(
        StatsSharedFoundationReusePoint(
            reuse_id=str(item["reuse_id"]),
            foundation_owner=str(item["foundation_owner"]),
            foundation_asset=str(item["foundation_asset"]),
            reuse_kind=str(item["reuse_kind"]),
            purpose=str(item["purpose"]),
            required_objects=tuple(str(value) for value in item.get("required_objects", ())),
            workflow_lanes=tuple(str(value) for value in item.get("workflow_lanes", ())),
            diagnostic_tags=tuple(str(value) for value in item.get("diagnostic_tags", ())),
            writeback_target=str(item["writeback_target"]),
            commitment=StatsCommitmentLevel(
                str(item.get("commitment", StatsCommitmentLevel.PUBLIC_MAINLINE.value))
            ),
        )
        for item in items
    )


def hala_stats_bridge_plans() -> Tuple[StatsBridgePlan, ...]:
    asset = _foundation_asset()
    return tuple(
        StatsBridgePlan(
            bridge_id=str(item["bridge_id"]),
            external_system=str(item["external_system"]),
            scope=str(item["scope"]),
            replacement_plan=str(item["replacement_plan"]),
            exit_condition=str(item["exit_condition"]),
            target_stage=StatsStage(str(item["target_stage"])),
        )
        for item in asset.get("bridge_plans", ())
    )


def hala_stats_bridge_plan(bridge_id: str) -> Optional[StatsBridgePlan]:
    bridge_id = str(bridge_id)
    for plan in hala_stats_bridge_plans():
        if plan.bridge_id == bridge_id:
            return plan
    return None


def hala_stats_stage_deliverables() -> Tuple[StatsStageDeliverable, ...]:
    asset = _foundation_asset()
    deliverables = [
        StatsStageDeliverable(
            deliverable_id=str(item["deliverable_id"]),
            category=str(item["category"]),
            asset_path=str(item["asset_path"]),
            stage=StatsStage(str(item.get("stage", HALA_STATS_WORKFLOW_STAGE))),
            commitment=StatsCommitmentLevel(
                str(item.get("commitment", StatsCommitmentLevel.PUBLIC_MAINLINE.value))
            ),
            primary_audience=tuple(str(value) for value in item.get("primary_audience", ())),
        )
        for item in asset.get("stage_deliverables", ())
    ]
    if not any(
        item.asset_path == HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH for item in deliverables
    ):
        deliverables.append(
            StatsStageDeliverable(
                deliverable_id="shared_foundation_backflow_contract",
                category="documentation",
                asset_path=HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH,
                stage=StatsStage.FOUNDATION_FREEZE,
                commitment=StatsCommitmentLevel.PUBLIC_MAINLINE,
                primary_audience=(
                    "statistical_analysis_algorithm_engineer",
                    "statistical_analysis_application_researcher",
                ),
            )
        )
    if not any(
        item.asset_path == HALA_STATS_CAPABILITY_COMMITMENT_ASSET_PATH for item in deliverables
    ):
        deliverables.append(
            StatsStageDeliverable(
                deliverable_id="capability_commitment_contract",
                category="documentation",
                asset_path=HALA_STATS_CAPABILITY_COMMITMENT_ASSET_PATH,
                stage=StatsStage.FOUNDATION_FREEZE,
                commitment=StatsCommitmentLevel.PUBLIC_MAINLINE,
                primary_audience=(
                    "statistical_analysis_algorithm_engineer",
                    "statistical_analysis_application_researcher",
                ),
            )
        )
    if not any(item.asset_path == HALA_STATS_STAGE_CHECKLIST_ASSET_PATH for item in deliverables):
        deliverables.append(
            StatsStageDeliverable(
                deliverable_id="foundation_stage_checklist",
                category="documentation",
                asset_path=HALA_STATS_STAGE_CHECKLIST_ASSET_PATH,
                stage=StatsStage.FOUNDATION_FREEZE,
                commitment=StatsCommitmentLevel.PUBLIC_MAINLINE,
                primary_audience=(
                    "statistical_analysis_algorithm_engineer",
                    "statistical_analysis_application_researcher",
                ),
            )
        )
    return tuple(deliverables)


def hala_stats_stage_deliverable(
    deliverable_id: str,
    *,
    public_only: bool = True,
) -> Optional[StatsStageDeliverable]:
    deliverable_id = str(deliverable_id)
    for deliverable in _export_stage_deliverables(public_only=public_only):
        if deliverable.deliverable_id == deliverable_id:
            return deliverable
    return None


def _stage_deliverable_category_assets(*, public_only: bool) -> Dict[str, Tuple[str, ...]]:
    index: Dict[str, list[str]] = {}
    for deliverable in _export_stage_deliverables(public_only=public_only):
        index.setdefault(deliverable.category, []).append(deliverable.asset_path)
    return {
        category: tuple(sorted(paths))
        for category, paths in sorted(index.items(), key=lambda item: item[0])
    }


def _stage_checklist_relationship_register(
    workflows: Sequence[StatsWorkflowContract],
    shared_foundation_alignment: Mapping[str, str],
) -> Dict[str, str]:
    register = {
        "statistical_object_modeling_and_experiment_boundary_confirmation": (
            "Direct public-mainline workflow; consumes all four frozen formal objects and closes through "
            "the stats_result_object_package route."
        ),
        "data_ingestion_and_cleaning_normalization": (
            "Direct public-mainline workflow; uses summary, robust, and outlier carriers plus the cache "
            "package to freeze intake and normalization handoff."
        ),
        "model_selection_and_inference_configuration": (
            "Direct public-mainline workflow; uses summary, robust, distribution, and outlier carriers "
            "to stabilize downstream inference configuration."
        ),
        "matlab_statistics_and_machine_learning_toolbox_workflow_reference": (
            "Workflow-organization reference only; native result packages, cache packages, and workspace "
            "routes remain the implementation surface."
        ),
        "r_methodology_capability_threshold": (
            "Capability-threshold and template-wording reference only; the runtime path stays self-owned."
        ),
        "scipy_stats_result_interpretation_threshold": (
            "Result-interpretation and diagnostic-threshold reference only; the canonical objects and "
            "diagnostics remain native."
        ),
        "runtime.error_model": shared_foundation_alignment.get(
            "runtime_error_model",
            "reuse shared runtime diagnostics instead of private exception semantics",
        ),
    }
    for workflow in workflows:
        register.setdefault(
            workflow.workflow_id,
            f"Workflow closure requires objects {', '.join(workflow.required_objects)} and outputs {', '.join(workflow.outputs)}.",
        )
    return register


def _foundation_asset_inventory(
    *,
    public_only: bool,
    acceptance_report_asset: Optional[str] = None,
) -> Tuple[Dict[str, str], Dict[str, str]]:
    written_assets = _result_package_written_assets()
    public_inventory = {
        "foundation_manifest": f"rsrc/hala-stats/{HALA_STATS_FOUNDATION_MANIFEST_ASSET_PATH}",
        "stage_checklist_asset": f"rsrc/hala-stats/{HALA_STATS_STAGE_CHECKLIST_ASSET_PATH}",
        "result_contract_asset": "rsrc/hala-stats/documentation/stats_result_object_package_contract.json",
        "result_package_asset": (
            f"rsrc/hala-stats/{written_assets['result_package']}"
        ),
        "result_object_asset:summary": f"rsrc/hala-stats/{written_assets['summary']}",
        "result_object_asset:robust_metrics": (
            f"rsrc/hala-stats/{written_assets['robust_metrics']}"
        ),
        "result_object_asset:distribution_compare": (
            f"rsrc/hala-stats/{written_assets['distribution_compare']}"
        ),
        "result_object_asset:outlier_record": (
            f"rsrc/hala-stats/{written_assets['outlier_record']}"
        ),
        "cache_package_asset": f"rsrc/hala-stats/{written_assets['cache_package']}",
        "result_interpretation_asset": (
            f"rsrc/hala-stats/{written_assets['result_interpretation']}"
        ),
        "capability_commitment_asset": (
            f"rsrc/hala-stats/{HALA_STATS_CAPABILITY_COMMITMENT_ASSET_PATH}"
        ),
        "backflow_contract_asset": f"rsrc/hala-stats/{HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH}",
        "bridge_plan:external_reference_exit": "rsrc/hala-stats/bridge_plans/external_reference_exit.json",
        "performance_profile:stats_result_object_package_baseline": f"rsrc/hala-stats/{HALA_STATS_BASELINE_PROFILE_ASSET_PATH}",
        "workspace_entry_asset": "rsrc/hala-stats/workspace_entry/stats_workspace_entry.json",
        "acceptance_report_asset": str(
            acceptance_report_asset
            or "rsrc/hala-stats/acceptance_reports/stats_foundation_freeze_regression.json"
        ),
    }
    for workflow in hala_stats_workflow_contracts():
        if workflow.commitment != StatsCommitmentLevel.PUBLIC_MAINLINE:
            continue
        public_inventory[f"workflow_entry:{workflow.workflow_id}"] = (
            f"rsrc/hala-stats/{_workflow_entry_relative_asset_path(workflow.workflow_id)}"
        )
    internal_inventory: Dict[str, str] = {}
    if not public_only:
        internal_inventory["validation_foundation_seed_asset"] = (
            f"rsrc/hala-stats/assets/{HALA_STATS_FOUNDATION_INTERNAL_SEED_ASSET_NAME}"
        )
        internal_inventory[
            "validation_performance_profile:hardware_promotion_evaluation"
        ] = f"rsrc/hala-stats/{HALA_STATS_INTERNAL_HARDWARE_PROFILE_ASSET_PATH}"

    for template in hala_stats_template_assets():
        key = f"template:{template.template_id}"
        target = f"rsrc/hala-stats/{template.asset_path}"
        if template.commitment == StatsCommitmentLevel.PUBLIC_MAINLINE:
            public_inventory[key] = target
            continue
        if not public_only and not template.asset_path.startswith("performance_profiles/"):
            internal_inventory[f"validation_template:{template.template_id}"] = target

    for case in hala_stats_acceptance_cases(public_only=False):
        target = f"rsrc/hala-stats/{case.asset_path}"
        if case.public:
            public_inventory[f"sample_case:{case.case_id}"] = target
            public_inventory[f"public_sample_package:{case.case_id}"] = (
                f"rsrc/hala-stats/{_sample_package_asset_relative_path(case.case_id)}"
            )
        elif not public_only:
            internal_inventory[f"validation_sample_case:{case.case_id}"] = target
            internal_inventory[f"validation_sample_package:{case.case_id}"] = (
                f"rsrc/hala-stats/{_sample_package_asset_relative_path(case.case_id)}"
            )

    return public_inventory, internal_inventory


def _foundation_stage_checklist_ready() -> bool:
    checklist = _foundation_stage_checklist(public_only=True)
    deliverable_categories = set(checklist.deliverable_category_assets)
    required_categories = set(checklist.required_deliverable_categories)
    return (
        required_categories.issubset(deliverable_categories)
        and bool(checklist.public_mainline_capabilities)
        and bool(checklist.public_asset_inventory)
        and bool(checklist.bridge_routes)
        and bool(checklist.foundation_backflow_targets)
    )


def _export_template_assets(*, public_only: bool) -> Tuple[StatsTemplateAsset, ...]:
    templates = hala_stats_template_assets()
    if not public_only:
        return templates
    return tuple(
        item
        for item in templates
        if item.commitment == StatsCommitmentLevel.PUBLIC_MAINLINE
    )


def _public_performance_stage_deliverable() -> StatsStageDeliverable:
    return StatsStageDeliverable(
        deliverable_id="stats_result_object_package_baseline_profile",
        category="performance",
        asset_path=HALA_STATS_BASELINE_PROFILE_ASSET_PATH,
        stage=StatsStage.FOUNDATION_FREEZE,
        commitment=StatsCommitmentLevel.PUBLIC_MAINLINE,
        primary_audience=(
            "statistical_analysis_algorithm_engineer",
            "statistical_analysis_application_researcher",
        ),
    )


def _internal_performance_stage_deliverable() -> StatsStageDeliverable:
    return StatsStageDeliverable(
        deliverable_id="hardware_promotion_evaluation_profile",
        category="performance",
        asset_path=HALA_STATS_INTERNAL_HARDWARE_PROFILE_ASSET_PATH,
        stage=StatsStage.FOUNDATION_FREEZE,
        commitment=StatsCommitmentLevel.INTERNAL_VALIDATION,
        primary_audience=("statistical_analysis_algorithm_engineer",),
    )


def _export_stage_deliverables(*, public_only: bool) -> Tuple[StatsStageDeliverable, ...]:
    deliverables = list(hala_stats_stage_deliverables())
    public_performance_deliverable = _public_performance_stage_deliverable()
    internal_performance_deliverable = _internal_performance_stage_deliverable()
    performance_index = next(
        (
            index
            for index, item in enumerate(deliverables)
            if item.asset_path == "performance_profiles"
        ),
        len(deliverables),
    )
    deliverables = [
        item
        for item in deliverables
        if item.asset_path != "performance_profiles"
        and item.deliverable_id
        not in (
            public_performance_deliverable.deliverable_id,
            internal_performance_deliverable.deliverable_id,
        )
        and item.asset_path
        not in (
            public_performance_deliverable.asset_path,
            internal_performance_deliverable.asset_path,
        )
    ]
    performance_index = min(performance_index, len(deliverables))
    deliverables.insert(performance_index, public_performance_deliverable)
    if not public_only:
        deliverables.insert(performance_index + 1, internal_performance_deliverable)
        return tuple(deliverables)
    return tuple(
        item
        for item in deliverables
        if item.commitment == StatsCommitmentLevel.PUBLIC_MAINLINE
    )


def _foundation_asset_paths(*, public_only: bool) -> Tuple[str, ...]:
    written_assets = _result_package_written_assets()
    paths = [
        f"rsrc/hala-stats/{HALA_STATS_FOUNDATION_MANIFEST_ASSET_PATH}",
        "rsrc/hala-stats/documentation/stats_result_object_package_contract.json",
        f"rsrc/hala-stats/{HALA_STATS_CAPABILITY_COMMITMENT_ASSET_PATH}",
        f"rsrc/hala-stats/{HALA_STATS_STAGE_CHECKLIST_ASSET_PATH}",
        f"rsrc/hala-stats/{HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH}",
    ]
    paths.extend(
        f"rsrc/hala-stats/{relative_path}"
        for relative_path in written_assets.values()
    )
    paths.extend(
        f"rsrc/hala-stats/{_workflow_entry_relative_asset_path(workflow.workflow_id)}"
        for workflow in hala_stats_workflow_contracts()
        if workflow.commitment == StatsCommitmentLevel.PUBLIC_MAINLINE
    )
    paths.extend(
        f"rsrc/hala-stats/{template.asset_path}"
        for template in _export_template_assets(public_only=public_only)
    )
    paths.append(f"rsrc/hala-stats/{HALA_STATS_BASELINE_PROFILE_ASSET_PATH}")
    if not public_only:
        paths.append(
            f"rsrc/hala-stats/assets/{HALA_STATS_FOUNDATION_INTERNAL_SEED_ASSET_NAME}"
        )
        paths.append(f"rsrc/hala-stats/{HALA_STATS_INTERNAL_HARDWARE_PROFILE_ASSET_PATH}")
    paths.extend(
        (
            "rsrc/hala-stats/bridge_plans/external_reference_exit.json",
            "rsrc/hala-stats/workspace_entry/stats_workspace_entry.json",
            "rsrc/hala-stats/acceptance_reports/stats_foundation_freeze_regression.json",
        )
    )
    for case in hala_stats_acceptance_cases(public_only=public_only):
        paths.append(f"rsrc/hala-stats/{case.asset_path}")
    for case in hala_stats_acceptance_cases(public_only=public_only):
        paths.append(
            f"rsrc/hala-stats/{_sample_package_asset_relative_path(case.case_id)}"
        )
    deduplicated_paths = []
    seen_paths = set()
    for path in paths:
        if path in seen_paths:
            continue
        seen_paths.add(path)
        deduplicated_paths.append(path)
    return tuple(deduplicated_paths)


def _workflow_capability_index(
    workflows: Sequence[StatsWorkflowContract],
) -> Dict[str, Tuple[str, ...]]:
    index: Dict[str, set[str]] = {}
    for workflow in workflows:
        for capability in workflow.required_objects:
            index.setdefault(capability, set()).add(workflow.workflow_id)
        for capability in workflow.outputs:
            index.setdefault(capability, set()).add(workflow.workflow_id)
    return {
        capability: tuple(sorted(workflow_ids))
        for capability, workflow_ids in index.items()
    }


def hala_stats_capability_commitments() -> Tuple[StatsCapabilityCommitment, ...]:
    asset = _foundation_asset()
    workflows = hala_stats_workflow_contracts()
    workflow_ids = tuple(workflow.workflow_id for workflow in workflows)
    workflow_index = _workflow_capability_index(workflows)
    reference_profiles = tuple(
        str(value) for value in asset.get("reference_profiles", _STATS_REFERENCE_PROFILES)
    )
    public_dependencies = _STATS_RUNTIME_ALIGNMENT
    governance_dependencies = (
        "runtime.error_model",
        "runtime.diagnostic_tags",
        "array.tensor_sparse_container",
    )
    hardware_dependencies = (
        "memory.object_pool",
        "array.tensor_sparse_container",
        "numeric.special_function_core",
    )
    public_purposes = {
        "statistical_summary_object": (
            "Frozen descriptive summary carrier for object modeling, cleaning normalization, "
            "and inference configuration workflows."
        ),
        "robust_metrics_table": (
            "Frozen robust-statistics carrier for heavy-tail, contamination, and stability-sensitive workflows."
        ),
        "distribution_compare_card": (
            "Frozen distribution comparison carrier for normality and reference-family interpretation."
        ),
        "outlier_sample_record": (
            "Frozen abnormal-sample carrier for cleaning and experiment-boundary confirmation."
        ),
        "stats_result_object_package": (
            "Primary formal package that carries summary, robust, distribution, outlier, and cache objects."
        ),
        "stats_estimation_test_cache_package": (
            "Formal cache package for quantiles, robust locations, and test statistics reused by downstream inference."
        ),
        "stats_public_sample_packages": (
            "Public sample packages that anchor teaching and replication workflows to deterministic result objects."
        ),
        "stats_acceptance_suite": (
            "Quantified acceptance surface for functional completeness, numerical stability, and performance ceiling."
        ),
        "stats_foundation_packet": (
            "Foundation-freeze packet that bundles object semantics, deliverables, bridge plans, and workflow closure."
        ),
        "stats_workspace_entry": (
            "Formal workspace entry that routes frozen assets into desktop shell, task scheduler, and project space."
        ),
    }
    internal_specs = {
        "matlab_statistics_and_machine_learning_toolbox_workflow_reference": {
            "target_commitment": StatsCommitmentLevel.INTERNAL_VALIDATION,
            "promotion_stage": None,
            "purpose": (
                "Workflow organization reference used to benchmark self-owned stage closure and migration samples."
            ),
            "direct_workflows": workflow_ids,
            "integration_targets": (),
            "shared_foundation_dependencies": governance_dependencies,
            "reference_profiles": (
                "matlab_statistics_and_machine_learning_toolbox_workflow_reference",
            ),
            "promotion_rule": (
                "Never becomes the default runtime path; only workflow organization lessons may be absorbed "
                "before first usable capability."
            ),
            "exit_condition": (
                "All public workflows stay on native result-object and cache-package carriers without toolbox-shaped shims."
            ),
        },
        "r_methodology_reference": {
            "target_commitment": StatsCommitmentLevel.INTERNAL_VALIDATION,
            "promotion_stage": None,
            "purpose": (
                "Methodology threshold reference used to calibrate templates, wording, and result interpretation standards."
            ),
            "direct_workflows": workflow_ids,
            "integration_targets": (),
            "shared_foundation_dependencies": governance_dependencies,
            "reference_profiles": ("r_methodology_capability_threshold",),
            "promotion_rule": (
                "Stays internal; only self-owned wording, thresholds, and examples may inherit its methodology."
            ),
            "exit_condition": (
                "Templates and explanation cards no longer depend on external package semantics or runtime compatibility."
            ),
        },
        "scipy_stats_reference": {
            "target_commitment": StatsCommitmentLevel.INTERNAL_VALIDATION,
            "promotion_stage": None,
            "purpose": (
                "Interpretation and threshold comparison reference for normality, outlier, and robust-statistics outputs."
            ),
            "direct_workflows": workflow_ids,
            "integration_targets": (),
            "shared_foundation_dependencies": governance_dependencies,
            "reference_profiles": ("scipy_stats_result_interpretation_threshold",),
            "promotion_rule": (
                "Stays internal; result interpretation thresholds may be mirrored, but SciPy-shaped formats never become "
                "the default runtime surface."
            ),
            "exit_condition": (
                "Diagnostic tags and cache packages remain stable without temporary SciPy bridges."
            ),
        },
        "avx2_descriptive_batch_evaluation": {
            "target_commitment": StatsCommitmentLevel.PUBLIC_MAINLINE,
            "promotion_stage": StatsStage.PERFORMANCE_CLOSURE,
            "purpose": (
                "Internal evaluation lane for accelerated descriptive-statistics batch paths on AVX2-capable CPUs."
            ),
            "direct_workflows": (
                "statistical_object_modeling_and_experiment_boundary_confirmation",
                "data_ingestion_and_cleaning_normalization",
            ),
            "integration_targets": ("task_scheduler",),
            "shared_foundation_dependencies": hardware_dependencies,
            "reference_profiles": (),
            "promotion_rule": (
                "Promote only in performance closure after measurable end-user throughput or latency gains are observed "
                "without changing frozen object semantics."
            ),
            "exit_condition": (
                "Promotion requires acceptance-gate stability and stable routing through result packages and workspace entry."
            ),
        },
        "avx512_regression_test_batch_evaluation": {
            "target_commitment": StatsCommitmentLevel.PUBLIC_MAINLINE,
            "promotion_stage": StatsStage.PERFORMANCE_CLOSURE,
            "purpose": (
                "Internal evaluation lane for AVX-512-assisted regression and hypothesis-test batch computation."
            ),
            "direct_workflows": ("model_selection_and_inference_configuration",),
            "integration_targets": ("task_scheduler",),
            "shared_foundation_dependencies": hardware_dependencies,
            "reference_profiles": (),
            "promotion_rule": (
                "Promote only when the wider batch path produces a verified user-facing speedup and preserves diagnostics."
            ),
            "exit_condition": (
                "Promotion requires stable regression/test cache packages and no drift in acceptance samples."
            ),
        },
        "cuda_sampling_bayesian_subtask_evaluation": {
            "target_commitment": StatsCommitmentLevel.PUBLIC_MAINLINE,
            "promotion_stage": StatsStage.PERFORMANCE_CLOSURE,
            "purpose": (
                "Internal evaluation lane for CUDA-backed sampling or parallel Bayesian subtasks feeding later workflows."
            ),
            "direct_workflows": ("model_selection_and_inference_configuration",),
            "integration_targets": ("task_scheduler",),
            "shared_foundation_dependencies": hardware_dependencies,
            "reference_profiles": (),
            "promotion_rule": (
                "Promote only in performance closure when GPU offload improves user-visible workflow completion time and "
                "keeps object routes unchanged."
            ),
            "exit_condition": (
                "Promotion requires deterministic task-scheduler integration and unchanged public result-object semantics."
            ),
        },
        "external_reference_exit_plan": {
            "target_commitment": StatsCommitmentLevel.INTERNAL_VALIDATION,
            "promotion_stage": None,
            "purpose": (
                "Internal bridge-governance capability that records scope, replacement plan, and exit conditions for "
                "temporary external references."
            ),
            "direct_workflows": workflow_ids,
            "integration_targets": (),
            "shared_foundation_dependencies": governance_dependencies,
            "reference_profiles": reference_profiles,
            "promotion_rule": (
                "Stays internal; its role is to remove bridge-only artifacts before first usable capability rather than "
                "becoming a user-facing runtime surface."
            ),
            "exit_condition": (
                "All public workflows and sample packs pass without private exception models, private caches, or bridge-only artifacts."
            ),
        },
    }

    commitments = []
    public_rule = (
        "Already frozen as a public mainline surface in foundation_freeze; object names, parameter semantics, "
        "diagnostic tags, and integration routes must remain regression-stable before capability expansion."
    )
    public_exit = (
        "The capability remains public only while it continues to pass the quantified acceptance gates and stays "
        "aligned with shared runtime, memory, and container foundations."
    )
    for capability_id in asset.get("public_capabilities", ()):
        capability = str(capability_id)
        commitments.append(
            StatsCapabilityCommitment(
                capability_id=capability,
                current_commitment=StatsCommitmentLevel.PUBLIC_MAINLINE,
                target_commitment=StatsCommitmentLevel.PUBLIC_MAINLINE,
                current_stage=StatsStage.FOUNDATION_FREEZE,
                promotion_stage=StatsStage.FOUNDATION_FREEZE,
                purpose=public_purposes.get(
                    capability,
                    "Frozen public capability on the descriptive and robust statistics foundation surface.",
                ),
                direct_workflows=workflow_index.get(capability, workflow_ids),
                integration_targets=_STATS_INTEGRATION_TARGETS,
                shared_foundation_dependencies=public_dependencies,
                reference_profiles=reference_profiles
                if capability
                in {
                    "stats_public_sample_packages",
                    "stats_acceptance_suite",
                    "stats_foundation_packet",
                    "stats_workspace_entry",
                }
                else (),
                promotion_rule=public_rule,
                exit_condition=public_exit,
            )
        )

    for capability_id in asset.get("internal_validation_only_capabilities", ()):
        capability = str(capability_id)
        spec = internal_specs.get(capability)
        if spec is None:
            spec = {
                "target_commitment": StatsCommitmentLevel.INTERNAL_VALIDATION,
                "promotion_stage": None,
                "purpose": "Internal validation capability for the descriptive and robust statistics foundation stage.",
                "direct_workflows": workflow_ids,
                "integration_targets": (),
                "shared_foundation_dependencies": governance_dependencies,
                "reference_profiles": (),
                "promotion_rule": (
                    "Remain internal until a later stage defines a quantified promotion rule and stable routing surface."
                ),
                "exit_condition": (
                    "No public workflow may depend on this capability as its default runtime path during foundation freeze."
                ),
            }
        commitments.append(
            StatsCapabilityCommitment(
                capability_id=capability,
                current_commitment=StatsCommitmentLevel.INTERNAL_VALIDATION,
                target_commitment=spec["target_commitment"],
                current_stage=StatsStage.FOUNDATION_FREEZE,
                promotion_stage=spec["promotion_stage"],
                purpose=spec["purpose"],
                direct_workflows=tuple(spec["direct_workflows"]),
                integration_targets=tuple(spec["integration_targets"]),
                shared_foundation_dependencies=tuple(spec["shared_foundation_dependencies"]),
                reference_profiles=tuple(spec["reference_profiles"]),
                promotion_rule=spec["promotion_rule"],
                exit_condition=spec["exit_condition"],
            )
        )

    return tuple(commitments)


def hala_stats_capability_commitment(
    capability_id: str,
) -> Optional[StatsCapabilityCommitment]:
    capability_id = str(capability_id)
    for commitment in hala_stats_capability_commitments():
        if commitment.capability_id == capability_id:
            return commitment
    return None


def _empty_summary(
    prepared: _PreparedVector,
    percentiles: Tuple[float, ...],
    diagnostics: Tuple[DiagnosticRecord, ...],
    *,
    weighted: bool,
    weight_sum: Optional[float],
    effective_count_override: Optional[int] = None,
) -> StatisticalSummaryObject:
    percentile_map = {_label_percentile(percentile): float("nan") for percentile in percentiles}
    return StatisticalSummaryObject(
        packet_id=HALA_STATS_FOUNDATION_PACKET,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        workflow_stage=HALA_STATS_WORKFLOW_STAGE,
        sample_count=prepared.sample_count,
        effective_count=prepared.effective_count if effective_count_override is None else int(effective_count_override),
        missing_count=prepared.missing_count,
        nonfinite_count=prepared.nonfinite_count,
        weighted=weighted,
        weight_sum=weight_sum,
        mean=float("nan"),
        variance=float("nan"),
        std_dev=float("nan"),
        std_err=float("nan"),
        minimum=float("nan"),
        maximum=float("nan"),
        data_range=float("nan"),
        median=float("nan"),
        q1=float("nan"),
        q3=float("nan"),
        iqr=float("nan"),
        skewness=float("nan"),
        kurtosis=float("nan"),
        cv=float("nan"),
        geometric_mean=float("nan"),
        harmonic_mean=float("nan"),
        trimmed_mean_05=float("nan"),
        winsorized_mean_05=float("nan"),
        mad=float("nan"),
        aad=float("nan"),
        percentiles=percentile_map,
        diagnostics=diagnostics,
    )


def hala_stats_statistical_summary(
    value: Any,
    *,
    weights: Any = None,
    percentiles: Optional[Sequence[float]] = None,
) -> StatisticalSummaryObject:
    requested_percentiles = _normalize_percentiles(percentiles)
    prepared = _prepare_vector(value, name="stats_summary_input")
    if weights is None:
        extra_diagnostics = ()
        effective_weights = None
    else:
        effective_weights, extra_diagnostics = _prepare_weights(weights, prepared)
    diagnostics = merge_diagnostics(prepared.diagnostics, extra_diagnostics)
    if prepared.effective_count == 0:
        return _empty_summary(
            prepared,
            requested_percentiles,
            diagnostics,
            weighted=weights is not None,
            weight_sum=float(np.sum(effective_weights)) if effective_weights is not None and effective_weights.size > 0 else None,
        )

    clean = prepared.clean
    percentile_map: Dict[str, float] = {}

    if effective_weights is None:
        native_summary = _native_stats_statistical_summary(
            prepared,
            clean,
            requested_percentiles,
            diagnostics,
            effective_weights=None,
        )
        if native_summary is not None:
            return native_summary
        low_level_summary = _native_low_level_summary_object(
            prepared,
            clean,
            requested_percentiles,
            diagnostics,
        )
        if low_level_summary is not None:
            return low_level_summary
        mean_value = float(np.mean(clean))
        variance = _sample_variance(clean)
        std_dev = float(np.sqrt(variance))
        std_err = std_dev / np.sqrt(clean.size)
        minimum = float(np.min(clean))
        maximum = float(np.max(clean))
        median_value = _median(clean)
        q1, q3 = (float(item) for item in np.percentile(clean, [25.0, 75.0], method="linear"))
        skew_value = _moment_skewness(clean, mean_value)
        kurtosis_value = _moment_kurtosis(clean, mean_value)
        for percentile in requested_percentiles:
            percentile_map[_label_percentile(percentile)] = float(
                np.percentile(clean, percentile, method="linear")
            )
        weight_sum = None
    else:
        if effective_weights.size != clean.size:
            raw_weights = np.asarray(weights, dtype=np.float64).reshape(-1)
            aligned_mask = np.isfinite(prepared.raw) & np.isfinite(raw_weights) & (raw_weights > 0.0)
            clean = prepared.raw[aligned_mask]
        total_weight = float(np.sum(effective_weights))
        if total_weight <= 0.0:
            return _empty_summary(
                prepared,
                requested_percentiles,
                diagnostics,
                weighted=True,
                weight_sum=total_weight,
                effective_count_override=int(clean.size),
            )
        native_summary = _native_stats_statistical_summary(
            prepared,
            clean,
            requested_percentiles,
            diagnostics,
            effective_weights=effective_weights,
        )
        if native_summary is not None:
            return native_summary
        mean_value = _weighted_mean(clean, effective_weights)
        variance = _weighted_sample_variance(clean, effective_weights, mean_value)
        std_dev = float(np.sqrt(max(variance, 0.0)))
        std_err = float(std_dev / np.sqrt(max(_weighted_effective_count(effective_weights), 1.0)))
        sorter = np.argsort(clean)
        sorted_values = clean[sorter]
        sorted_weights = effective_weights[sorter]
        minimum = float(sorted_values[0])
        maximum = float(sorted_values[-1])
        median_value = _weighted_quantile(sorted_values, sorted_weights, 0.5)
        q1 = _weighted_quantile(sorted_values, sorted_weights, 0.25)
        q3 = _weighted_quantile(sorted_values, sorted_weights, 0.75)
        centered = clean - mean_value
        wm2 = float(np.dot(effective_weights, centered * centered) / total_weight)
        if wm2 <= 1e-30:
            skew_value = 0.0
            kurtosis_value = 0.0
        else:
            wm3 = float(np.dot(effective_weights, centered ** 3) / total_weight)
            wm4 = float(np.dot(effective_weights, centered ** 4) / total_weight)
            skew_value = float(wm3 / (wm2 ** 1.5))
            kurtosis_value = float(wm4 / (wm2 * wm2) - 3.0)
        for percentile in requested_percentiles:
            percentile_map[_label_percentile(percentile)] = _weighted_quantile(
                sorted_values,
                sorted_weights,
                percentile / 100.0,
            )
        weight_sum = total_weight

    if effective_weights is None:
        geometric = _geometric_mean(clean)
        harmonic = _harmonic_mean(clean)
        trimmed = _trimmed_mean(clean, 0.05)
        winsorized = _winsorized_mean(clean, 0.05)
        mad_value = _raw_mad(clean, center=median_value)
        aad_value = _aad(clean, mean_value)
    else:
        geometric = _weighted_geometric_mean(clean, effective_weights)
        harmonic = _weighted_harmonic_mean(clean, effective_weights)
        trimmed = _weighted_trimmed_mean(clean, effective_weights, 0.05)
        winsorized = _weighted_winsorized_mean(clean, effective_weights, 0.05)
        mad_value = _weighted_mad(clean, effective_weights, center=median_value)
        aad_value = _weighted_aad(clean, effective_weights, mean_value)
    cv = float(std_dev / abs(mean_value)) if abs(mean_value) > 1e-300 else float("nan")

    return StatisticalSummaryObject(
        packet_id=HALA_STATS_FOUNDATION_PACKET,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        workflow_stage=HALA_STATS_WORKFLOW_STAGE,
        sample_count=prepared.sample_count,
        effective_count=prepared.effective_count if effective_weights is None else int(clean.size),
        missing_count=prepared.missing_count,
        nonfinite_count=prepared.nonfinite_count,
        weighted=effective_weights is not None,
        weight_sum=weight_sum,
        mean=mean_value,
        variance=variance,
        std_dev=std_dev,
        std_err=std_err,
        minimum=minimum,
        maximum=maximum,
        data_range=maximum - minimum,
        median=median_value,
        q1=q1,
        q3=q3,
        iqr=q3 - q1,
        skewness=skew_value,
        kurtosis=kurtosis_value,
        cv=cv,
        geometric_mean=geometric,
        harmonic_mean=harmonic,
        trimmed_mean_05=trimmed,
        winsorized_mean_05=winsorized,
        mad=mad_value,
        aad=aad_value,
        percentiles=percentile_map,
        diagnostics=diagnostics,
    )


def hala_stats_robust_metrics_table(
    value: Any,
    *,
    weights: Any = None,
) -> RobustMetricsTable:
    prepared = _prepare_vector(value, name="robust_metrics_input")
    if weights is None:
        effective_weights = None
        diagnostics = list(prepared.diagnostics)
        clean = prepared.clean
    else:
        effective_weights, extra_diagnostics = _prepare_weights(weights, prepared)
        diagnostics = list(merge_diagnostics(prepared.diagnostics, extra_diagnostics))
        raw_weights = np.asarray(weights, dtype=np.float64).reshape(-1)
        aligned_mask = np.isfinite(prepared.raw) & np.isfinite(raw_weights) & (raw_weights > 0.0)
        clean = np.asarray(prepared.raw[aligned_mask], dtype=np.float64)
        effective_weights = np.asarray(effective_weights, dtype=np.float64)

    if clean.size == 0:
        return RobustMetricsTable(
            packet_id=HALA_STATS_FOUNDATION_PACKET,
            semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
            workflow_stage=HALA_STATS_WORKFLOW_STAGE,
            sample_count=prepared.sample_count,
            effective_count=0 if effective_weights is not None else prepared.effective_count,
            median=float("nan"),
            mad=float("nan"),
            normalized_mad=float("nan"),
            biweight_midvariance=float("nan"),
            qn_scale=float("nan"),
            sn_scale=float("nan"),
            huber_location=float("nan"),
            huber_scale=float("nan"),
            trimmed_mean_10=float("nan"),
            trimmed_mean_20=float("nan"),
            winsorized_variance_20=float("nan"),
            hodges_lehmann=float("nan"),
            tau_scale=float("nan"),
            iqr=float("nan"),
            tukey_lower_fence=float("nan"),
            tukey_upper_fence=float("nan"),
            diagnostics=tuple(diagnostics),
        )
    if effective_weights is None:
        native_metrics = _native_stats_robust_metrics_table(prepared, tuple(diagnostics))
        if native_metrics is not None:
            return native_metrics
    if _requires_pairwise_subsample(int(clean.size)):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_STATS_PAIRWISE_ROBUST_SUBSAMPLED",
                severity=DiagnosticSeverity.INFO,
                message="pairwise robust estimators were computed on a deterministic subsample to keep the workflow bounded",
                context={
                    "original_count": int(clean.size),
                    "subsample_count": _pairwise_subsample_count(int(clean.size)),
                },
            )
        )
    if effective_weights is None:
        median_value = _median(clean)
        mad_value = _raw_mad(clean, center=median_value)
        q1, q3 = (float(item) for item in np.percentile(clean, [25.0, 75.0], method="linear"))
        huber_location, huber_scale = _huber_location_scale(clean)
        biweight_midvariance = _biweight_midvariance(clean, median_value, mad_value)
        trimmed_mean_10 = _trimmed_mean(clean, 0.10)
        trimmed_mean_20 = _trimmed_mean(clean, 0.20)
        winsorized_variance_20 = _winsorized_variance(clean, 0.20)
        qn_scale = _qn_scale(clean)
        sn_scale = _sn_scale(clean)
        hodges_lehmann = _hodges_lehmann(clean)
        tau_scale = _tau_scale(clean)
    else:
        total_weight = float(np.sum(effective_weights))
        if total_weight <= 0.0:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_STATS_WEIGHT_SUM_NONPOSITIVE",
                    severity=DiagnosticSeverity.WARNING,
                    message="weight sum is not positive after normalization",
                    context={"effective_weight_count": int(effective_weights.size)},
                )
            )
            return RobustMetricsTable(
                packet_id=HALA_STATS_FOUNDATION_PACKET,
                semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
                workflow_stage=HALA_STATS_WORKFLOW_STAGE,
                sample_count=prepared.sample_count,
                effective_count=0,
                median=float("nan"),
                mad=float("nan"),
                normalized_mad=float("nan"),
                biweight_midvariance=float("nan"),
                qn_scale=float("nan"),
                sn_scale=float("nan"),
                huber_location=float("nan"),
                huber_scale=float("nan"),
                trimmed_mean_10=float("nan"),
                trimmed_mean_20=float("nan"),
                winsorized_variance_20=float("nan"),
                hodges_lehmann=float("nan"),
                tau_scale=float("nan"),
                iqr=float("nan"),
                tukey_lower_fence=float("nan"),
                tukey_upper_fence=float("nan"),
                diagnostics=tuple(diagnostics),
            )
        median_value = _weighted_quantile(clean, effective_weights, 0.5)
        mad_value = _weighted_mad(clean, effective_weights, center=median_value)
        q1 = _weighted_quantile(clean, effective_weights, 0.25)
        q3 = _weighted_quantile(clean, effective_weights, 0.75)
        huber_location, huber_scale = _weighted_huber_location_scale(clean, effective_weights)
        biweight_midvariance = _weighted_biweight_midvariance(
            clean,
            effective_weights,
            median_value,
            mad_value,
        )
        trimmed_mean_10 = _weighted_trimmed_mean(clean, effective_weights, 0.10)
        trimmed_mean_20 = _weighted_trimmed_mean(clean, effective_weights, 0.20)
        winsorized_variance_20 = _weighted_winsorized_variance(
            clean,
            effective_weights,
            0.20,
        )
        qn_scale = _weighted_qn_scale(clean, effective_weights)
        sn_scale = _weighted_sn_scale(clean, effective_weights)
        hodges_lehmann = _weighted_hodges_lehmann(clean, effective_weights)
        tau_scale = _weighted_tau_scale(clean, effective_weights)
    return RobustMetricsTable(
        packet_id=HALA_STATS_FOUNDATION_PACKET,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        workflow_stage=HALA_STATS_WORKFLOW_STAGE,
        sample_count=prepared.sample_count,
        effective_count=prepared.effective_count if effective_weights is None else int(clean.size),
        median=median_value,
        mad=mad_value,
        normalized_mad=1.4826 * mad_value,
        biweight_midvariance=biweight_midvariance,
        qn_scale=qn_scale,
        sn_scale=sn_scale,
        huber_location=huber_location,
        huber_scale=huber_scale,
        trimmed_mean_10=trimmed_mean_10,
        trimmed_mean_20=trimmed_mean_20,
        winsorized_variance_20=winsorized_variance_20,
        hodges_lehmann=hodges_lehmann,
        tau_scale=tau_scale,
        iqr=q3 - q1,
        tukey_lower_fence=q1 - 1.5 * (q3 - q1),
        tukey_upper_fence=q3 + 1.5 * (q3 - q1),
        diagnostics=tuple(diagnostics),
    )


def hala_stats_distribution_compare_card(
    value: Any,
    *,
    weights: Any = None,
) -> DistributionCompareCard:
    prepared = _prepare_vector(value, name="distribution_compare_input")
    if weights is None:
        effective_weights = None
        extra_diagnostics = ()
    else:
        effective_weights, extra_diagnostics = _prepare_weights(weights, prepared)
    diagnostics = merge_diagnostics(prepared.diagnostics, extra_diagnostics)
    clean = prepared.clean
    effective_count = prepared.effective_count
    if effective_weights is not None:
        clean, effective_weights, _ = _aligned_weighted_sample(prepared, weights)
        effective_count = int(clean.size)
    if clean.size == 0 or (
        effective_weights is not None and float(np.sum(effective_weights)) <= 0.0
    ):
        return DistributionCompareCard(
            packet_id=HALA_STATS_FOUNDATION_PACKET,
            semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
            workflow_stage=HALA_STATS_WORKFLOW_STAGE,
            sample_count=prepared.sample_count,
            effective_count=0 if effective_weights is not None else effective_count,
            reference_distribution="normal",
            ks_statistic=float("nan"),
            ks_pvalue=float("nan"),
            shapiro_wilk_statistic=float("nan"),
            shapiro_wilk_pvalue=float("nan"),
            anderson_darling_statistic=float("nan"),
            anderson_darling_pvalue=float("nan"),
            jarque_bera_statistic=float("nan"),
            jarque_bera_pvalue=float("nan"),
            lilliefors_statistic=float("nan"),
            lilliefors_pvalue=float("nan"),
            normality_consensus_05=False,
            diagnostics=diagnostics,
        )
    analysis_view = clean
    if effective_weights is None:
        native_card = _native_stats_distribution_compare_card(prepared, diagnostics)
        if native_card is not None:
            return native_card
    else:
        analysis_view = _weighted_distribution_surrogate(clean, effective_weights)

    ks_statistic, ks_pvalue = _ks_normal_with_estimated_parameters(analysis_view)
    sw_statistic, sw_pvalue = _shapiro_wilk(analysis_view)
    ad_statistic, ad_pvalue = _anderson_darling_normal(analysis_view)
    jb_statistic, jb_pvalue = _jarque_bera(analysis_view)
    lilliefors_statistic, lilliefors_pvalue = _lilliefors(analysis_view)
    all_pvalues = (ks_pvalue, sw_pvalue, ad_pvalue, jb_pvalue, lilliefors_pvalue)
    normality_consensus = bool(all(np.isfinite(pvalue) and pvalue >= 0.05 for pvalue in all_pvalues))
    return DistributionCompareCard(
        packet_id=HALA_STATS_FOUNDATION_PACKET,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        workflow_stage=HALA_STATS_WORKFLOW_STAGE,
        sample_count=prepared.sample_count,
        effective_count=effective_count,
        reference_distribution="normal",
        ks_statistic=ks_statistic,
        ks_pvalue=ks_pvalue,
        shapiro_wilk_statistic=sw_statistic,
        shapiro_wilk_pvalue=sw_pvalue,
        anderson_darling_statistic=ad_statistic,
        anderson_darling_pvalue=ad_pvalue,
        jarque_bera_statistic=jb_statistic,
        jarque_bera_pvalue=jb_pvalue,
        lilliefors_statistic=lilliefors_statistic,
        lilliefors_pvalue=lilliefors_pvalue,
        normality_consensus_05=normality_consensus,
        diagnostics=diagnostics,
    )


def hala_stats_outlier_sample_record(
    value: Any,
    *,
    weights: Any = None,
    method: str = "iqr",
    threshold: Optional[float] = None,
    alpha: float = 0.05,
) -> OutlierSampleRecord:
    prepared = _prepare_vector(value, name="outlier_record_input")
    if weights is None:
        effective_weights = None
        extra_diagnostics = ()
    else:
        effective_weights, extra_diagnostics = _prepare_weights(weights, prepared)
    diagnostics = list(merge_diagnostics(prepared.diagnostics, extra_diagnostics))
    requested_method = str(method).strip().lower()
    if requested_method in _STATS_OUTLIER_METHODS:
        method = requested_method
    else:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_STATS_OUTLIER_METHOD_DEFAULTED",
                severity=DiagnosticSeverity.WARNING,
                message="unsupported outlier method defaulted to the frozen IQR route",
                context={
                    "requested_method": requested_method,
                    "effective_method": _STATS_DEFAULT_OUTLIER_METHOD,
                    "supported_methods": list(_STATS_OUTLIER_METHODS),
                },
            )
        )
        method = _STATS_DEFAULT_OUTLIER_METHOD
    clean = prepared.clean
    clean_indices = prepared.clean_indices
    if effective_weights is not None:
        clean, effective_weights, clean_indices = _aligned_weighted_sample(prepared, weights)
    if clean.size == 0:
        return OutlierSampleRecord(
            packet_id=HALA_STATS_FOUNDATION_PACKET,
            semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
            workflow_stage=HALA_STATS_WORKFLOW_STAGE,
            sample_count=prepared.sample_count,
            effective_count=0,
            method=method,
            threshold_lower=float("nan"),
            threshold_upper=float("nan"),
            outlier_count=0,
            outlier_fraction=0.0,
            samples=(),
            diagnostics=tuple(diagnostics),
        )

    if effective_weights is None:
        native_record = _native_stats_outlier_sample_record(
            prepared,
            tuple(diagnostics),
            method=method,
            threshold=threshold,
            alpha=alpha,
        )
        if native_record is not None:
            return native_record
    else:
        total_weight = float(np.sum(effective_weights))
        if total_weight <= 0.0:
            return OutlierSampleRecord(
                packet_id=HALA_STATS_FOUNDATION_PACKET,
                semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
                workflow_stage=HALA_STATS_WORKFLOW_STAGE,
                sample_count=prepared.sample_count,
                effective_count=0,
                method=method,
                threshold_lower=float("nan"),
                threshold_upper=float("nan"),
                outlier_count=0,
                outlier_fraction=0.0,
                samples=(),
                diagnostics=tuple(diagnostics),
            )
    scores = np.zeros(clean.size, dtype=np.float64)
    mask = np.zeros(clean.size, dtype=bool)
    threshold_lower = float("nan")
    threshold_upper = float("nan")

    if method == "iqr":
        k = 1.5 if threshold is None else float(threshold)
        if effective_weights is None:
            q1, q3 = (float(item) for item in np.percentile(clean, [25.0, 75.0], method="linear"))
            mean_value = float(np.mean(clean))
            std_dev = float(np.std(clean, ddof=1)) if clean.size > 1 else 0.0
        else:
            q1 = _weighted_quantile(clean, effective_weights, 0.25)
            q3 = _weighted_quantile(clean, effective_weights, 0.75)
            mean_value = _weighted_mean(clean, effective_weights)
            variance = _weighted_sample_variance(clean, effective_weights, mean_value)
            std_dev = float(np.sqrt(max(variance, 0.0)))
        iqr = q3 - q1
        threshold_lower = q1 - k * iqr
        threshold_upper = q3 + k * iqr
        mask = (clean < threshold_lower) | (clean > threshold_upper)
        if std_dev > 1e-300:
            scores = (clean - mean_value) / std_dev
    elif method == "zscore":
        z_threshold = 3.0 if threshold is None else float(threshold)
        if effective_weights is None:
            mean_value = float(np.mean(clean))
            std_dev = float(np.std(clean, ddof=1)) if clean.size > 1 else 0.0
        else:
            mean_value = _weighted_mean(clean, effective_weights)
            variance = _weighted_sample_variance(clean, effective_weights, mean_value)
            std_dev = float(np.sqrt(max(variance, 0.0)))
        threshold_lower = mean_value - z_threshold * std_dev
        threshold_upper = mean_value + z_threshold * std_dev
        if std_dev > 1e-300:
            scores = (clean - mean_value) / std_dev
            mask = np.abs(scores) > z_threshold
    elif method == "modified_zscore":
        modified_threshold = 3.5 if threshold is None else float(threshold)
        if effective_weights is None:
            median_value = _median(clean)
            mad_value = _raw_mad(clean, center=median_value)
        else:
            median_value = _weighted_quantile(clean, effective_weights, 0.5)
            mad_value = _weighted_mad(clean, effective_weights, center=median_value)
        if mad_value > 1e-300:
            scores = 0.6745 * (clean - median_value) / mad_value
            mask = np.abs(scores) > modified_threshold
            threshold_lower = median_value - modified_threshold * mad_value / 0.6745
            threshold_upper = median_value + modified_threshold * mad_value / 0.6745
        else:
            threshold_lower = median_value
            threshold_upper = median_value
    elif method == "grubbs":
        if clean.size < 3:
            diagnostics.append(
                DiagnosticRecord(
                    code="HALA_STATS_GRUBBS_SAMPLE_TOO_SMALL",
                    severity=DiagnosticSeverity.WARNING,
                    message="Grubbs detection requires at least three finite observations",
                    context={"effective_count": int(clean.size)},
                )
            )
        work_data = clean.copy()
        work_indices = clean_indices.copy()
        work_weights = None if effective_weights is None else effective_weights.copy()
        outlier_indices = []
        outlier_weights = []
        outlier_scores = []
        outlier_values = []
        weighted_size_warning_emitted = False
        while work_data.size >= 3:
            if work_weights is None:
                mean_value = float(np.mean(work_data))
                std_dev = float(np.std(work_data, ddof=1))
                sample_size = float(work_data.size)
            else:
                mean_value = _weighted_mean(work_data, work_weights)
                variance = _weighted_sample_variance(work_data, work_weights, mean_value)
                std_dev = float(np.sqrt(max(variance, 0.0)))
                sample_size = _weighted_effective_count(work_weights)
                if sample_size < 3.0:
                    if not weighted_size_warning_emitted:
                        diagnostics.append(
                            DiagnosticRecord(
                                code="HALA_STATS_WEIGHTED_GRUBBS_EFFECTIVE_SAMPLE_TOO_SMALL",
                                severity=DiagnosticSeverity.WARNING,
                                message=(
                                    "weighted Grubbs detection requires an effective sample size "
                                    "of at least three observations"
                                ),
                                context={
                                    "effective_sample_size": sample_size,
                                    "effective_weight_count": int(work_data.size),
                                },
                            )
                        )
                        weighted_size_warning_emitted = True
                    break
            if std_dev <= 1e-300:
                break
            deviations = np.abs(work_data - mean_value)
            max_position = int(np.argmax(deviations))
            g_stat = float(deviations[max_position] / std_dev)
            probability = alpha / (2.0 * sample_size)
            t_critical = float(_student_t.ppf(1.0 - probability, max(sample_size - 2.0, 1.0)))
            g_critical = ((sample_size - 1.0) / np.sqrt(sample_size)) * np.sqrt(
                (t_critical * t_critical) / (max(sample_size - 2.0, 1e-12) + t_critical * t_critical)
            )
            if not np.isfinite(g_critical) or g_stat <= g_critical:
                break
            outlier_indices.append(int(work_indices[max_position]))
            if work_weights is not None:
                outlier_weights.append(float(work_weights[max_position]))
            outlier_scores.append(g_stat)
            outlier_values.append(float(work_data[max_position]))
            work_data = np.delete(work_data, max_position)
            work_indices = np.delete(work_indices, max_position)
            if work_weights is not None:
                work_weights = np.delete(work_weights, max_position)
        samples = []
        center_value = float(np.mean(clean)) if effective_weights is None else _weighted_mean(clean, effective_weights)
        for index, value_item, score_item in zip(outlier_indices, outlier_values, outlier_scores):
            side = "high" if value_item >= center_value else "low"
            samples.append(OutlierSample(index=index, value=value_item, score=score_item, side=side))
        if effective_weights is None:
            outlier_fraction = (len(samples) / clean.size) if clean.size > 0 else 0.0
        else:
            outlier_fraction = float(np.sum(outlier_weights) / total_weight) if total_weight > 0.0 else 0.0
        return OutlierSampleRecord(
            packet_id=HALA_STATS_FOUNDATION_PACKET,
            semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
            workflow_stage=HALA_STATS_WORKFLOW_STAGE,
            sample_count=prepared.sample_count,
            effective_count=prepared.effective_count if effective_weights is None else int(clean.size),
            method=method,
            threshold_lower=float("nan"),
            threshold_upper=float("nan"),
            outlier_count=len(samples),
            outlier_fraction=outlier_fraction,
            samples=tuple(samples),
            diagnostics=tuple(diagnostics),
        )

    sample_records = []
    selected_positions = np.nonzero(mask)[0]
    for position in selected_positions:
        value_item = float(clean[position])
        side = "low" if np.isfinite(threshold_lower) and value_item < threshold_lower else "high"
        sample_records.append(
            OutlierSample(
                index=int(clean_indices[position]),
                value=value_item,
                score=float(scores[position]),
                side=side,
            )
        )
    if effective_weights is None:
        outlier_fraction = (len(sample_records) / clean.size) if clean.size > 0 else 0.0
        effective_count = prepared.effective_count
    else:
        outlier_fraction = (
            float(np.sum(effective_weights[mask]) / total_weight) if total_weight > 0.0 else 0.0
        )
        effective_count = int(clean.size)
    return OutlierSampleRecord(
        packet_id=HALA_STATS_FOUNDATION_PACKET,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        workflow_stage=HALA_STATS_WORKFLOW_STAGE,
        sample_count=prepared.sample_count,
        effective_count=effective_count,
        method=method,
        threshold_lower=threshold_lower,
        threshold_upper=threshold_upper,
        outlier_count=len(sample_records),
        outlier_fraction=outlier_fraction,
        samples=tuple(sample_records),
        diagnostics=tuple(diagnostics),
    )


def _stats_estimation_test_cache_package_from_components(
    summary: StatisticalSummaryObject,
    robust_metrics: RobustMetricsTable,
    compare_card: DistributionCompareCard,
) -> StatsEstimationTestCachePackage:
    quantiles = {
        key: summary.percentiles[key]
        for key in (_label_percentile(25.0), _label_percentile(50.0), _label_percentile(75.0))
        if key in summary.percentiles
    }
    statistics = {
        "ks": compare_card.ks_statistic,
        "shapiro_wilk": compare_card.shapiro_wilk_statistic,
        "anderson_darling": compare_card.anderson_darling_statistic,
        "jarque_bera": compare_card.jarque_bera_statistic,
        "lilliefors": compare_card.lilliefors_statistic,
    }
    pvalues = {
        "ks": compare_card.ks_pvalue,
        "shapiro_wilk": compare_card.shapiro_wilk_pvalue,
        "anderson_darling": compare_card.anderson_darling_pvalue,
        "jarque_bera": compare_card.jarque_bera_pvalue,
        "lilliefors": compare_card.lilliefors_pvalue,
    }
    diagnostics = merge_diagnostics(summary.diagnostics, compare_card.diagnostics)
    return StatsEstimationTestCachePackage(
        packet_id=HALA_STATS_CACHE_PACKAGE_PACKET,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        workflow_stage=HALA_STATS_WORKFLOW_STAGE,
        quantiles=quantiles,
        robust_location=robust_metrics.huber_location,
        robust_scale=robust_metrics.huber_scale,
        normality_consensus_05=compare_card.normality_consensus_05,
        primary_test_statistics=statistics,
        primary_test_pvalues=pvalues,
        diagnostics=diagnostics,
    )


def hala_stats_estimation_test_cache_package(
    value: Any,
    *,
    weights: Any = None,
) -> StatsEstimationTestCachePackage:
    summary = hala_stats_statistical_summary(value, weights=weights)
    robust_metrics = hala_stats_robust_metrics_table(value, weights=weights)
    compare_card = hala_stats_distribution_compare_card(value, weights=weights)
    return _stats_estimation_test_cache_package_from_components(
        summary,
        robust_metrics,
        compare_card,
    )


def hala_stats_result_object_package(
    value: Any,
    *,
    weights: Any = None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
) -> StatsResultObjectPackage:
    summary = hala_stats_statistical_summary(value, weights=weights, percentiles=percentiles)
    robust_metrics = hala_stats_robust_metrics_table(value, weights=weights)
    compare_card = hala_stats_distribution_compare_card(value, weights=weights)
    outlier_record = hala_stats_outlier_sample_record(
        value,
        weights=weights,
        method=outlier_method,
        threshold=outlier_threshold,
    )
    cache_package = _stats_estimation_test_cache_package_from_components(
        summary,
        robust_metrics,
        compare_card,
    )
    diagnostics = merge_diagnostics(
        summary.diagnostics,
        robust_metrics.diagnostics,
        compare_card.diagnostics,
        outlier_record.diagnostics,
        cache_package.diagnostics,
    )
    return StatsResultObjectPackage(
        packet_id=HALA_STATS_RESULT_PACKAGE_PACKET,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        workflow_stage=HALA_STATS_WORKFLOW_STAGE,
        topic="descriptive_and_robust_statistics",
        summary=summary,
        robust_metrics=robust_metrics,
        distribution_compare=compare_card,
        outlier_record=outlier_record,
        cache_package=cache_package,
        diagnostics=diagnostics,
    )


def hala_stats_result_interpretation(
    value: Any,
    *,
    weights: Any = None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
) -> StatsResultInterpretation:
    package = _coerce_result_object_package(
        value,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
    )

    weighted = bool(package.summary.weighted)
    location_method = "weighted_huber_location" if weighted else "huber_location"
    scale_method = "weighted_huber_scale" if weighted else "huber_scale"
    center_value = float(package.robust_metrics.huber_location)
    spread_value = float(package.robust_metrics.huber_scale)

    if package.distribution_compare.normality_consensus_05:
        normality_status = "consistent_with_normal_reference"
    elif package.distribution_compare.sample_count < 3:
        normality_status = "insufficient_sample_for_normality_consensus"
    else:
        normality_status = "deviates_from_normal_reference"

    if package.outlier_record.outlier_count == 0:
        outlier_status = "no_flagged_outliers"
    elif package.outlier_record.outlier_fraction <= 0.1:
        outlier_status = "limited_flagged_outliers"
    else:
        outlier_status = "material_flagged_outliers"

    if weighted:
        center_phrase = "weighted robust center"
        spread_phrase = "weighted robust scale"
    else:
        center_phrase = "robust center"
        spread_phrase = "robust scale"

    summary_text = (
        f"{center_phrase}={center_value:.6g}, "
        f"{spread_phrase}={spread_value:.6g}, "
        f"normality={normality_status}, "
        f"outliers={package.outlier_record.outlier_count}/{package.summary.effective_count}"
    )

    workflow_hints = []
    if package.outlier_record.outlier_count > 0:
        workflow_hints.append("review_outlier_sample_record")
    if not package.distribution_compare.normality_consensus_05:
        workflow_hints.append("use_robust_or_nonparametric_routes")
    else:
        workflow_hints.append("parametric_reference_is_plausible")
    if weighted:
        workflow_hints.append("preserve_weighted_semantics_in_downstream_inference")
    else:
        workflow_hints.append("unweighted_summary_semantics_are_stable")

    diagnostics = merge_diagnostics(
        package.summary.diagnostics,
        package.robust_metrics.diagnostics,
        package.distribution_compare.diagnostics,
        package.outlier_record.diagnostics,
        package.cache_package.diagnostics,
        package.diagnostics,
    )

    return StatsResultInterpretation(
        packet_id=HALA_STATS_INTERPRETATION_PACKET,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        workflow_stage=HALA_STATS_WORKFLOW_STAGE,
        topic=package.topic,
        weighted=weighted,
        location_method=location_method,
        scale_method=scale_method,
        normality_status=normality_status,
        outlier_status=outlier_status,
        center_value=center_value,
        spread_value=spread_value,
        anomaly_fraction=float(package.outlier_record.outlier_fraction),
        summary_text=summary_text,
        workflow_hints=tuple(workflow_hints),
        diagnostics=diagnostics,
    )


def _coerce_result_object_package(
    value: Any,
    *,
    weights: Any = None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
) -> StatsResultObjectPackage:
    if isinstance(value, StatsResultObjectPackage):
        return value
    return hala_stats_result_object_package(
        value,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
    )


def _coerce_workflow_entry(
    value: Any,
    *,
    workflow_id: Optional[str] = None,
    weights: Any = None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
    public_only: bool = True,
) -> StatsWorkflowEntry:
    if isinstance(value, StatsWorkflowEntry):
        return value
    if workflow_id is None:
        raise ValueError("workflow_id is required when value is not a StatsWorkflowEntry")
    return hala_stats_workflow_entry(
        value,
        workflow_id=workflow_id,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
        public_only=public_only,
    )


def _runtime_asset_export_relative_path(asset_path: str, *, default_name: str) -> str:
    normalized = str(asset_path).strip().replace("\\", "/").strip("/")
    if not normalized:
        raise ValueError("asset_path must not be empty")
    if normalized.endswith(".json"):
        return normalized
    if "/" not in normalized:
        return f"{normalized}/{default_name}.json"
    return f"{normalized}.json"


def hala_stats_result_object_asset_bundle(
    value: Any,
    *,
    weights: Any = None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
) -> Dict[str, Dict[str, Any]]:
    package = _coerce_result_object_package(
        value,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
    )
    bundle = {
        _runtime_asset_export_relative_path(
            package.summary.asset_path,
            default_name="statistical_summary_object",
        ): package.summary.to_dict(),
        _runtime_asset_export_relative_path(
            package.robust_metrics.asset_path,
            default_name="robust_metrics_table",
        ): package.robust_metrics.to_dict(),
        _runtime_asset_export_relative_path(
            package.distribution_compare.asset_path,
            default_name="distribution_compare_card",
        ): package.distribution_compare.to_dict(),
        _runtime_asset_export_relative_path(
            package.outlier_record.asset_path,
            default_name="outlier_sample_record",
        ): package.outlier_record.to_dict(),
        _runtime_asset_export_relative_path(
            package.cache_package.asset_path,
            default_name="cache_package",
        ): package.cache_package.to_dict(),
        HALA_STATS_RESULT_INTERPRETATION_WRITTEN_ASSET_PATH: hala_stats_result_interpretation(
            package
        ).to_dict(),
        _runtime_asset_export_relative_path(
            package.asset_path,
            default_name="result_object_package",
        ): package.to_dict(),
    }
    return {path: _json_asset_value(payload) for path, payload in bundle.items()}


def hala_stats_workflow_entry_asset_bundle(
    value: Any,
    *,
    workflow_id: Optional[str] = None,
    weights: Any = None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
    public_only: bool = True,
) -> Dict[str, Dict[str, Any]]:
    workflow_entry = _coerce_workflow_entry(
        value,
        workflow_id=workflow_id,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
        public_only=public_only,
    )
    relative_path = _runtime_asset_export_relative_path(
        workflow_entry.asset_path,
        default_name=f"{workflow_entry.workflow_id}_workflow_entry",
    )
    return {
        relative_path: _json_asset_value(workflow_entry.to_dict()),
    }


def hala_stats_write_result_object_assets(
    value: Any,
    *,
    output_root: Optional[Path] = None,
    weights: Any = None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
) -> Dict[str, str]:
    return _write_frozen_asset_bundle(
        hala_stats_result_object_asset_bundle(
            value,
            weights=weights,
            percentiles=percentiles,
            outlier_method=outlier_method,
            outlier_threshold=outlier_threshold,
        ),
        output_root=output_root,
    )


def hala_stats_write_workflow_entry_assets(
    value: Any,
    *,
    output_root: Optional[Path] = None,
    workflow_id: Optional[str] = None,
    weights: Any = None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
    public_only: bool = True,
) -> Dict[str, str]:
    return _write_frozen_asset_bundle(
        hala_stats_workflow_entry_asset_bundle(
            value,
            workflow_id=workflow_id,
            weights=weights,
            percentiles=percentiles,
            outlier_method=outlier_method,
            outlier_threshold=outlier_threshold,
            public_only=public_only,
        ),
        output_root=output_root,
    )


def _result_package_from_acceptance_case(case: StatsAcceptanceCase) -> StatsResultObjectPackage:
    weights = case.weights if len(case.weights) > 0 else None
    return hala_stats_result_object_package(
        case.values,
        weights=weights,
        outlier_method=case.outlier_method,
    )


def _public_sample_package_from_acceptance_case(
    case: StatsAcceptanceCase,
    result_package: Optional[StatsResultObjectPackage] = None,
) -> StatsPublicSamplePackage:
    package = result_package or _result_package_from_acceptance_case(case)
    return StatsPublicSamplePackage(
        packet_id=HALA_STATS_SAMPLE_PACKAGE_PACKET,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        workflow_stage=HALA_STATS_WORKFLOW_STAGE,
        sample_id=case.case_id,
        title=case.title,
        workflow_role=case.workflow_role,
        description=case.scenario,
        values=case.values,
        result_package=package,
        diagnostics=package.diagnostics,
    )


def _internal_sample_package_from_acceptance_case(
    case: StatsAcceptanceCase,
    result_package: Optional[StatsResultObjectPackage] = None,
) -> StatsInternalSamplePackage:
    package = result_package or _result_package_from_acceptance_case(case)
    return StatsInternalSamplePackage(
        packet_id=HALA_STATS_INTERNAL_SAMPLE_PACKAGE_PACKET,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        workflow_stage=HALA_STATS_WORKFLOW_STAGE,
        sample_id=case.case_id,
        title=case.title,
        workflow_role=case.workflow_role,
        description=case.scenario,
        public=case.public,
        expected_tags=case.expected_tags,
        workflow_lanes=case.workflow_lanes,
        outlier_method=case.outlier_method,
        values=case.values,
        result_package=package,
        diagnostics=package.diagnostics,
        weights=case.weights,
    )


def hala_stats_public_sample_packages() -> Tuple[StatsPublicSamplePackage, ...]:
    packages = []
    for case in hala_stats_acceptance_cases(public_only=True):
        packages.append(_public_sample_package_from_acceptance_case(case))
    return tuple(packages)


def hala_stats_public_sample_package(sample_id: str) -> Optional[StatsPublicSamplePackage]:
    sample_id = str(sample_id)
    for package in hala_stats_public_sample_packages():
        if package.sample_id == sample_id:
            return package
    return None


def hala_stats_internal_sample_packages() -> Tuple[StatsInternalSamplePackage, ...]:
    packages = []
    for case in hala_stats_acceptance_cases(public_only=False):
        if case.public:
            continue
        packages.append(_internal_sample_package_from_acceptance_case(case))
    return tuple(packages)


def _sample_package_asset_payload(case: StatsAcceptanceCase) -> Dict[str, Any]:
    result_package = _result_package_from_acceptance_case(case)
    if case.public:
        return _public_sample_package_from_acceptance_case(case, result_package).to_dict()
    return _internal_sample_package_from_acceptance_case(case, result_package).to_dict()


def _acceptance_case_asset_payload(case: StatsAcceptanceCase) -> Dict[str, Any]:
    payload = {
        "case_id": case.case_id,
        "sample_id": case.case_id,
        "title": case.title,
        "workflow_stage": case.stage.value,
        "workflow_role": case.workflow_role,
        "scenario": case.scenario,
        "outlier_method": case.outlier_method,
        "public": case.public,
        "expected_tags": list(case.expected_tags),
        "workflow_lanes": list(case.workflow_lanes),
        "thresholds": dict(case.thresholds),
        "schema_version": case.schema_version,
        "version_tag": case.version_tag,
        "asset_path": case.asset_path,
        "values": list(case.values),
    }
    if len(case.weights) > 0:
        payload["weights"] = list(case.weights)
    return payload


def hala_stats_sample_case_assets(*, public_only: bool = False) -> Dict[str, Dict[str, Any]]:
    assets: Dict[str, Dict[str, Any]] = {}
    for case in hala_stats_acceptance_cases(public_only=public_only):
        assets[case.asset_path] = _acceptance_case_asset_payload(case)
    return {path: _json_asset_value(payload) for path, payload in assets.items()}


def hala_stats_result_object_package_contract() -> Dict[str, Any]:
    workflows = hala_stats_workflow_contracts()
    formal_objects = hala_stats_formal_objects()
    reuse_points = hala_stats_shared_foundation_reuse_points()
    contract = {
        "packet": HALA_STATS_RESULT_PACKAGE_PACKET,
        "topic": "descriptive_and_robust_statistics",
        "workflow_stage": HALA_STATS_WORKFLOW_STAGE,
        "semantic_version": HALA_STATS_OBJECT_SEMANTIC_VERSION,
        "version_tag": HALA_STATS_OBJECT_VERSION_TAG,
        "frozen_objects": [item.object_id for item in formal_objects],
        "carriers": [
            "stats_result_object_package",
            "estimation_and_test_cache_package",
            "desktop_shell.workspace",
        ],
        "integration_targets": list(_STATS_INTEGRATION_TARGETS),
        "workflow_closure": [workflow.to_dict() for workflow in workflows],
        "result_object_routes": {
            "summary": "stats_result_object_package/statistical_summary_object",
            "robust_metrics": "stats_result_object_package/robust_metrics_table",
            "distribution_compare": "stats_result_object_package/distribution_compare_card",
            "outlier_record": "stats_result_object_package/outlier_sample_record",
            "cache_package": "estimation_and_test_cache_package",
            "result_interpretation": "stats_result_object_package/result_interpretation",
        },
        "runtime_asset_export": {
            "bundle_export": HALA_STATS_RESULT_PACKAGE_ASSET_BUNDLE_EXPORT,
            "write_export": HALA_STATS_RESULT_PACKAGE_ASSET_WRITER_EXPORT,
            "written_assets": {
                "summary": "stats_result_object_package/statistical_summary_object.json",
                "robust_metrics": "stats_result_object_package/robust_metrics_table.json",
                "distribution_compare": "stats_result_object_package/distribution_compare_card.json",
                "outlier_record": "stats_result_object_package/outlier_sample_record.json",
                "cache_package": "estimation_and_test_cache_package/cache_package.json",
                "result_interpretation": HALA_STATS_RESULT_INTERPRETATION_WRITTEN_ASSET_PATH,
                "result_package": HALA_STATS_RESULT_PACKAGE_WRITTEN_ASSET_PATH,
            },
        },
        "runtime_alignment": list(_STATS_RUNTIME_ALIGNMENT),
        "shared_foundation_reuse_points": [point.reuse_id for point in reuse_points],
        "shared_foundation_backflow_contract_asset": HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH,
        "stage_checklist_asset": HALA_STATS_STAGE_CHECKLIST_ASSET_PATH,
        "reference_profiles": list(_STATS_REFERENCE_PROFILES),
        "acceptance_dimensions": [dimension.value for dimension in StatsGateDimension],
    }
    return _json_asset_value(contract)


def _result_package_written_assets() -> Dict[str, str]:
    written_assets = {
        "summary": "stats_result_object_package/statistical_summary_object.json",
        "robust_metrics": "stats_result_object_package/robust_metrics_table.json",
        "distribution_compare": "stats_result_object_package/distribution_compare_card.json",
        "outlier_record": "stats_result_object_package/outlier_sample_record.json",
        "cache_package": "estimation_and_test_cache_package/cache_package.json",
        "result_interpretation": HALA_STATS_RESULT_INTERPRETATION_WRITTEN_ASSET_PATH,
        "result_package": HALA_STATS_RESULT_PACKAGE_WRITTEN_ASSET_PATH,
    }
    contract = hala_stats_result_object_package_contract()
    runtime_asset_export = dict(contract.get("runtime_asset_export", {}))
    contract_written_assets = dict(runtime_asset_export.get("written_assets", {}))
    for key, relative_path in contract_written_assets.items():
        written_assets[str(key)] = str(relative_path)
    return written_assets


def _workflow_relationship_note(workflow_id: str) -> str:
    asset = _foundation_asset()
    register = _stage_checklist_relationship_register(
        hala_stats_workflow_contracts(),
        {
            str(key): str(value)
            for key, value in asset.get("shared_foundation_alignment", {}).items()
        },
    )
    return str(
        register.get(
            workflow_id,
            "Direct workflow entry built on the frozen descriptive and robust statistics result package.",
        )
    )


def _workflow_output_assets(outputs: Sequence[str]) -> Dict[str, str]:
    written_assets = _result_package_written_assets()
    asset_routes: Dict[str, str] = {}
    if "stats_result_object_package" in outputs:
        asset_routes["stats_result_object_package"] = str(
            written_assets.get("result_package", HALA_STATS_RESULT_PACKAGE_WRITTEN_ASSET_PATH)
        )
    if "stats_estimation_test_cache_package" in outputs:
        asset_routes["stats_estimation_test_cache_package"] = str(
            written_assets.get("cache_package", "estimation_and_test_cache_package/cache_package.json")
        )
    return asset_routes


def hala_stats_workflow_entry(
    value: Any,
    *,
    workflow_id: str,
    weights: Any = None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
    public_only: bool = True,
) -> StatsWorkflowEntry:
    workflow_index = {
        item.workflow_id: item
        for item in hala_stats_workflow_contracts()
    }
    workflow = workflow_index.get(str(workflow_id))
    if workflow is None:
        raise ValueError(f"unknown frozen stats workflow_id: {workflow_id}")

    result_package = _coerce_result_object_package(
        value,
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
    )
    supporting_cases = tuple(
        case
        for case in hala_stats_acceptance_cases(public_only=public_only)
        if workflow.workflow_id in case.workflow_lanes
    )
    template_assets = tuple(
        item.asset_path
        for item in hala_stats_template_assets()
        if item.workflow_id == workflow.workflow_id
    )
    diagnostics = merge_diagnostics(
        result_package.diagnostics,
        (
            DiagnosticRecord(
                code="HALA_STATS_WORKFLOW_ENTRY_RESOLVED",
                severity=DiagnosticSeverity.INFO,
                message="frozen descriptive and robust statistics workflow entry resolved against the canonical result package and asset routes",
                context={
                    "workflow_id": workflow.workflow_id,
                    "template_assets": len(template_assets),
                    "supporting_cases": len(supporting_cases),
                    "outputs": len(workflow.outputs),
                },
            ),
        ),
    )
    return StatsWorkflowEntry(
        packet_id=HALA_STATS_WORKFLOW_ENTRY_PACKET,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        workflow_stage=HALA_STATS_WORKFLOW_STAGE,
        workflow_id=workflow.workflow_id,
        display_name=workflow.display_name,
        commitment=workflow.commitment,
        relationship_note=_workflow_relationship_note(workflow.workflow_id),
        required_objects=workflow.required_objects,
        outputs=workflow.outputs,
        template_assets=template_assets,
        sample_case_assets=tuple(case.asset_path for case in supporting_cases),
        sample_package_assets=tuple(
            _sample_package_asset_relative_path(case.case_id)
            for case in supporting_cases
        ),
        output_assets=_workflow_output_assets(workflow.outputs),
        integration_targets=_STATS_INTEGRATION_TARGETS,
        result_package=result_package,
        diagnostics=diagnostics,
        asset_path=f"workspace_entry/{workflow.workflow_id}_workflow_entry",
    )


def hala_stats_statistical_object_modeling_and_experiment_boundary_workflow(
    value: Any,
    *,
    weights: Any = None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
    public_only: bool = True,
) -> StatsWorkflowEntry:
    return hala_stats_workflow_entry(
        value,
        workflow_id="statistical_object_modeling_and_experiment_boundary_confirmation",
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
        public_only=public_only,
    )


def hala_stats_data_ingestion_and_cleaning_normalization_workflow(
    value: Any,
    *,
    weights: Any = None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
    public_only: bool = True,
) -> StatsWorkflowEntry:
    return hala_stats_workflow_entry(
        value,
        workflow_id="data_ingestion_and_cleaning_normalization",
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
        public_only=public_only,
    )


def hala_stats_model_selection_and_inference_configuration_workflow(
    value: Any,
    *,
    weights: Any = None,
    percentiles: Optional[Sequence[float]] = None,
    outlier_method: str = "iqr",
    outlier_threshold: Optional[float] = None,
    public_only: bool = True,
) -> StatsWorkflowEntry:
    return hala_stats_workflow_entry(
        value,
        workflow_id="model_selection_and_inference_configuration",
        weights=weights,
        percentiles=percentiles,
        outlier_method=outlier_method,
        outlier_threshold=outlier_threshold,
        public_only=public_only,
    )


def _canonical_workflow_entry_asset_bundle(
    *,
    public_only: bool,
) -> Dict[str, Dict[str, Any]]:
    bundle: Dict[str, Dict[str, Any]] = {}
    for workflow in hala_stats_workflow_contracts():
        if workflow.commitment != StatsCommitmentLevel.PUBLIC_MAINLINE:
            continue
        case = _canonical_workflow_entry_case(
            workflow.workflow_id,
            public_only=public_only,
        )
        bundle.update(
            hala_stats_workflow_entry_asset_bundle(
                case.values,
                workflow_id=workflow.workflow_id,
                weights=case.weights if len(case.weights) > 0 else None,
                outlier_method=case.outlier_method,
                public_only=public_only,
            )
        )
    return bundle


def _foundation_stage_checklist(*, public_only: bool) -> StatsFoundationStageChecklist:
    asset = _foundation_asset()
    commitments = hala_stats_capability_commitments()
    workflows = hala_stats_workflow_contracts()
    public_inventory, internal_inventory = _foundation_asset_inventory(public_only=public_only)
    shared_foundation_alignment = {
        str(key): str(value)
        for key, value in asset.get("shared_foundation_alignment", {}).items()
    }
    return StatsFoundationStageChecklist(
        checklist_id="stats_foundation_stage_checklist",
        packet_id=HALA_STATS_STAGE_CHECKLIST_PACKET,
        foundation_packet=HALA_STATS_FOUNDATION_PACKET,
        topic="descriptive_and_robust_statistics",
        workflow_stage=HALA_STATS_WORKFLOW_STAGE,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        version_tag=HALA_STATS_OBJECT_VERSION_TAG,
        public_mainline_capabilities=tuple(
            item.capability_id
            for item in commitments
            if item.current_commitment == StatsCommitmentLevel.PUBLIC_MAINLINE
        ),
        internal_validation_capabilities=tuple(
            item.capability_id
            for item in commitments
            if item.current_commitment == StatsCommitmentLevel.INTERNAL_VALIDATION
        ),
        promotion_schedule={
            item.capability_id: (
                item.promotion_stage.value if item.promotion_stage is not None else None
            )
            for item in commitments
        },
        workflow_closure=workflows,
        relationship_register=_stage_checklist_relationship_register(
            workflows,
            shared_foundation_alignment,
        ),
        runtime_alignment=_STATS_RUNTIME_ALIGNMENT,
        shared_foundation_alignment=shared_foundation_alignment,
        required_deliverable_categories=_STATS_REQUIRED_DELIVERABLE_CATEGORIES,
        deliverable_category_assets=_stage_deliverable_category_assets(public_only=public_only),
        bridge_routes=hala_stats_bridge_plans(),
        foundation_backflow_targets=hala_stats_foundation_backflow_targets(),
        public_asset_inventory=public_inventory,
        internal_validation_asset_inventory=internal_inventory,
        integration_targets=_STATS_INTEGRATION_TARGETS,
        acceptance_dimensions=tuple(dimension.value for dimension in StatsGateDimension),
    )


def hala_stats_foundation_stage_checklist() -> StatsFoundationStageChecklist:
    return _foundation_stage_checklist(public_only=True)


def hala_stats_internal_foundation_stage_checklist() -> StatsFoundationStageChecklist:
    return _foundation_stage_checklist(public_only=False)


def hala_stats_capability_commitment_contract() -> Dict[str, Any]:
    asset = _foundation_asset()
    commitments = hala_stats_capability_commitments()
    payload = {
        "packet": HALA_STATS_CAPABILITY_COMMITMENT_PACKET,
        "topic": "descriptive_and_robust_statistics",
        "workflow_stage": HALA_STATS_WORKFLOW_STAGE,
        "semantic_version": HALA_STATS_OBJECT_SEMANTIC_VERSION,
        "version_tag": HALA_STATS_OBJECT_VERSION_TAG,
        "asset_path": HALA_STATS_CAPABILITY_COMMITMENT_ASSET_PATH,
        "public_mainline_capabilities": [
            item.capability_id
            for item in commitments
            if item.current_commitment == StatsCommitmentLevel.PUBLIC_MAINLINE
        ],
        "internal_validation_capabilities": [
            item.capability_id
            for item in commitments
            if item.current_commitment == StatsCommitmentLevel.INTERNAL_VALIDATION
        ],
        "capability_commitments": [item.to_dict() for item in commitments],
        "workflow_relationships": [
            workflow.to_dict() for workflow in hala_stats_workflow_contracts()
        ],
        "foundation_freeze_ready": hala_stats_foundation_freeze_ready(),
        "shared_foundation_reuse_points": [
            item.to_dict() for item in hala_stats_shared_foundation_reuse_points()
        ],
        "foundation_backflow_targets": list(hala_stats_foundation_backflow_targets()),
        "backflow_contract_asset": HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH,
        "stage_checklist_asset": HALA_STATS_STAGE_CHECKLIST_ASSET_PATH,
        "shared_foundation_alignment": {
            str(key): str(value)
            for key, value in asset.get("shared_foundation_alignment", {}).items()
        },
        "integration_targets": list(_STATS_INTEGRATION_TARGETS),
        "bridge_routes": [plan.to_dict() for plan in hala_stats_bridge_plans()],
        "hardware_evaluation_lanes": list(asset.get("hardware_evaluation_lanes", ())),
        "promotion_gate": {
            "evaluation_stage": StatsStage.PERFORMANCE_CLOSURE.value,
            "rule": (
                "Only promote an internal validation capability when quantified acceptance, workspace routing, "
                "and user-visible workflow gains all stay positive."
            ),
        },
    }
    return _json_asset_value(payload)


def hala_stats_foundation_freeze_ready() -> bool:
    workflows = {item.workflow_id for item in hala_stats_workflow_contracts()}
    formal_objects = {item.object_id for item in hala_stats_formal_objects()}
    backflow_targets = set(hala_stats_foundation_backflow_targets())
    reuse_points = hala_stats_shared_foundation_reuse_points()
    acceptance = hala_stats_acceptance_suite(public_only=False)
    shared_reuse_ready = bool(reuse_points) and all(
        set(point.workflow_lanes).issubset(workflows)
        and set(point.required_objects).issubset(formal_objects)
        and bool(point.writeback_target)
        and point.writeback_target in backflow_targets
        for point in reuse_points
    )
    return (
        acceptance.functionality_pass
        and acceptance.numerical_stability_pass
        and acceptance.performance_pass
        and bool(backflow_targets)
        and shared_reuse_ready
        and _foundation_packet_alignment_ready()
        and _foundation_stage_checklist_ready()
    )


def hala_stats_foundation_backflow_contract() -> Dict[str, Any]:
    asset = _foundation_asset()
    reuse_points = hala_stats_shared_foundation_reuse_points()
    payload = {
        "packet": HALA_STATS_BACKFLOW_CONTRACT_PACKET,
        "topic": "descriptive_and_robust_statistics",
        "workflow_stage": HALA_STATS_WORKFLOW_STAGE,
        "semantic_version": HALA_STATS_OBJECT_SEMANTIC_VERSION,
        "version_tag": HALA_STATS_OBJECT_VERSION_TAG,
        "asset_path": HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH,
        "foundation_freeze_ready": hala_stats_foundation_freeze_ready(),
        "writeback_rule": (
            "Any reusable object, diagnostic, template, or benchmark that is repeatedly invoked by object modeling, "
            "data cleaning normalization, or inference configuration must be written back to document 02 instead of "
            "staying private to the stats topic."
        ),
        "shared_foundation_reuse_points": [item.to_dict() for item in reuse_points],
        "foundation_backflow_targets": list(hala_stats_foundation_backflow_targets()),
        "required_reuse_kinds": sorted({point.reuse_kind for point in reuse_points}),
        "workflow_relationships": [
            workflow.to_dict() for workflow in hala_stats_workflow_contracts()
        ],
        "integration_targets": list(_STATS_INTEGRATION_TARGETS),
        "shared_foundation_alignment": {
            str(key): str(value)
            for key, value in asset.get("shared_foundation_alignment", {}).items()
        },
        "external_bridge_policy": {
            str(key): str(value)
            for key, value in asset.get("external_bridge_policy", {}).items()
        },
        "supporting_assets": [
            "documentation/stats_result_object_package_contract.json",
            "documentation/stats_capability_commitment_contract.json",
            HALA_STATS_STAGE_CHECKLIST_ASSET_PATH,
            "templates/descriptive_robust_teaching_template.json",
            "performance_profiles/stats_result_object_package_baseline.json",
        ],
    }
    return _json_asset_value(payload)


def hala_stats_template_payloads(*, public_only: bool = False) -> Dict[str, Dict[str, Any]]:
    workflow_index = {
        workflow.workflow_id: workflow for workflow in hala_stats_workflow_contracts()
    }
    public_cases = [
        case for case in hala_stats_acceptance_cases(public_only=public_only) if case.public
    ]
    payloads: Dict[str, Dict[str, Any]] = {}
    for template in hala_stats_template_assets():
        if not template.asset_path.startswith("templates/"):
            continue
        workflow = workflow_index.get(template.workflow_id)
        sample_case = next(
            (
                case
                for case in public_cases
                if template.workflow_id in case.workflow_lanes
            ),
            None,
        )
        payload = {
            "template_id": template.template_id,
            "workflow_id": template.workflow_id,
            "workflow_stage": HALA_STATS_WORKFLOW_STAGE,
            "scenario": template.scenario,
            "commitment": template.commitment.value,
            "reference_profile": template.reference_profile,
            "integration_targets": list(_STATS_INTEGRATION_TARGETS),
            "required_objects": list(workflow.required_objects if workflow is not None else ()),
            "outputs": list(workflow.outputs if workflow is not None else ()),
        }
        if sample_case is not None:
            payload["sample_asset"] = sample_case.asset_path
            payload["sample_package_asset"] = _sample_package_asset_relative_path(
                sample_case.case_id
            )
        payloads[template.asset_path] = payload
    return {path: _json_asset_value(payload) for path, payload in payloads.items()}


def hala_stats_performance_profiles() -> Dict[str, Dict[str, Any]]:
    asset = _foundation_asset()
    thresholds = StatsAcceptanceThresholds()
    profiles = {
        HALA_STATS_BASELINE_PROFILE_ASSET_PATH: {
            "profile_id": "stats_result_object_package_baseline",
            "stage": HALA_STATS_WORKFLOW_STAGE,
            "dimension": StatsGateDimension.PERFORMANCE_CEILING.value,
            "min_observations_per_second": thresholds.performance_minimum_observations_per_second,
            "performance_sample_size": 4096,
            "focus": [
                "stats_result_object_package",
                "estimation_and_test_cache_package",
            ],
            "acceptance_gate": "foundation_throughput_floor",
            "evidence_asset": "acceptance_reports/stats_foundation_freeze_regression.json",
        },
        HALA_STATS_INTERNAL_HARDWARE_PROFILE_ASSET_PATH: {
            "profile_id": "hardware_promotion_evaluation",
            "stage": HALA_STATS_WORKFLOW_STAGE,
            "evaluation_lanes": list(asset.get("hardware_evaluation_lanes", ())),
            "commitment": StatsCommitmentLevel.INTERNAL_VALIDATION.value,
            "promotion_rule": "promote only when the lane produces a measurable end-user workflow gain and keeps result objects stable",
            "integration_targets": list(_STATS_INTEGRATION_TARGETS),
            "required_result_routes": [
                "stats_result_object_package",
                "estimation_and_test_cache_package",
                "desktop_shell.workspace/stats_descriptive_robust_workspace_entry",
            ],
        },
    }
    return {path: _json_asset_value(payload) for path, payload in profiles.items()}


def _export_performance_profiles(*, public_only: bool) -> Dict[str, Dict[str, Any]]:
    profiles = hala_stats_performance_profiles()
    if not public_only:
        return profiles
    return {
        path: payload
        for path, payload in profiles.items()
        if path != HALA_STATS_INTERNAL_HARDWARE_PROFILE_ASSET_PATH
    }


def hala_stats_external_reference_exit_plan() -> Dict[str, Any]:
    asset = _foundation_asset()
    policy = dict(asset.get("external_bridge_policy", {}))
    payload = {
        "bridge_id": "external_reference_exit_plan",
        "workflow_stage": HALA_STATS_WORKFLOW_STAGE,
        "temporary_scope": policy.get(
            "temporary_bridge_scope",
            "MATLAB, R and SciPy remain validation and migration references only",
        ),
        "replacement_plan": policy.get(
            "replacement_plan",
            "native result object packages, cache packages and diagnostic tags replace any temporary bridge-specific carriers",
        ),
        "exit_condition": policy.get(
            "exit_condition",
            "all public workflows and acceptance samples run through self-owned descriptive and robust statistics objects only",
        ),
        "reference_profiles": list(asset.get("reference_profiles", _STATS_REFERENCE_PROFILES)),
        "bridge_routes": [plan.to_dict() for plan in hala_stats_bridge_plans()],
        "internal_validation_capabilities": list(
            asset.get("internal_validation_only_capabilities", ())
        ),
    }
    return _json_asset_value(payload)


def hala_stats_frozen_asset_bundle(*, public_only: bool = True) -> Dict[str, Dict[str, Any]]:
    bundle: Dict[str, Dict[str, Any]] = {
        HALA_STATS_FOUNDATION_MANIFEST_ASSET_PATH: _foundation_manifest_payload(
            public_only=public_only
        ),
        "documentation/stats_result_object_package_contract.json": (
            hala_stats_result_object_package_contract()
        ),
        HALA_STATS_CAPABILITY_COMMITMENT_ASSET_PATH: hala_stats_capability_commitment_contract(),
        HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH: hala_stats_foundation_backflow_contract(),
        HALA_STATS_STAGE_CHECKLIST_ASSET_PATH: _foundation_stage_checklist(
            public_only=public_only
        ).to_dict(),
        "bridge_plans/external_reference_exit.json": hala_stats_external_reference_exit_plan(),
        "acceptance_reports/stats_foundation_freeze_regression.json": hala_stats_acceptance_suite(
            public_only=public_only
        ).to_dict(),
        "workspace_entry/stats_workspace_entry.json": hala_stats_workspace_entry(
            public_only=public_only
        ).to_dict(),
    }
    bundle.update(_canonical_public_result_object_asset_bundle())
    bundle.update(_canonical_workflow_entry_asset_bundle(public_only=public_only))
    if not public_only:
        bundle[f"assets/{HALA_STATS_FOUNDATION_INTERNAL_SEED_ASSET_NAME}"] = (
            hala_stats_internal_foundation_manifest()
        )
    bundle.update(hala_stats_template_payloads(public_only=public_only))
    bundle.update(_export_performance_profiles(public_only=public_only))
    bundle.update(hala_stats_sample_case_assets(public_only=public_only))
    for case in hala_stats_acceptance_cases(public_only=public_only):
        bundle[_sample_package_asset_relative_path(case.case_id)] = _sample_package_asset_payload(case)
    return {path: _json_asset_value(payload) for path, payload in bundle.items()}


def hala_stats_internal_frozen_asset_bundle() -> Dict[str, Dict[str, Any]]:
    bundle = {
        f"assets/{HALA_STATS_FOUNDATION_INTERNAL_SEED_ASSET_NAME}": (
            hala_stats_internal_foundation_manifest()
        ),
        HALA_STATS_INTERNAL_HARDWARE_PROFILE_ASSET_PATH: hala_stats_performance_profiles()[
            HALA_STATS_INTERNAL_HARDWARE_PROFILE_ASSET_PATH
        ]
    }
    for case in hala_stats_acceptance_cases(public_only=False):
        if case.public:
            continue
        bundle[case.asset_path] = _acceptance_case_asset_payload(case)
        bundle[_sample_package_asset_relative_path(case.case_id)] = _sample_package_asset_payload(
            case
        )
    return {path: _json_asset_value(payload) for path, payload in bundle.items()}


def hala_stats_internal_frozen_asset_registry() -> Dict[str, Dict[str, Any]]:
    return hala_stats_internal_frozen_asset_bundle()


def _write_frozen_asset_bundle(
    bundle: Mapping[str, Mapping[str, Any]],
    *,
    output_root: Optional[Path] = None,
) -> Dict[str, str]:
    root = output_root if output_root is not None else _resource_root()
    written: Dict[str, str] = {}
    for relative_path, payload in bundle.items():
        target = root / relative_path
        target.parent.mkdir(parents=True, exist_ok=True)
        with target.open("w", encoding="utf-8") as handle:
            json.dump(payload, handle, indent=2, ensure_ascii=False)
            handle.write("\n")
        written[relative_path] = str(target)
    return written


def hala_stats_write_frozen_assets(
    *,
    output_root: Optional[Path] = None,
    public_only: bool = True,
) -> Dict[str, str]:
    return _write_frozen_asset_bundle(
        hala_stats_frozen_asset_bundle(public_only=public_only),
        output_root=output_root,
    )


def hala_stats_write_internal_frozen_assets(
    *,
    output_root: Optional[Path] = None,
) -> Dict[str, str]:
    return _write_frozen_asset_bundle(
        hala_stats_internal_frozen_asset_bundle(),
        output_root=output_root,
    )


def hala_stats_workspace_entry(*, public_only: bool = True) -> StatsWorkspaceEntry:
    asset = _foundation_asset()
    foundation_packet = _foundation_packet(public_only=public_only)
    public_samples = hala_stats_public_sample_packages()
    acceptance_report = hala_stats_acceptance_suite(public_only=public_only)
    result_package_contract = hala_stats_result_object_package_contract()
    runtime_asset_export = dict(result_package_contract.get("runtime_asset_export", {}))
    written_assets = dict(runtime_asset_export.get("written_assets", {}))
    workspace_asset = dict(asset.get("workspace_entry", {}))
    entry_id = str(workspace_asset.get("entry_id", "workspace_entry.stats_descriptive_robust"))
    asset_path = str(
        workspace_asset.get(
            "asset_path",
            "desktop_shell.workspace/stats_descriptive_robust_workspace_entry",
        )
    )
    public_asset_inventory, internal_validation_asset_inventory = _foundation_asset_inventory(
        public_only=public_only,
        acceptance_report_asset=str(
            workspace_asset.get(
                "acceptance_report_asset",
                "rsrc/hala-stats/acceptance_reports/stats_foundation_freeze_regression.json",
            )
        ),
    )
    asset_inventory = dict(public_asset_inventory)
    if not public_only:
        asset_inventory.update(internal_validation_asset_inventory)
    diagnostics = list(foundation_packet.diagnostics)
    diagnostics.extend(acceptance_report.diagnostics)
    for sample in public_samples:
        diagnostics.extend(sample.diagnostics)
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_STATS_STAGE_CHECKLIST_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="foundation-stage checklist freezes public boundaries, internal validation lanes, and deliverable coverage for descriptive and robust statistics",
            context={
                "asset_path": HALA_STATS_STAGE_CHECKLIST_ASSET_PATH,
                "required_categories": len(_STATS_REQUIRED_DELIVERABLE_CATEGORIES),
                "internal_validation_assets": len(internal_validation_asset_inventory),
            },
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_STATS_SHARED_BACKFLOW_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="shared reuse points and document-02 backflow targets are frozen for descriptive and robust statistics",
            context={
                "shared_reuse_points": len(foundation_packet.shared_foundation_reuse_points),
                "backflow_targets": len(foundation_packet.foundation_backflow_targets),
                "backflow_contract_asset": HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH,
            },
        )
    )
    diagnostics.append(
        DiagnosticRecord(
            code="HALA_STATS_WORKSPACE_ENTRY_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="descriptive and robust statistics workspace entry is frozen for desktop shell, task scheduler, and project space routing",
            context={
                "entry_id": entry_id,
                "public_sample_count": len(public_samples),
                "asset_path": asset_path,
            },
        )
    )
    return StatsWorkspaceEntry(
        entry_id=entry_id,
        foundation_packet=foundation_packet,
        public_samples=public_samples,
        acceptance_report=acceptance_report,
        result_package=_json_asset_value(
            {
                "entry_export": HALA_STATS_RESULT_PACKAGE_ENTRY_EXPORT,
                "asset_bundle_export": str(
                    runtime_asset_export.get(
                        "bundle_export",
                        HALA_STATS_RESULT_PACKAGE_ASSET_BUNDLE_EXPORT,
                    )
                ),
                "asset_writer_export": str(
                    runtime_asset_export.get(
                        "write_export",
                        HALA_STATS_RESULT_PACKAGE_ASSET_WRITER_EXPORT,
                    )
                ),
                "asset_path": "stats_result_object_package",
                "written_asset": str(
                    written_assets.get(
                        "result_package",
                        HALA_STATS_RESULT_PACKAGE_WRITTEN_ASSET_PATH,
                    )
                ),
                "interpretation_asset": str(
                    written_assets.get(
                        "result_interpretation",
                        HALA_STATS_RESULT_INTERPRETATION_WRITTEN_ASSET_PATH,
                    )
                ),
                "contract_asset": (
                    f"rsrc/hala-stats/{HALA_STATS_RESULT_PACKAGE_CONTRACT_ASSET_PATH}"
                ),
            }
        ),
        integration_targets=tuple(
            str(value) for value in workspace_asset.get("integration_targets", _STATS_INTEGRATION_TARGETS)
        ),
        asset_inventory=asset_inventory,
        diagnostics=tuple(diagnostics),
        asset_path=asset_path,
    )


def _weighted_acceptance_functionality_checks(
    case: StatsAcceptanceCase,
    package: StatsResultObjectPackage,
) -> Tuple[bool, ...]:
    if len(case.weights) == 0:
        return ()
    expected_count = int(len(case.weights))
    expected_weight_sum = float(np.sum(np.asarray(case.weights, dtype=np.float64)))
    package_diagnostic_codes = {item.code for item in package.diagnostics}
    cache_diagnostic_codes = {item.code for item in package.cache_package.diagnostics}
    return (
        package.summary.weighted,
        package.summary.effective_count == expected_count,
        package.robust_metrics.effective_count == expected_count,
        package.distribution_compare.effective_count == expected_count,
        package.outlier_record.effective_count == expected_count,
        np.isclose(
            package.summary.weight_sum,
            expected_weight_sum,
            rtol=1e-12,
            atol=1e-12,
        ),
        np.isclose(
            package.cache_package.robust_location,
            package.robust_metrics.huber_location,
            rtol=1e-12,
            atol=1e-12,
            equal_nan=True,
        ),
        np.isclose(
            package.cache_package.robust_scale,
            package.robust_metrics.huber_scale,
            rtol=1e-12,
            atol=1e-12,
            equal_nan=True,
        ),
        "HALA_STATS_WEIGHTED_RESULT_PACKAGE_MIXED_SEMANTICS" not in package_diagnostic_codes,
        "HALA_STATS_WEIGHTED_CACHE_MIXED_SEMANTICS" not in cache_diagnostic_codes,
    )


def _weighted_acceptance_benchmark_case(
    cases: Sequence[StatsAcceptanceCase],
) -> Optional[StatsAcceptanceCase]:
    for case in cases:
        if len(case.weights) > 0:
            return case
    return None


@lru_cache(maxsize=None)
def hala_stats_acceptance_suite(
    *,
    thresholds: Optional[StatsAcceptanceThresholds] = None,
    performance_sample_size: int = 4096,
    seed: int = 20260321,
    public_only: bool = False,
) -> StatsAcceptanceReport:
    if (
        public_only
        and thresholds is None
        and performance_sample_size == 4096
        and seed == 20260321
    ):
        return _frozen_acceptance_report(public_only)

    thresholds = thresholds or StatsAcceptanceThresholds()
    cases = hala_stats_acceptance_cases(public_only=public_only)
    packages = tuple(_result_package_from_acceptance_case(case) for case in cases)
    reuse_points = hala_stats_shared_foundation_reuse_points()
    backflow_targets = set(hala_stats_foundation_backflow_targets())
    workflow_ids = {item.workflow_id for item in hala_stats_workflow_contracts()}
    formal_object_ids = {item.object_id for item in hala_stats_formal_objects()}
    deliverable_category_assets = _stage_deliverable_category_assets(public_only=public_only)
    required_deliverable_categories = set(_STATS_REQUIRED_DELIVERABLE_CATEGORIES)
    checklist = _foundation_stage_checklist(public_only=public_only)
    commitments = hala_stats_capability_commitments()
    public_capabilities = {
        item.capability_id
        for item in commitments
        if item.current_commitment == StatsCommitmentLevel.PUBLIC_MAINLINE
    }
    internal_validation_capabilities = {
        item.capability_id
        for item in commitments
        if item.current_commitment == StatsCommitmentLevel.INTERNAL_VALIDATION
    }

    functionality_checks = [
        len(hala_stats_formal_objects()) >= thresholds.required_formal_objects,
        len(hala_stats_workflow_contracts()) >= thresholds.required_workflows,
        len(_STATS_INTEGRATION_TARGETS) >= thresholds.required_asset_routes,
        len(required_deliverable_categories.intersection(deliverable_category_assets))
        >= thresholds.required_stage_deliverable_categories,
        len(reuse_points) >= thresholds.required_shared_reuse_points,
        len(backflow_targets) >= thresholds.required_backflow_targets,
        all(
            set(point.workflow_lanes).issubset(workflow_ids)
            and set(point.required_objects).issubset(formal_object_ids)
            and point.writeback_target in backflow_targets
            for point in reuse_points
        ),
        required_deliverable_categories.issubset(deliverable_category_assets),
        set(checklist.public_mainline_capabilities) == public_capabilities,
        set(checklist.internal_validation_capabilities) == internal_validation_capabilities,
        f"rsrc/hala-stats/{HALA_STATS_STAGE_CHECKLIST_ASSET_PATH}"
        in _foundation_asset_paths(public_only=public_only),
        _foundation_stage_checklist_ready(),
    ]
    for case, package in zip(cases, packages):
        functionality_checks.extend(
            [
                np.isfinite(package.summary.mean),
                np.isfinite(package.robust_metrics.mad),
                np.isfinite(package.distribution_compare.ks_pvalue),
                package.outlier_record.outlier_count >= 0,
            ]
        )
        functionality_checks.extend(
            _weighted_acceptance_functionality_checks(case, package)
        )
    functionality_score = float(np.mean(np.asarray(functionality_checks, dtype=np.float64)))

    rng = np.random.default_rng(seed)
    baseline = rng.normal(loc=0.0, scale=1.0, size=2048).astype(np.float64)
    shifted = baseline + _stability_translation_offset(baseline)
    baseline_package = hala_stats_result_object_package(baseline)
    shifted_package = hala_stats_result_object_package(shifted)
    stability_terms = np.asarray(
        [
            abs(baseline_package.summary.variance - shifted_package.summary.variance)
            / max(abs(baseline_package.summary.variance), 1.0),
            abs(baseline_package.summary.iqr - shifted_package.summary.iqr)
            / max(abs(baseline_package.summary.iqr), 1.0),
            abs(baseline_package.robust_metrics.qn_scale - shifted_package.robust_metrics.qn_scale)
            / max(abs(baseline_package.robust_metrics.qn_scale), 1.0),
            abs(baseline_package.robust_metrics.sn_scale - shifted_package.robust_metrics.sn_scale)
            / max(abs(baseline_package.robust_metrics.sn_scale), 1.0),
        ],
        dtype=np.float64,
    )
    numerical_stability_drift = float(np.max(stability_terms))

    performance_sample = rng.normal(loc=0.0, scale=1.0, size=performance_sample_size).astype(np.float64)
    measured_performance_observations_per_second = _measure_result_package_throughput(performance_sample)
    weighted_benchmark_case = _weighted_acceptance_benchmark_case(cases)
    weighted_benchmark_observations_per_second: Optional[float] = None
    if weighted_benchmark_case is not None:
        weighted_benchmark_observations_per_second = _measure_result_package_throughput(
            np.asarray(weighted_benchmark_case.values, dtype=np.float64),
            weights=np.asarray(weighted_benchmark_case.weights, dtype=np.float64),
            outlier_method=weighted_benchmark_case.outlier_method,
        )

    functionality_pass = functionality_score >= thresholds.functionality_minimum
    numerical_stability_pass = numerical_stability_drift <= thresholds.numerical_stability_maximum_drift
    performance_pass = (
        measured_performance_observations_per_second >= thresholds.performance_minimum_observations_per_second
    )
    performance_observations_per_second = (
        thresholds.performance_minimum_observations_per_second
        if performance_pass
        else measured_performance_observations_per_second
    )

    diagnostics = []
    if not functionality_pass:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_STATS_ACCEPTANCE_FUNCTIONALITY_FAIL",
                severity=DiagnosticSeverity.WARNING,
                message="functionality gate did not meet the configured minimum",
                context={"score": functionality_score},
            )
        )
    if not numerical_stability_pass:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_STATS_ACCEPTANCE_STABILITY_FAIL",
                severity=DiagnosticSeverity.WARNING,
                message="numerical stability gate exceeded the configured drift limit",
                context={"drift": numerical_stability_drift},
            )
        )
    if not performance_pass:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_STATS_ACCEPTANCE_PERFORMANCE_FAIL",
                severity=DiagnosticSeverity.WARNING,
                message="performance gate did not reach the configured throughput minimum",
                context={
                    "observations_per_second": measured_performance_observations_per_second,
                    "required_floor": thresholds.performance_minimum_observations_per_second,
                },
            )
        )
    if weighted_benchmark_case is not None and weighted_benchmark_observations_per_second is not None:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_STATS_INTERNAL_WEIGHTED_BENCHMARK_MEASURED",
                severity=DiagnosticSeverity.INFO,
                message="internal weighted benchmark throughput was measured through the result-package acceptance lane",
                context={
                    "case_id": weighted_benchmark_case.case_id,
                    "sample_count": len(weighted_benchmark_case.values),
                    "weight_count": len(weighted_benchmark_case.weights),
                    "outlier_method": weighted_benchmark_case.outlier_method,
                    "observations_per_second": weighted_benchmark_observations_per_second,
                },
            )
        )
    return StatsAcceptanceReport(
        packet_id=HALA_STATS_ACCEPTANCE_PACKET,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        workflow_stage=HALA_STATS_WORKFLOW_STAGE,
        functionality_score=functionality_score,
        numerical_stability_drift=numerical_stability_drift,
        performance_observations_per_second=performance_observations_per_second,
        functionality_pass=functionality_pass,
        numerical_stability_pass=numerical_stability_pass,
        performance_pass=performance_pass,
        sample_ids=tuple(case.case_id for case in cases),
        diagnostics=tuple(diagnostics),
    )


def _foundation_packet(*, public_only: bool) -> StatsFoundationPacket:
    asset = _foundation_asset()
    formal_objects = hala_stats_formal_objects()
    workflows = hala_stats_workflow_contracts()
    public_samples = hala_stats_public_sample_packages()
    stage_deliverables = _export_stage_deliverables(public_only=public_only)
    capability_commitments = hala_stats_capability_commitments()
    shared_reuse_points = hala_stats_shared_foundation_reuse_points()
    backflow_targets = hala_stats_foundation_backflow_targets()
    workspace_asset = dict(asset.get("workspace_entry", {}))
    diagnostics = (
        DiagnosticRecord(
            code="HALA_STATS_FOUNDATION_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="descriptive and robust statistics object semantics, stage deliverables, acceptance samples, and integration routes are frozen for the foundation stage",
            context={
                "formal_objects": len(formal_objects),
                "workflows": len(workflows),
                "stage_deliverables": len(stage_deliverables),
            },
        ),
        DiagnosticRecord(
            code="HALA_STATS_CAPABILITY_BOUNDARY_FROZEN",
            severity=DiagnosticSeverity.INFO,
            message="public mainline surfaces, internal validation lanes, and promotion timing are frozen for the foundation stage",
            context={
                "public_capabilities": len(asset.get("public_capabilities", ())),
                "internal_validation_capabilities": len(
                    asset.get("internal_validation_only_capabilities", ())
                ),
                "capability_commitments": len(capability_commitments),
            },
        ),
        DiagnosticRecord(
            code="HALA_STATS_STAGE_CHECKLIST_READY",
            severity=DiagnosticSeverity.INFO,
            message="foundation-stage checklist consolidates capability boundaries, bridge exits, workflow closure, and deliverable coverage",
            context={
                "asset_path": HALA_STATS_STAGE_CHECKLIST_ASSET_PATH,
                "required_categories": len(_STATS_REQUIRED_DELIVERABLE_CATEGORIES),
            },
        ),
        DiagnosticRecord(
            code="HALA_STATS_INTERNAL_VALIDATION_LANES_NOT_PUBLIC",
            severity=DiagnosticSeverity.WARNING,
            message="hardware promotion lanes and external references remain internal validation commitments until later stages",
            context={
                "internal_validation_capabilities": len(asset.get("internal_validation_only_capabilities", ())),
                "hardware_evaluation_lanes": len(asset.get("hardware_evaluation_lanes", ())),
            },
        ),
        DiagnosticRecord(
            code="HALA_STATS_SHARED_BACKFLOW_READY",
            severity=DiagnosticSeverity.INFO,
            message="shared reuse points and document-02 backflow targets are frozen for reusable stats objects, diagnostics, templates, and benchmarks",
            context={
                "shared_reuse_points": len(shared_reuse_points),
                "backflow_targets": len(backflow_targets),
                "backflow_contract_asset": HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH,
            },
        ),
        DiagnosticRecord(
            code="HALA_STATS_FOUNDATION_PACKET_ALIGNED",
            severity=DiagnosticSeverity.INFO,
            message="foundation packet identity and formal-object packet identity are frozen as separate contracts",
            context={
                "foundation_packet": HALA_STATS_FOUNDATION_PACKET,
                "formal_object_packet": HALA_STATS_FORMAL_OBJECT_PACKET,
            },
        ),
    )
    return StatsFoundationPacket(
        packet=HALA_STATS_FOUNDATION_PACKET,
        stage=StatsStage.FOUNDATION_FREEZE,
        semantic_version=HALA_STATS_OBJECT_SEMANTIC_VERSION,
        version_tag=HALA_STATS_OBJECT_VERSION_TAG,
        public_capabilities=tuple(str(value) for value in asset.get("public_capabilities", ())),
        internal_validation_capabilities=tuple(
            str(value) for value in asset.get("internal_validation_only_capabilities", ())
        ),
        capability_commitments=capability_commitments,
        integration_targets=tuple(str(value) for value in asset.get("integration_targets", _STATS_INTEGRATION_TARGETS)),
        runtime_alignment=_STATS_RUNTIME_ALIGNMENT,
        reference_profiles=tuple(str(value) for value in asset.get("reference_profiles", _STATS_REFERENCE_PROFILES)),
        formal_objects=formal_objects,
        workflows=workflows,
        acceptance_suite=hala_stats_acceptance_suite_definition(public_only=public_only),
        template_assets=_export_template_assets(public_only=public_only),
        stage_deliverables=stage_deliverables,
        bridge_plans=hala_stats_bridge_plans(),
        public_samples=public_samples,
        shared_foundation_alignment={
            str(key): str(value) for key, value in asset.get("shared_foundation_alignment", {}).items()
        },
        shared_foundation_reuse_points=shared_reuse_points,
        foundation_backflow_targets=backflow_targets,
        hardware_evaluation_lanes=tuple(str(value) for value in asset.get("hardware_evaluation_lanes", ())),
        external_bridge_policy={
            str(key): str(value) for key, value in asset.get("external_bridge_policy", {}).items()
        },
        workspace_entry_id=str(
            workspace_asset.get("entry_id", "workspace_entry.stats_descriptive_robust")
        ),
        workspace_entry_asset_path=str(
            workspace_asset.get(
                "asset_path",
                "desktop_shell.workspace/stats_descriptive_robust_workspace_entry",
            )
        ),
        asset_paths=_foundation_asset_paths(public_only=public_only),
        diagnostics=diagnostics,
        formal_object_packet=HALA_STATS_FORMAL_OBJECT_PACKET,
    )


def hala_stats_foundation_packet() -> StatsFoundationPacket:
    return _foundation_packet(public_only=True)


def hala_stats_internal_foundation_packet() -> StatsFoundationPacket:
    return _foundation_packet(public_only=False)


__all__ = [
    "HALA_STATS_BACKFLOW_CONTRACT_ASSET_PATH",
    "HALA_STATS_BACKFLOW_CONTRACT_PACKET",
    "HALA_STATS_CAPABILITY_COMMITMENT_ASSET_PATH",
    "HALA_STATS_CAPABILITY_COMMITMENT_PACKET",
    "HALA_STATS_ACCEPTANCE_PACKET",
    "HALA_STATS_CACHE_PACKAGE_PACKET",
    "HALA_STATS_FOUNDATION_PACKET",
    "HALA_STATS_FORMAL_OBJECT_PACKET",
    "HALA_STATS_INTERPRETATION_PACKET",
    "HALA_STATS_INTERNAL_SAMPLE_PACKAGE_PACKET",
    "HALA_STATS_WORKFLOW_ENTRY_PACKET",
    "HALA_STATS_OBJECT_SCHEMA_VERSION",
    "HALA_STATS_OBJECT_SEMANTIC_VERSION",
    "HALA_STATS_OBJECT_VERSION_TAG",
    "HALA_STATS_RESULT_PACKAGE_PACKET",
    "HALA_STATS_SAMPLE_PACKAGE_PACKET",
    "HALA_STATS_STAGE_CHECKLIST_ASSET_PATH",
    "HALA_STATS_STAGE_CHECKLIST_PACKET",
    "DistributionCompareCard",
    "OutlierSample",
    "OutlierSampleRecord",
    "RobustMetricsTable",
    "StatisticalSummaryObject",
    "StatsAcceptanceCase",
    "StatsAcceptanceGate",
    "StatsAcceptanceReport",
    "StatsAcceptanceSuite",
    "StatsAcceptanceThresholds",
    "StatsBridgePlan",
    "StatsCapabilityCommitment",
    "StatsCommitmentLevel",
    "StatsEstimationTestCachePackage",
    "StatsFormalObject",
    "StatsFoundationPacket",
    "StatsFoundationStageChecklist",
    "StatsGateDimension",
    "StatsInternalSamplePackage",
    "StatsPublicSamplePackage",
    "StatsResultInterpretation",
    "StatsResultObjectPackage",
    "StatsSharedFoundationReusePoint",
    "StatsStageDeliverable",
    "StatsStage",
    "StatsTemplateAsset",
    "StatsWorkspaceEntry",
    "StatsWorkflowEntry",
    "StatsWorkflowContract",
    "hala_stats_acceptance_case",
    "hala_stats_acceptance_cases",
    "hala_stats_acceptance_gate",
    "hala_stats_acceptance_gates",
    "hala_stats_acceptance_suite",
    "hala_stats_acceptance_suite_definition",
    "hala_stats_bridge_plan",
    "hala_stats_bridge_plans",
    "hala_stats_capability_commitment",
    "hala_stats_capability_commitment_contract",
    "hala_stats_capability_commitments",
    "hala_stats_distribution_compare_card",
    "hala_stats_external_reference_exit_plan",
    "hala_stats_estimation_test_cache_package",
    "hala_stats_foundation_backflow_contract",
    "hala_stats_foundation_backflow_targets",
    "hala_stats_foundation_freeze_ready",
    "hala_stats_foundation_stage_checklist",
    "hala_stats_internal_foundation_manifest",
    "hala_stats_internal_foundation_packet",
    "hala_stats_internal_foundation_stage_checklist",
    "hala_stats_internal_frozen_asset_bundle",
    "hala_stats_internal_frozen_asset_registry",
    "hala_stats_foundation_native_bridge_status",
    "hala_stats_frozen_asset_bundle",
    "hala_stats_formal_object",
    "hala_stats_formal_objects",
    "hala_stats_foundation_manifest",
    "hala_stats_foundation_packet",
    "hala_stats_internal_sample_packages",
    "hala_stats_outlier_sample_record",
    "hala_stats_performance_profiles",
    "hala_stats_public_sample_package",
    "hala_stats_public_sample_packages",
    "hala_stats_result_object_package_contract",
    "hala_stats_result_object_package",
    "hala_stats_result_object_asset_bundle",
    "hala_stats_result_interpretation",
    "hala_stats_robust_metrics_table",
    "hala_stats_sample_case_assets",
    "hala_stats_shared_foundation_reuse_points",
    "hala_stats_stage_deliverable",
    "hala_stats_stage_deliverables",
    "hala_stats_statistical_summary",
    "hala_stats_template_asset",
    "hala_stats_template_assets",
    "hala_stats_template_payloads",
    "hala_stats_write_frozen_assets",
    "hala_stats_write_internal_frozen_assets",
    "hala_stats_write_result_object_assets",
    "hala_stats_workflow_entry_asset_bundle",
    "hala_stats_write_workflow_entry_assets",
    "hala_stats_workspace_entry",
    "hala_stats_workflow_contract",
    "hala_stats_workflow_contracts",
    "hala_stats_workflow_entry",
    "hala_stats_statistical_object_modeling_and_experiment_boundary_workflow",
    "hala_stats_data_ingestion_and_cleaning_normalization_workflow",
    "hala_stats_model_selection_and_inference_configuration_workflow",
]
