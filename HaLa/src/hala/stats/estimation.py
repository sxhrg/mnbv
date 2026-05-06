"""Parameter estimation helpers for HaLa statistics Topic 03."""

from __future__ import annotations

import ctypes
from dataclasses import dataclass
from functools import lru_cache
import math
from typing import Any, Callable, Optional, Sequence, Tuple, Union

import numpy as np

from hala.stats.distributions import (
    beta as _beta_dist,
    chi2 as _chi2,
    norm as _norm,
    t as _student_t,
)


ArrayLike = Union[Sequence[float], np.ndarray]
StatisticLike = Union[str, Callable[[np.ndarray], float]]
_MIN_POSITIVE = 1.0e-12
_HALA_NATIVE_F64 = 1
_HALA_NATIVE_MAX_NDIM = 32


@dataclass
class EstimateResult:
    """Point-estimate record for a fitted distribution family."""

    family: str
    method: str
    parameter_names: Tuple[str, ...]
    estimates: np.ndarray
    std_errors: np.ndarray
    loglikelihood: float
    aic: float
    bic: float
    converged: bool = True
    iterations: int = 0
    gradient_norm: float = 0.0

    def __post_init__(self) -> None:
        self.estimates = np.asarray(self.estimates, dtype=float)
        self.std_errors = np.asarray(self.std_errors, dtype=float)
        if self.estimates.ndim != 1:
            raise ValueError("estimates must be one-dimensional")
        if self.std_errors.shape != self.estimates.shape:
            raise ValueError("std_errors must match estimates")
        if len(self.parameter_names) != self.estimates.size:
            raise ValueError("parameter_names must match estimates")

    def as_dict(self) -> dict:
        return {
            name: float(value)
            for name, value in zip(self.parameter_names, self.estimates)
        }

    def confidence_interval(
        self,
        param_index: int = 0,
        confidence: float = 0.95,
    ) -> "ConfidenceInterval":
        return ci_wald(
            estimate=float(self.estimates[param_index]),
            std_error=float(self.std_errors[param_index]),
            confidence=confidence,
            param_index=param_index,
            parameter_name=self.parameter_names[param_index],
        )


@dataclass
class ConfidenceInterval:
    """Scalar confidence interval carrier."""

    lower: float
    upper: float
    confidence: float
    point_estimate: float
    method: str
    param_index: int = 0
    parameter_name: str = ""


@dataclass
class BootstrapResult:
    """Bootstrap summary."""

    estimate: float
    std_error: float
    bias: float
    samples: np.ndarray
    statistic_name: str

    def __post_init__(self) -> None:
        self.samples = np.asarray(self.samples, dtype=float)


@dataclass
class JackknifeResult:
    """Jackknife summary."""

    estimate: float
    std_error: float
    bias: float
    leave_one_out: np.ndarray
    statistic_name: str

    def __post_init__(self) -> None:
        self.leave_one_out = np.asarray(self.leave_one_out, dtype=float)


_NATIVE_FAMILY_CODES = {
    "normal": 0,
    "uniform": 1,
    "exponential": 2,
    "gamma": 3,
    "beta": 4,
    "poisson": 8,
    "lognormal": 10,
    "weibull": 11,
    "cauchy": 12,
    "laplace": 13,
    "pareto": 14,
    "bernoulli": 30,
}
_NATIVE_PARAMETER_NAMES = {
    "normal": ("mu", "sigma"),
    "uniform": ("low", "high"),
    "exponential": ("rate",),
    "gamma": ("alpha", "beta"),
    "beta": ("alpha", "beta"),
    "poisson": ("lambda",),
    "lognormal": ("mu", "sigma"),
    "weibull": ("k", "lambda"),
    "cauchy": ("x0", "gamma"),
    "laplace": ("mu", "b"),
    "pareto": ("alpha", "xm"),
    "bernoulli": ("p",),
}
_NATIVE_KDE_KERNEL_CODES = {
    "gaussian": 0,
    "epanechnikov": 1,
    "triangular": 2,
    "biweight": 3,
    "cosine": 4,
    "tophat": 5,
}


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


class _HalaEstimateRecord(ctypes.Structure):
    _fields_ = [
        ("estimates", ctypes.c_double * 8),
        ("std_errors", ctypes.c_double * 8),
        ("n_params", ctypes.c_int32),
        ("loglikelihood", ctypes.c_double),
        ("aic", ctypes.c_double),
        ("bic", ctypes.c_double),
        ("converged", ctypes.c_int32),
        ("iterations", ctypes.c_int32),
        ("gradient_norm", ctypes.c_double),
        ("method", ctypes.c_int32),
    ]


class _HalaCi(ctypes.Structure):
    _fields_ = [
        ("lower", ctypes.c_double),
        ("upper", ctypes.c_double),
        ("confidence", ctypes.c_double),
        ("point_estimate", ctypes.c_double),
        ("method", ctypes.c_int32),
        ("param_index", ctypes.c_int32),
    ]


class _HalaBootstrapResultNative(ctypes.Structure):
    _fields_ = [
        ("estimate", ctypes.c_double),
        ("std_error", ctypes.c_double),
        ("bias", ctypes.c_double),
        ("samples", ctypes.POINTER(ctypes.c_double)),
        ("n_samples", ctypes.c_int32),
    ]


class _HalaJackknifeResultNative(ctypes.Structure):
    _fields_ = [
        ("estimate", ctypes.c_double),
        ("std_error", ctypes.c_double),
        ("bias", ctypes.c_double),
    ]


class _HalaKde(ctypes.Structure):
    _fields_ = [
        ("data", _HalaArrayPtr),
        ("bandwidth", ctypes.c_double),
        ("kernel", ctypes.c_int32),
        ("n", ctypes.c_int64),
    ]


def _configure_estimation_native_bridge(lib: Any) -> Optional[Any]:
    if getattr(lib, "_hala_stats_estimation_bridge_unavailable", False):
        return None
    if getattr(lib, "_hala_stats_estimation_signatures_ready", False):
        return lib
    if not hasattr(lib, "hala_array_from_data") or not hasattr(lib, "hala_array_decref"):
        setattr(lib, "_hala_stats_estimation_bridge_unavailable", True)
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
            "mle_fit": hasattr(lib, "hala_mle_fit"),
            "mom_fit": hasattr(lib, "hala_mom_fit"),
            "lmom_fit": hasattr(lib, "hala_lmom_fit"),
            "lmoments": hasattr(lib, "hala_lmoments"),
            "ci_wald": hasattr(lib, "hala_ci_wald"),
            "ci_mean": hasattr(lib, "hala_ci_mean"),
            "ci_variance": hasattr(lib, "hala_ci_variance"),
            "ci_mean_diff": hasattr(lib, "hala_ci_mean_diff"),
            "ci_wilson": hasattr(lib, "hala_ci_wilson"),
            "ci_clopper_pearson": hasattr(lib, "hala_ci_clopper_pearson"),
            "ci_jeffreys": hasattr(lib, "hala_ci_jeffreys"),
            "bootstrap_mean": hasattr(lib, "hala_bootstrap_mean"),
            "bootstrap_median": hasattr(lib, "hala_bootstrap_median"),
            "bootstrap_var": hasattr(lib, "hala_bootstrap_var"),
            "bootstrap_free": hasattr(lib, "hala_bootstrap_result_free"),
            "jackknife_mean": hasattr(lib, "hala_jackknife_mean"),
            "jackknife_var": hasattr(lib, "hala_jackknife_var"),
            "silverman": hasattr(lib, "hala_kde_bandwidth_silverman"),
            "scott": hasattr(lib, "hala_kde_bandwidth_scott"),
            "kde_create": hasattr(lib, "hala_kde_create"),
            "kde_pdf_array": hasattr(lib, "hala_kde_pdf_array"),
        }

        if capabilities["mle_fit"]:
            lib.hala_mle_fit.argtypes = [
                ctypes.c_int32,
                _HalaArrayPtr,
                ctypes.POINTER(ctypes.c_double),
                ctypes.c_int32,
                ctypes.c_double,
            ]
            lib.hala_mle_fit.restype = _HalaEstimateRecord
        if capabilities["mom_fit"]:
            lib.hala_mom_fit.argtypes = [ctypes.c_int32, _HalaArrayPtr]
            lib.hala_mom_fit.restype = _HalaEstimateRecord
        if capabilities["lmom_fit"]:
            lib.hala_lmom_fit.argtypes = [ctypes.c_int32, _HalaArrayPtr]
            lib.hala_lmom_fit.restype = _HalaEstimateRecord
        if capabilities["lmoments"]:
            lib.hala_lmoments.argtypes = [
                _HalaArrayPtr,
                ctypes.POINTER(ctypes.c_double),
                ctypes.POINTER(ctypes.c_double),
                ctypes.POINTER(ctypes.c_double),
                ctypes.POINTER(ctypes.c_double),
            ]
            lib.hala_lmoments.restype = None
        if capabilities["ci_wald"]:
            lib.hala_ci_wald.argtypes = [ctypes.c_double, ctypes.c_double, ctypes.c_double]
            lib.hala_ci_wald.restype = _HalaCi
        if capabilities["ci_mean"]:
            lib.hala_ci_mean.argtypes = [_HalaArrayPtr, ctypes.c_double]
            lib.hala_ci_mean.restype = _HalaCi
        if capabilities["ci_variance"]:
            lib.hala_ci_variance.argtypes = [_HalaArrayPtr, ctypes.c_double]
            lib.hala_ci_variance.restype = _HalaCi
        if capabilities["ci_mean_diff"]:
            lib.hala_ci_mean_diff.argtypes = [_HalaArrayPtr, _HalaArrayPtr, ctypes.c_double]
            lib.hala_ci_mean_diff.restype = _HalaCi
        if capabilities["ci_wilson"]:
            lib.hala_ci_wilson.argtypes = [ctypes.c_int32, ctypes.c_int32, ctypes.c_double]
            lib.hala_ci_wilson.restype = _HalaCi
        if capabilities["ci_clopper_pearson"]:
            lib.hala_ci_clopper_pearson.argtypes = [ctypes.c_int32, ctypes.c_int32, ctypes.c_double]
            lib.hala_ci_clopper_pearson.restype = _HalaCi
        if capabilities["ci_jeffreys"]:
            lib.hala_ci_jeffreys.argtypes = [ctypes.c_int32, ctypes.c_int32, ctypes.c_double]
            lib.hala_ci_jeffreys.restype = _HalaCi
        if capabilities["bootstrap_mean"]:
            lib.hala_bootstrap_mean.argtypes = [_HalaArrayPtr, ctypes.c_int32]
            lib.hala_bootstrap_mean.restype = _HalaBootstrapResultNative
        if capabilities["bootstrap_median"]:
            lib.hala_bootstrap_median.argtypes = [_HalaArrayPtr, ctypes.c_int32]
            lib.hala_bootstrap_median.restype = _HalaBootstrapResultNative
        if capabilities["bootstrap_var"]:
            lib.hala_bootstrap_var.argtypes = [_HalaArrayPtr, ctypes.c_int32]
            lib.hala_bootstrap_var.restype = _HalaBootstrapResultNative
        if capabilities["bootstrap_free"]:
            lib.hala_bootstrap_result_free.argtypes = [ctypes.POINTER(_HalaBootstrapResultNative)]
            lib.hala_bootstrap_result_free.restype = None
        if capabilities["jackknife_mean"]:
            lib.hala_jackknife_mean.argtypes = [_HalaArrayPtr]
            lib.hala_jackknife_mean.restype = _HalaJackknifeResultNative
        if capabilities["jackknife_var"]:
            lib.hala_jackknife_var.argtypes = [_HalaArrayPtr]
            lib.hala_jackknife_var.restype = _HalaJackknifeResultNative
        if capabilities["silverman"]:
            lib.hala_kde_bandwidth_silverman.argtypes = [_HalaArrayPtr]
            lib.hala_kde_bandwidth_silverman.restype = ctypes.c_double
        if capabilities["scott"]:
            lib.hala_kde_bandwidth_scott.argtypes = [_HalaArrayPtr]
            lib.hala_kde_bandwidth_scott.restype = ctypes.c_double
        if capabilities["kde_create"]:
            lib.hala_kde_create.argtypes = [_HalaArrayPtr, ctypes.c_int32, ctypes.c_double]
            lib.hala_kde_create.restype = _HalaKde
        if capabilities["kde_pdf_array"]:
            lib.hala_kde_pdf_array.argtypes = [ctypes.POINTER(_HalaKde), _HalaArrayPtr]
            lib.hala_kde_pdf_array.restype = _HalaArrayPtr
    except (AttributeError, OSError):
        setattr(lib, "_hala_stats_estimation_bridge_unavailable", True)
        return None

    setattr(lib, "_hala_stats_estimation_available", capabilities)
    setattr(lib, "_hala_stats_estimation_signatures_ready", True)
    return lib


@lru_cache(maxsize=1)
def _estimation_native_lib() -> Optional[Any]:
    try:
        from hala.backends._clib import get_lib
    except ImportError:
        return None
    lib = get_lib()
    if lib is None:
        return None
    return _configure_estimation_native_bridge(lib)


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
        raise RuntimeError("failed to create native estimation input array")
    return handle, vector


def _native_array_decref(lib: Any, handle: Optional[_HalaArrayPtr]) -> None:
    if lib is None or not handle:
        return
    lib.hala_array_decref(handle)


def _native_array_to_numpy(handle: _HalaArrayPtr) -> np.ndarray:
    if not handle:
        raise RuntimeError("native array handle is null")
    array = handle.contents
    buffer_type = ctypes.c_double * int(array.size)
    buffer = ctypes.cast(array.data, ctypes.POINTER(buffer_type)).contents
    values = np.ctypeslib.as_array(buffer).copy()
    shape = tuple(int(array.shape[index]) for index in range(int(array.ndim)))
    return values.reshape(shape)


def _native_record_to_estimate(record: _HalaEstimateRecord, family: str, method: str) -> Optional[EstimateResult]:
    parameter_names = _NATIVE_PARAMETER_NAMES.get(family)
    n_params = int(record.n_params)
    if parameter_names is None or n_params != len(parameter_names) or not bool(record.converged):
        return None
    estimates = np.array([float(record.estimates[index]) for index in range(n_params)], dtype=float)
    if not np.all(np.isfinite(estimates)):
        return None
    std_errors = np.array([float(record.std_errors[index]) for index in range(n_params)], dtype=float)
    std_errors[~np.isfinite(std_errors)] = np.nan
    return EstimateResult(
        family=family,
        method=method,
        parameter_names=parameter_names,
        estimates=estimates,
        std_errors=std_errors,
        loglikelihood=float(record.loglikelihood),
        aic=float(record.aic),
        bic=float(record.bic),
        converged=bool(record.converged),
        iterations=int(record.iterations),
        gradient_norm=float(record.gradient_norm),
    )


def _native_ci_to_python(
    ci: _HalaCi,
    *,
    method: str,
    parameter_name: str = "",
    param_index: int = 0,
) -> Optional[ConfidenceInterval]:
    lower = float(ci.lower)
    upper = float(ci.upper)
    point_estimate = float(ci.point_estimate)
    if not np.isfinite(lower) or not np.isfinite(upper) or not np.isfinite(point_estimate):
        return None
    return ConfidenceInterval(
        lower=lower,
        upper=upper,
        confidence=float(ci.confidence),
        point_estimate=point_estimate,
        method=method,
        param_index=param_index,
        parameter_name=parameter_name,
    )


def _native_estimate_result(
    family_name: str,
    sample: np.ndarray,
    *,
    method: str,
    initial: Optional[Sequence[float]] = None,
    max_iter: int = 100,
    tol: float = 1.0e-8,
) -> Optional[EstimateResult]:
    lib = _estimation_native_lib()
    if lib is None:
        return None
    capabilities = getattr(lib, "_hala_stats_estimation_available", {})
    family_code = _NATIVE_FAMILY_CODES.get(family_name)
    if family_code is None:
        return None

    data_handle = None
    init_buffer = None
    try:
        data_handle, _ = _native_vector_to_hala(lib, sample)
        if method == "mle" and capabilities.get("mle_fit", False):
            init_ptr = None
            if initial is not None:
                init_buffer = np.ascontiguousarray(np.asarray(initial, dtype=np.float64).reshape(-1))
                init_ptr = init_buffer.ctypes.data_as(ctypes.POINTER(ctypes.c_double))
            record = lib.hala_mle_fit(
                ctypes.c_int32(family_code),
                data_handle,
                init_ptr,
                ctypes.c_int32(int(max_iter)),
                ctypes.c_double(float(tol)),
            )
            return _native_record_to_estimate(record, family_name, "mle")
        if method == "mom" and capabilities.get("mom_fit", False):
            record = lib.hala_mom_fit(ctypes.c_int32(family_code), data_handle)
            return _native_record_to_estimate(record, family_name, "mom")
        if method == "lmom" and capabilities.get("lmom_fit", False):
            record = lib.hala_lmom_fit(ctypes.c_int32(family_code), data_handle)
            return _native_record_to_estimate(record, family_name, "lmom")
        return None
    finally:
        _native_array_decref(lib, data_handle)


def _native_lmoments(sample: np.ndarray) -> Optional[Tuple[float, float, float, float]]:
    lib = _estimation_native_lib()
    if lib is None or not getattr(lib, "_hala_stats_estimation_available", {}).get("lmoments", False):
        return None
    data_handle = None
    try:
        data_handle, _ = _native_vector_to_hala(lib, sample)
        l1 = ctypes.c_double()
        l2 = ctypes.c_double()
        l3 = ctypes.c_double()
        l4 = ctypes.c_double()
        lib.hala_lmoments(data_handle, ctypes.byref(l1), ctypes.byref(l2), ctypes.byref(l3), ctypes.byref(l4))
        result = (float(l1.value), float(l2.value), float(l3.value), float(l4.value))
        if not np.all(np.isfinite(result[:2])):
            return None
        return result
    finally:
        _native_array_decref(lib, data_handle)


def _native_bootstrap(sample: np.ndarray, statistic_name: str, n_bootstrap: int) -> Optional[BootstrapResult]:
    lib = _estimation_native_lib()
    capabilities = getattr(lib, "_hala_stats_estimation_available", {}) if lib is not None else {}
    function_name = {
        "mean": "hala_bootstrap_mean",
        "median": "hala_bootstrap_median",
        "variance": "hala_bootstrap_var",
    }.get(statistic_name)
    capability_name = {
        "mean": "bootstrap_mean",
        "median": "bootstrap_median",
        "variance": "bootstrap_var",
    }.get(statistic_name)
    if lib is None or function_name is None or not capabilities.get(capability_name, False):
        return None

    data_handle = None
    native_result = None
    try:
        data_handle, _ = _native_vector_to_hala(lib, sample)
        native_result = getattr(lib, function_name)(data_handle, ctypes.c_int32(int(n_bootstrap)))
        if int(native_result.n_samples) <= 0 or not native_result.samples:
            return None
        samples = np.ctypeslib.as_array(native_result.samples, shape=(int(native_result.n_samples),)).astype(float, copy=True)
        return BootstrapResult(
            estimate=float(native_result.estimate),
            std_error=float(native_result.std_error),
            bias=float(native_result.bias),
            samples=samples,
            statistic_name=statistic_name,
        )
    finally:
        if native_result is not None and capabilities.get("bootstrap_free", False):
            lib.hala_bootstrap_result_free(ctypes.byref(native_result))
        _native_array_decref(lib, data_handle)


def _native_jackknife(sample: np.ndarray, statistic_name: str) -> Optional[JackknifeResult]:
    lib = _estimation_native_lib()
    capabilities = getattr(lib, "_hala_stats_estimation_available", {}) if lib is not None else {}
    function_name = {
        "mean": "hala_jackknife_mean",
        "variance": "hala_jackknife_var",
    }.get(statistic_name)
    capability_name = {
        "mean": "jackknife_mean",
        "variance": "jackknife_var",
    }.get(statistic_name)
    if lib is None or function_name is None or not capabilities.get(capability_name, False):
        return None

    data_handle = None
    try:
        data_handle, _ = _native_vector_to_hala(lib, sample)
        native_result = getattr(lib, function_name)(data_handle)
        if not np.isfinite(float(native_result.estimate)):
            return None
        return JackknifeResult(
            estimate=float(native_result.estimate),
            std_error=float(native_result.std_error),
            bias=float(native_result.bias),
            leave_one_out=np.array([], dtype=float),
            statistic_name=statistic_name,
        )
    finally:
        _native_array_decref(lib, data_handle)


def _native_bandwidth(sample: np.ndarray, method_name: str) -> Optional[float]:
    lib = _estimation_native_lib()
    capabilities = getattr(lib, "_hala_stats_estimation_available", {}) if lib is not None else {}
    function_name = {
        "silverman": "hala_kde_bandwidth_silverman",
        "scott": "hala_kde_bandwidth_scott",
    }.get(method_name)
    if lib is None or function_name is None or not capabilities.get(method_name, False):
        return None
    data_handle = None
    try:
        data_handle, _ = _native_vector_to_hala(lib, sample)
        value = float(getattr(lib, function_name)(data_handle))
        return value if np.isfinite(value) and value > 0.0 else None
    finally:
        _native_array_decref(lib, data_handle)


def _native_kde(sample: np.ndarray, points: np.ndarray, *, bandwidth: float, kernel: str) -> Optional[np.ndarray]:
    lib = _estimation_native_lib()
    capabilities = getattr(lib, "_hala_stats_estimation_available", {}) if lib is not None else {}
    kernel_code = _NATIVE_KDE_KERNEL_CODES.get(kernel)
    if (
        lib is None
        or kernel_code is None
        or not capabilities.get("kde_create", False)
        or not capabilities.get("kde_pdf_array", False)
    ):
        return None

    data_handle = None
    point_handle = None
    output_handle = None
    try:
        data_handle, _ = _native_vector_to_hala(lib, sample)
        point_handle, _ = _native_vector_to_hala(lib, points)
        kde = lib.hala_kde_create(data_handle, ctypes.c_int32(kernel_code), ctypes.c_double(float(bandwidth)))
        output_handle = lib.hala_kde_pdf_array(ctypes.byref(kde), point_handle)
        if not output_handle:
            return None
        return _native_array_to_numpy(output_handle).reshape(-1)
    finally:
        _native_array_decref(lib, output_handle)
        _native_array_decref(lib, point_handle)
        _native_array_decref(lib, data_handle)
_FAMILY_ALIASES = {
    "normal": "normal",
    "gaussian": "normal",
    "norm": "normal",
    "exponential": "exponential",
    "expon": "exponential",
    "gamma": "gamma",
    "weibull": "weibull",
    "lognormal": "lognormal",
    "lognorm": "lognormal",
    "beta": "beta",
    "uniform": "uniform",
    "cauchy": "cauchy",
    "laplace": "laplace",
    "poisson": "poisson",
    "bernoulli": "bernoulli",
    "pareto": "pareto",
}


def _normalize_family(family: Union[str, object]) -> str:
    if isinstance(family, str):
        key = family.strip().lower()
    else:
        key = getattr(family, "__name__", family.__class__.__name__).lower()
    if key not in _FAMILY_ALIASES:
        raise ValueError(f"unsupported distribution family: {family!r}")
    return _FAMILY_ALIASES[key]


def _as_1d_sample(data: ArrayLike) -> np.ndarray:
    sample = np.asarray(data, dtype=float).reshape(-1)
    if sample.size == 0:
        raise ValueError("data must not be empty")
    if not np.all(np.isfinite(sample)):
        raise ValueError("data must contain only finite values")
    return sample


def _require_positive(sample: np.ndarray, family: str) -> None:
    if np.any(sample <= 0.0):
        raise ValueError(f"{family} estimation requires strictly positive data")


def _require_nonnegative(sample: np.ndarray, family: str) -> None:
    if np.any(sample < 0.0):
        raise ValueError(f"{family} estimation requires non-negative data")


def _require_unit_interval(sample: np.ndarray, family: str) -> None:
    if np.any((sample <= 0.0) | (sample >= 1.0)):
        raise ValueError(f"{family} estimation requires data inside the open interval (0, 1)")


def _require_counts(sample: np.ndarray, family: str) -> None:
    _require_nonnegative(sample, family)
    if not np.allclose(sample, np.round(sample), atol=1e-10):
        raise ValueError(f"{family} estimation requires integer count data")


def _require_bernoulli(sample: np.ndarray) -> None:
    if not np.allclose(sample, np.round(sample), atol=1e-10):
        raise ValueError("bernoulli estimation requires binary data")
    rounded = np.round(sample).astype(int)
    if np.any((rounded != 0) & (rounded != 1)):
        raise ValueError("bernoulli estimation requires binary data")


def _validate_confidence(confidence: float) -> float:
    confidence = float(confidence)
    if not 0.0 < confidence < 1.0:
        raise ValueError("confidence must lie between 0 and 1")
    return confidence


def _resolve_statistic(statistic: StatisticLike) -> Tuple[Callable[[np.ndarray], float], str]:
    if callable(statistic):
        return lambda sample: float(statistic(sample)), getattr(statistic, "__name__", "custom")

    name = str(statistic).strip().lower()
    if name == "mean":
        return lambda sample: float(np.mean(sample)), "mean"
    if name == "median":
        return lambda sample: float(np.median(sample)), "median"
    if name in {"var", "variance"}:
        return lambda sample: float(np.var(sample, ddof=1)), "variance"
    raise ValueError(f"unsupported statistic: {statistic!r}")


def _z_critical(confidence: float) -> float:
    return float(_norm.ppf((1.0 + confidence) / 2.0))


def _t_critical(confidence: float, df: int) -> float:
    return float(_student_t.ppf((1.0 + confidence) / 2.0, df))


def _jackknife_leave_one_out(
    sample: np.ndarray,
    statistic_name: str,
    statistic_fn: Callable[[np.ndarray], float],
) -> np.ndarray:
    n = sample.size
    if statistic_name == "mean":
        if n < 2:
            return np.full(n, np.nan, dtype=float)
        total = float(np.sum(sample, dtype=float))
        return np.asarray((total - sample) / float(n - 1), dtype=float)

    if statistic_name == "variance":
        if n <= 2:
            return np.full(n, np.nan, dtype=float)
        total = float(np.sum(sample, dtype=float))
        sq_total = float(np.dot(sample, sample))
        leave_sum = total - sample
        leave_sq_sum = sq_total - sample * sample
        leave_mean = leave_sum / float(n - 1)
        leave_var = np.asarray(
            (leave_sq_sum - float(n - 1) * leave_mean * leave_mean) / float(n - 2),
            dtype=float,
        )
        tolerance = 1.0e-12 * np.maximum(1.0, np.abs(leave_sq_sum / float(n - 2)))
        near_zero = (leave_var < 0.0) & (np.abs(leave_var) <= tolerance)
        if np.any(near_zero):
            leave_var = leave_var.copy()
            leave_var[near_zero] = 0.0
        return leave_var

    leave_one_out = np.empty(n, dtype=float)
    for index in range(n):
        leave_one_out[index] = statistic_fn(np.delete(sample, index))
    return leave_one_out


def _jackknife_summary(full_estimate: float, leave_one_out: np.ndarray) -> Tuple[float, float]:
    mean_leave_one_out = float(np.mean(leave_one_out))
    std_error = math.sqrt(
        (leave_one_out.size - 1.0)
        / leave_one_out.size
        * float(np.sum((leave_one_out - mean_leave_one_out) ** 2))
    )
    bias = (leave_one_out.size - 1.0) * (mean_leave_one_out - full_estimate)
    return std_error, float(bias)


def _bca_adjusted_probability(
    z0: float,
    z_alpha: float,
    acceleration: float,
    *,
    bootstrap_size: int,
) -> float:
    translated = z0 + z_alpha
    denominator = 1.0 - acceleration * translated
    if abs(denominator) < 1.0e-12:
        denominator = math.copysign(1.0e-12, denominator if denominator != 0.0 else 1.0)
    adjusted = z0 + translated / denominator
    floor = 0.5 / float(bootstrap_size)
    probability = float(_norm.cdf(adjusted))
    return min(max(probability, floor), 1.0 - floor)


def _bootstrap_interval_bounds(
    samples: np.ndarray,
    *,
    confidence: float,
    point_estimate: float,
    method_name: str,
    jackknife_values: Optional[np.ndarray] = None,
) -> Tuple[float, float, str]:
    bootstrap_samples = np.asarray(samples, dtype=float).reshape(-1)
    if bootstrap_samples.size < 2:
        raise ValueError("bootstrap intervals require at least two bootstrap replicates")
    if not np.all(np.isfinite(bootstrap_samples)):
        raise ValueError("bootstrap samples must contain only finite values")

    alpha = 1.0 - confidence
    if method_name in {"percentile", "perc"}:
        lower_q = alpha / 2.0
        upper_q = 1.0 - alpha / 2.0
        label = "bootstrap_percentile"
    elif method_name in {"bca", "bc_a", "bias-corrected-accelerated", "bias_corrected_accelerated"}:
        if jackknife_values is None:
            raise ValueError("BCa bootstrap intervals require jackknife leave-one-out estimates")
        jackknife_values = np.asarray(jackknife_values, dtype=float).reshape(-1)
        if jackknife_values.size < 2 or not np.all(np.isfinite(jackknife_values)):
            raise ValueError("BCa bootstrap intervals require finite jackknife leave-one-out estimates")

        less = int(np.count_nonzero(bootstrap_samples < point_estimate))
        equal = int(np.count_nonzero(bootstrap_samples == point_estimate))
        floor = 0.5 / float(bootstrap_samples.size)
        proportion = (less + 0.5 * equal) / float(bootstrap_samples.size)
        proportion = min(max(proportion, floor), 1.0 - floor)
        z0 = float(_norm.ppf(proportion))

        jack_mean = float(np.mean(jackknife_values))
        centered = jack_mean - jackknife_values
        sum_squares = float(np.sum(centered * centered))
        if sum_squares <= 0.0 or not np.isfinite(sum_squares):
            acceleration = 0.0
        else:
            sum_cubes = float(np.sum(centered * centered * centered))
            acceleration = sum_cubes / (6.0 * sum_squares ** 1.5)

        z_lower = float(_norm.ppf(alpha / 2.0))
        z_upper = float(_norm.ppf(1.0 - alpha / 2.0))
        lower_q = _bca_adjusted_probability(
            z0,
            z_lower,
            acceleration,
            bootstrap_size=bootstrap_samples.size,
        )
        upper_q = _bca_adjusted_probability(
            z0,
            z_upper,
            acceleration,
            bootstrap_size=bootstrap_samples.size,
        )
        if lower_q > upper_q:
            lower_q, upper_q = upper_q, lower_q
        label = "bootstrap_bca"
    else:
        raise ValueError(f"unsupported bootstrap interval method: {method_name!r}")

    lower = float(np.quantile(bootstrap_samples, lower_q))
    upper = float(np.quantile(bootstrap_samples, upper_q))
    return lower, upper, label


def _digamma(x: float) -> float:
    result = 0.0
    while x < 6.0:
        result -= 1.0 / x
        x += 1.0
    inv = 1.0 / x
    inv2 = inv * inv
    return result + math.log(x) - 0.5 * inv - inv2 / 12.0 + inv2 * inv2 / 120.0 - inv2 * inv2 * inv2 / 252.0


def _trigamma(x: float) -> float:
    result = 0.0
    while x < 6.0:
        result += 1.0 / (x * x)
        x += 1.0
    inv = 1.0 / x
    inv2 = inv * inv
    inv3 = inv2 * inv
    inv5 = inv3 * inv2
    inv7 = inv5 * inv2
    return result + inv + 0.5 * inv2 + inv3 / 6.0 - inv5 / 30.0 + inv7 / 42.0


def _logit(p: float) -> float:
    p = min(max(float(p), _MIN_POSITIVE), 1.0 - _MIN_POSITIVE)
    return math.log(p / (1.0 - p))


def _inv_logit(value: float) -> float:
    if value >= 0.0:
        exp_term = math.exp(-value)
        return 1.0 / (1.0 + exp_term)
    exp_term = math.exp(value)
    return exp_term / (1.0 + exp_term)


def _numerical_std_errors(
    params: np.ndarray,
    loglikelihood_fn: Callable[[np.ndarray], float],
    transforms: Sequence[str],
) -> np.ndarray:
    params = np.asarray(params, dtype=float)
    n_params = params.size
    if len(transforms) != n_params:
        raise ValueError("transforms must match params")

    eta = np.empty(n_params, dtype=float)
    jacobian = np.empty(n_params, dtype=float)

    def to_eta(index: int, value: float) -> float:
        transform = transforms[index]
        if transform == "identity":
            jacobian[index] = 1.0
            return value
        if transform == "log":
            if value <= 0.0:
                raise ValueError("log transform requires positive values")
            jacobian[index] = value
            return math.log(value)
        if transform == "logit":
            if value <= 0.0 or value >= 1.0:
                raise ValueError("logit transform requires values inside (0, 1)")
            jacobian[index] = value * (1.0 - value)
            return _logit(value)
        raise ValueError(f"unsupported transform: {transform}")

    def from_eta(index: int, value: float) -> float:
        transform = transforms[index]
        if transform == "identity":
            return value
        if transform == "log":
            return math.exp(value)
        if transform == "logit":
            return _inv_logit(value)
        raise ValueError(f"unsupported transform: {transform}")

    for idx, param in enumerate(params):
        eta[idx] = to_eta(idx, float(param))

    def wrapped_loglikelihood(eta_value: np.ndarray) -> float:
        raw = np.array(
            [from_eta(idx, float(component)) for idx, component in enumerate(eta_value)],
            dtype=float,
        )
        value = float(loglikelihood_fn(raw))
        if not np.isfinite(value):
            return float("-inf")
        return value

    f0 = wrapped_loglikelihood(eta)
    if not np.isfinite(f0):
        return np.full_like(params, np.nan)

    hessian = np.zeros((n_params, n_params), dtype=float)
    steps = np.maximum(np.abs(eta), 1.0) * 1.0e-5

    for i in range(n_params):
        for j in range(i, n_params):
            hi = steps[i]
            hj = steps[j]
            if i == j:
                plus = eta.copy()
                minus = eta.copy()
                plus[i] += hi
                minus[i] -= hi
                f_plus = wrapped_loglikelihood(plus)
                f_minus = wrapped_loglikelihood(minus)
                if not np.isfinite(f_plus) or not np.isfinite(f_minus):
                    return np.full_like(params, np.nan)
                value = (f_plus - 2.0 * f0 + f_minus) / (hi * hi)
            else:
                pp = eta.copy()
                pm = eta.copy()
                mp = eta.copy()
                mm = eta.copy()
                pp[i] += hi
                pp[j] += hj
                pm[i] += hi
                pm[j] -= hj
                mp[i] -= hi
                mp[j] += hj
                mm[i] -= hi
                mm[j] -= hj
                values = [wrapped_loglikelihood(point) for point in (pp, pm, mp, mm)]
                if not all(np.isfinite(value) for value in values):
                    return np.full_like(params, np.nan)
                value = (values[0] - values[1] - values[2] + values[3]) / (4.0 * hi * hj)
            hessian[i, j] = value
            hessian[j, i] = value

    information = -hessian
    try:
        covariance_eta = np.linalg.inv(information)
    except np.linalg.LinAlgError:
        return np.full_like(params, np.nan)

    jacobian_matrix = np.diag(jacobian)
    covariance = jacobian_matrix @ covariance_eta @ jacobian_matrix
    diagonal = np.diag(covariance).copy()
    diagonal[diagonal < 0.0] = np.nan
    return np.sqrt(diagonal)


def _result_from_estimate(
    family: str,
    method: str,
    parameter_names: Tuple[str, ...],
    params: Sequence[float],
    sample: np.ndarray,
    *,
    std_errors: Optional[Sequence[float]] = None,
    converged: bool = True,
    iterations: int = 0,
    gradient_norm: float = 0.0,
) -> EstimateResult:
    params_array = np.asarray(params, dtype=float)
    if std_errors is None:
        std_errors_array = np.full(params_array.shape, np.nan, dtype=float)
    else:
        std_errors_array = np.asarray(std_errors, dtype=float)

    loglikelihood = _loglikelihood_for_family(family, sample, params_array)
    aic = float(-2.0 * loglikelihood + 2.0 * params_array.size)
    bic = float(-2.0 * loglikelihood + params_array.size * math.log(sample.size))
    return EstimateResult(
        family=family,
        method=method,
        parameter_names=parameter_names,
        estimates=params_array,
        std_errors=std_errors_array,
        loglikelihood=float(loglikelihood),
        aic=aic,
        bic=bic,
        converged=bool(converged),
        iterations=int(iterations),
        gradient_norm=float(gradient_norm),
    )


def _loglikelihood_for_family(family: str, sample: np.ndarray, params: np.ndarray) -> float:
    if family == "normal":
        mu, sigma = params
        if sigma <= 0.0:
            return float("-inf")
        z = (sample - mu) / sigma
        return float(-sample.size * math.log(sigma) - 0.5 * sample.size * math.log(2.0 * math.pi) - 0.5 * np.sum(z * z))

    if family == "exponential":
        rate = float(params[0])
        if rate <= 0.0 or np.any(sample < 0.0):
            return float("-inf")
        return float(sample.size * math.log(rate) - rate * np.sum(sample))

    if family == "poisson":
        lam = float(params[0])
        if lam <= 0.0:
            return float("-inf")
        return float(np.sum(sample * math.log(lam) - lam - np.vectorize(math.lgamma)(sample + 1.0)))

    if family == "bernoulli":
        p = float(params[0])
        if p <= 0.0 or p >= 1.0:
            return float("-inf")
        successes = float(np.sum(sample))
        failures = float(sample.size - successes)
        return successes * math.log(p) + failures * math.log(1.0 - p)

    if family == "uniform":
        low, high = params
        if high <= low or np.any(sample < low) or np.any(sample > high):
            return float("-inf")
        return float(-sample.size * math.log(high - low))

    if family == "gamma":
        alpha, beta_value = params
        if alpha <= 0.0 or beta_value <= 0.0 or np.any(sample <= 0.0):
            return float("-inf")
        return float(
            (alpha - 1.0) * np.sum(np.log(sample))
            - np.sum(sample) / beta_value
            - sample.size * (alpha * math.log(beta_value) + math.lgamma(alpha))
        )

    if family == "weibull":
        k, lam = params
        if k <= 0.0 or lam <= 0.0 or np.any(sample <= 0.0):
            return float("-inf")
        z = sample / lam
        return float(
            sample.size * math.log(k)
            - sample.size * k * math.log(lam)
            + (k - 1.0) * np.sum(np.log(sample))
            - np.sum(z**k)
        )

    if family == "lognormal":
        mu, sigma = params
        if sigma <= 0.0 or np.any(sample <= 0.0):
            return float("-inf")
        log_sample = np.log(sample)
        z = (log_sample - mu) / sigma
        return float(
            -np.sum(log_sample)
            - sample.size * math.log(sigma)
            - 0.5 * sample.size * math.log(2.0 * math.pi)
            - 0.5 * np.sum(z * z)
        )

    if family == "beta":
        alpha, beta_value = params
        if alpha <= 0.0 or beta_value <= 0.0 or np.any((sample <= 0.0) | (sample >= 1.0)):
            return float("-inf")
        return float(
            (alpha - 1.0) * np.sum(np.log(sample))
            + (beta_value - 1.0) * np.sum(np.log1p(-sample))
            - sample.size * (math.lgamma(alpha) + math.lgamma(beta_value) - math.lgamma(alpha + beta_value))
        )

    if family == "laplace":
        mu, b = params
        if b <= 0.0:
            return float("-inf")
        return float(-sample.size * math.log(2.0 * b) - np.sum(np.abs(sample - mu)) / b)

    if family == "cauchy":
        x0, gamma = params
        if gamma <= 0.0:
            return float("-inf")
        z = (sample - x0) / gamma
        return float(-sample.size * math.log(math.pi * gamma) - np.sum(np.log1p(z * z)))

    if family == "pareto":
        alpha, xm = params
        if alpha <= 0.0 or xm <= 0.0 or np.any(sample < xm):
            return float("-inf")
        return float(sample.size * math.log(alpha) + sample.size * alpha * math.log(xm) - (alpha + 1.0) * np.sum(np.log(sample)))

    raise ValueError(f"unsupported distribution family: {family!r}")


def _mle_standard_errors(family: str, sample: np.ndarray, params: np.ndarray) -> np.ndarray:
    n = float(sample.size)
    if family == "normal":
        sigma = float(params[1])
        return np.array([sigma / math.sqrt(n), sigma / math.sqrt(2.0 * n)], dtype=float)

    if family == "exponential":
        rate = float(params[0])
        return np.array([rate / math.sqrt(n)], dtype=float)

    if family == "poisson":
        lam = float(params[0])
        return np.array([math.sqrt(lam / n)], dtype=float)

    if family == "bernoulli":
        p = float(params[0])
        return np.array([math.sqrt(p * (1.0 - p) / n)], dtype=float)

    if family == "uniform":
        return np.array([np.nan, np.nan], dtype=float)

    if family == "lognormal":
        sigma = float(params[1])
        return np.array([sigma / math.sqrt(n), sigma / math.sqrt(2.0 * n)], dtype=float)

    if family == "laplace":
        b = float(params[1])
        return np.array([math.sqrt(2.0) * b / math.sqrt(n), b / math.sqrt(n)], dtype=float)

    if family == "pareto":
        alpha = float(params[0])
        return np.array([alpha / math.sqrt(n), np.nan], dtype=float)

    transforms = {
        "gamma": ("log", "log"),
        "weibull": ("log", "log"),
        "beta": ("log", "log"),
        "cauchy": ("identity", "log"),
    }.get(family)
    if transforms is None:
        return np.full(params.shape, np.nan, dtype=float)
    return _numerical_std_errors(
        params=params,
        loglikelihood_fn=lambda values: _loglikelihood_for_family(family, sample, values),
        transforms=transforms,
    )


def _mle_normal(sample: np.ndarray) -> EstimateResult:
    mu = float(np.mean(sample))
    sigma = float(np.sqrt(np.mean((sample - mu) ** 2)))
    if sigma <= 0.0:
        raise ValueError("normal MLE requires non-degenerate sample variance")
    return _result_from_estimate(
        "normal",
        "mle",
        ("mu", "sigma"),
        (mu, sigma),
        sample,
        std_errors=_mle_standard_errors("normal", sample, np.array([mu, sigma], dtype=float)),
    )


def _mle_exponential(sample: np.ndarray) -> EstimateResult:
    _require_nonnegative(sample, "exponential")
    mean_value = float(np.mean(sample))
    if mean_value <= 0.0:
        raise ValueError("exponential MLE requires positive sample mean")
    rate = 1.0 / mean_value
    return _result_from_estimate(
        "exponential",
        "mle",
        ("rate",),
        (rate,),
        sample,
        std_errors=_mle_standard_errors("exponential", sample, np.array([rate], dtype=float)),
    )


def _mle_poisson(sample: np.ndarray) -> EstimateResult:
    _require_counts(sample, "poisson")
    lam = float(np.mean(sample))
    if lam <= 0.0:
        raise ValueError("poisson MLE requires at least one observed event")
    return _result_from_estimate(
        "poisson",
        "mle",
        ("lambda",),
        (lam,),
        sample,
        std_errors=_mle_standard_errors("poisson", sample, np.array([lam], dtype=float)),
    )


def _mle_bernoulli(sample: np.ndarray) -> EstimateResult:
    _require_bernoulli(sample)
    p = float(np.mean(sample))
    if p <= 0.0 or p >= 1.0:
        raise ValueError("bernoulli MLE requires both successes and failures")
    return _result_from_estimate(
        "bernoulli",
        "mle",
        ("p",),
        (p,),
        sample,
        std_errors=_mle_standard_errors("bernoulli", sample, np.array([p], dtype=float)),
    )


def _mle_uniform(sample: np.ndarray) -> EstimateResult:
    low = float(np.min(sample))
    high = float(np.max(sample))
    if high <= low:
        raise ValueError("uniform MLE requires non-degenerate support")
    return _result_from_estimate(
        "uniform",
        "mle",
        ("low", "high"),
        (low, high),
        sample,
        std_errors=_mle_standard_errors("uniform", sample, np.array([low, high], dtype=float)),
    )


def _mle_gamma(sample: np.ndarray, initial: Optional[Sequence[float]], max_iter: int, tol: float) -> EstimateResult:
    _require_positive(sample, "gamma")
    mean_value = float(np.mean(sample))
    variance = float(np.var(sample))
    if variance <= 0.0:
        raise ValueError("gamma MLE requires non-degenerate sample variance")

    if initial is not None:
        alpha = float(initial[0])
    else:
        log_mean = math.log(mean_value)
        mean_log = float(np.mean(np.log(sample)))
        s = log_mean - mean_log
        alpha = (3.0 - s + math.sqrt(max((s - 3.0) ** 2 + 24.0 * s, _MIN_POSITIVE))) / max(12.0 * s, _MIN_POSITIVE)

    converged = False
    iterations = 0
    mean_log = float(np.mean(np.log(sample)))
    s = math.log(mean_value) - mean_log
    for iterations in range(1, max_iter + 1):
        gradient = math.log(alpha) - _digamma(alpha) - s
        hessian = 1.0 / alpha - _trigamma(alpha)
        step = gradient / hessian
        updated = alpha - step
        if updated <= 0.0:
            updated = alpha / 2.0
        if abs(updated - alpha) <= tol * max(1.0, abs(alpha)):
            alpha = updated
            converged = True
            break
        alpha = updated
    beta_value = mean_value / alpha
    params = np.array([alpha, beta_value], dtype=float)
    return _result_from_estimate(
        "gamma",
        "mle",
        ("alpha", "beta"),
        params,
        sample,
        std_errors=_mle_standard_errors("gamma", sample, params),
        converged=converged,
        iterations=iterations,
        gradient_norm=abs(math.log(alpha) - _digamma(alpha) - s),
    )


def _mle_weibull(sample: np.ndarray, initial: Optional[Sequence[float]], max_iter: int, tol: float) -> EstimateResult:
    _require_positive(sample, "weibull")
    log_sample = np.log(sample)
    std_log = float(np.std(log_sample))
    if std_log <= 0.0:
        raise ValueError("weibull MLE requires non-degenerate positive data")

    if initial is not None:
        k = float(initial[0])
    else:
        k = max(1.2 / std_log, 0.2)

    converged = False
    iterations = 0
    for iterations in range(1, max_iter + 1):
        xk = sample**k
        sum_xk = float(np.sum(xk))
        sum_xk_log = float(np.sum(xk * log_sample))
        weighted_log_mean = sum_xk_log / sum_xk
        gradient = 1.0 / k + float(np.mean(log_sample)) - weighted_log_mean
        second_moment = float(np.sum(xk * (log_sample**2))) / sum_xk
        hessian = -1.0 / (k * k) - (second_moment - weighted_log_mean * weighted_log_mean)
        step = gradient / hessian
        updated = k - step
        if updated <= 0.0:
            updated = max(k / 2.0, 0.1)
        if abs(updated - k) <= tol * max(1.0, abs(k)):
            k = updated
            converged = True
            break
        k = updated

    lam = float(np.mean(sample**k) ** (1.0 / k))
    params = np.array([k, lam], dtype=float)
    xk = sample**k
    sum_xk = float(np.sum(xk))
    sum_xk_log = float(np.sum(xk * log_sample))
    weighted_log_mean = sum_xk_log / sum_xk
    gradient_norm = abs(1.0 / k + float(np.mean(log_sample)) - weighted_log_mean)
    return _result_from_estimate(
        "weibull",
        "mle",
        ("k", "lambda"),
        params,
        sample,
        std_errors=_mle_standard_errors("weibull", sample, params),
        converged=converged,
        iterations=iterations,
        gradient_norm=gradient_norm,
    )


def _mle_lognormal(sample: np.ndarray) -> EstimateResult:
    _require_positive(sample, "lognormal")
    log_sample = np.log(sample)
    mu = float(np.mean(log_sample))
    sigma = float(np.sqrt(np.mean((log_sample - mu) ** 2)))
    if sigma <= 0.0:
        raise ValueError("lognormal MLE requires non-degenerate positive data")
    params = np.array([mu, sigma], dtype=float)
    return _result_from_estimate(
        "lognormal",
        "mle",
        ("mu", "sigma"),
        params,
        sample,
        std_errors=_mle_standard_errors("lognormal", sample, params),
    )


def _mle_beta(sample: np.ndarray, initial: Optional[Sequence[float]], max_iter: int, tol: float) -> EstimateResult:
    _require_unit_interval(sample, "beta")
    mean_value = float(np.mean(sample))
    variance = float(np.var(sample))
    if variance <= 0.0:
        raise ValueError("beta MLE requires non-degenerate data")

    if initial is not None:
        alpha = float(initial[0])
        beta_value = float(initial[1])
    else:
        concentration = mean_value * (1.0 - mean_value) / variance - 1.0
        if concentration <= 0.0:
            raise ValueError("beta moments are inconsistent with the sample variance")
        alpha = max(mean_value * concentration, _MIN_POSITIVE)
        beta_value = max((1.0 - mean_value) * concentration, _MIN_POSITIVE)

    mean_log = float(np.mean(np.log(sample)))
    mean_log1m = float(np.mean(np.log1p(-sample)))
    converged = False
    iterations = 0
    gradient_norm = math.inf
    for iterations in range(1, max_iter + 1):
        g1 = _digamma(alpha) - _digamma(alpha + beta_value) - mean_log
        g2 = _digamma(beta_value) - _digamma(alpha + beta_value) - mean_log1m
        gradient_norm = float(np.sqrt(g1 * g1 + g2 * g2))
        h11 = _trigamma(alpha) - _trigamma(alpha + beta_value)
        h12 = -_trigamma(alpha + beta_value)
        h22 = _trigamma(beta_value) - _trigamma(alpha + beta_value)
        jacobian = np.array([[h11, h12], [h12, h22]], dtype=float)
        step = np.linalg.solve(jacobian, np.array([g1, g2], dtype=float))
        updated = np.array([alpha, beta_value], dtype=float) - step
        updated = np.maximum(updated, _MIN_POSITIVE)
        current = np.array([alpha, beta_value], dtype=float)
        if float(np.max(np.abs(updated - current))) <= tol * max(1.0, alpha, beta_value):
            alpha, beta_value = float(updated[0]), float(updated[1])
            converged = True
            break
        alpha, beta_value = float(updated[0]), float(updated[1])

    params = np.array([alpha, beta_value], dtype=float)
    return _result_from_estimate(
        "beta",
        "mle",
        ("alpha", "beta"),
        params,
        sample,
        std_errors=_mle_standard_errors("beta", sample, params),
        converged=converged,
        iterations=iterations,
        gradient_norm=gradient_norm,
    )


def _mle_laplace(sample: np.ndarray) -> EstimateResult:
    mu = float(np.median(sample))
    b = float(np.mean(np.abs(sample - mu)))
    if b <= 0.0:
        raise ValueError("laplace MLE requires non-degenerate data")
    params = np.array([mu, b], dtype=float)
    return _result_from_estimate(
        "laplace",
        "mle",
        ("mu", "b"),
        params,
        sample,
        std_errors=_mle_standard_errors("laplace", sample, params),
    )


def _mle_cauchy(sample: np.ndarray) -> EstimateResult:
    median = float(np.median(sample))
    q1, q3 = (float(item) for item in np.percentile(sample, [25.0, 75.0], method="linear"))
    gamma = 0.5 * (q3 - q1)
    if gamma <= 0.0 or not np.isfinite(gamma):
        raise ValueError("cauchy MLE requires a positive interquartile range")
    params = np.array([median, gamma], dtype=float)
    return _result_from_estimate(
        "cauchy",
        "mle",
        ("x0", "gamma"),
        params,
        sample,
        std_errors=_mle_standard_errors("cauchy", sample, params),
    )


def _mle_pareto(sample: np.ndarray) -> EstimateResult:
    _require_positive(sample, "pareto")
    xm = float(np.min(sample))
    log_ratios = np.log(sample / xm)
    total = float(np.sum(log_ratios))
    if total <= 0.0:
        raise ValueError("pareto MLE requires at least one observation above the sample minimum")
    alpha = float(sample.size / total)
    params = np.array([alpha, xm], dtype=float)
    return _result_from_estimate(
        "pareto",
        "mle",
        ("alpha", "xm"),
        params,
        sample,
        std_errors=_mle_standard_errors("pareto", sample, params),
    )


def mle_fit(
    family: Union[str, object],
    data: ArrayLike,
    initial: Optional[Sequence[float]] = None,
    max_iter: int = 100,
    tol: float = 1.0e-8,
) -> EstimateResult:
    """Maximum-likelihood fit for the supported distribution families."""

    family_name = _normalize_family(family)
    sample = _as_1d_sample(data)
    if max_iter <= 0:
        raise ValueError("max_iter must be positive")
    if tol <= 0.0:
        raise ValueError("tol must be positive")

    native_result = _native_estimate_result(
        family_name,
        sample,
        method="mle",
        initial=initial,
        max_iter=max_iter,
        tol=tol,
    )
    if native_result is not None:
        return native_result

    if family_name == "normal":
        return _mle_normal(sample)
    if family_name == "exponential":
        return _mle_exponential(sample)
    if family_name == "poisson":
        return _mle_poisson(sample)
    if family_name == "bernoulli":
        return _mle_bernoulli(sample)
    if family_name == "uniform":
        return _mle_uniform(sample)
    if family_name == "gamma":
        return _mle_gamma(sample, initial=initial, max_iter=max_iter, tol=tol)
    if family_name == "weibull":
        return _mle_weibull(sample, initial=initial, max_iter=max_iter, tol=tol)
    if family_name == "lognormal":
        return _mle_lognormal(sample)
    if family_name == "beta":
        return _mle_beta(sample, initial=initial, max_iter=max_iter, tol=tol)
    if family_name == "laplace":
        return _mle_laplace(sample)
    if family_name == "cauchy":
        return _mle_cauchy(sample)
    if family_name == "pareto":
        return _mle_pareto(sample)
    raise ValueError(f"unsupported distribution family: {family!r}")


def _mom_weibull_shape_from_cv(cv: float, max_iter: int = 100, tol: float = 1.0e-8) -> float:
    if cv <= 0.0:
        raise ValueError("weibull moment fit requires positive coefficient of variation")

    def cv_from_shape(k: float) -> float:
        g1 = math.gamma(1.0 + 1.0 / k)
        g2 = math.gamma(1.0 + 2.0 / k)
        return math.sqrt(max(g2 / (g1 * g1) - 1.0, 0.0))

    lo = 0.1
    hi = 10.0
    while cv_from_shape(hi) > cv and hi < 1.0e6:
        hi *= 2.0

    for _ in range(max_iter):
        mid = 0.5 * (lo + hi)
        current = cv_from_shape(mid)
        if abs(current - cv) <= tol:
            return mid
        if current > cv:
            lo = mid
        else:
            hi = mid
    return 0.5 * (lo + hi)


def mom_fit(family: Union[str, object], data: ArrayLike) -> EstimateResult:
    """Method-of-moments fit for the supported distribution families."""

    family_name = _normalize_family(family)
    sample = _as_1d_sample(data)
    native_result = _native_estimate_result(family_name, sample, method="mom")
    if native_result is not None:
        return native_result
    mean_value = float(np.mean(sample))
    variance = float(np.var(sample))

    if family_name == "normal":
        sigma = math.sqrt(variance)
        if sigma <= 0.0:
            raise ValueError("normal moment fit requires non-degenerate sample variance")
        return _result_from_estimate("normal", "mom", ("mu", "sigma"), (mean_value, sigma), sample)

    if family_name == "exponential":
        _require_nonnegative(sample, "exponential")
        if mean_value <= 0.0:
            raise ValueError("exponential moment fit requires positive sample mean")
        return _result_from_estimate("exponential", "mom", ("rate",), (1.0 / mean_value,), sample)

    if family_name == "poisson":
        _require_counts(sample, "poisson")
        if mean_value <= 0.0:
            raise ValueError("poisson moment fit requires positive sample mean")
        return _result_from_estimate("poisson", "mom", ("lambda",), (mean_value,), sample)

    if family_name == "bernoulli":
        _require_bernoulli(sample)
        if mean_value <= 0.0 or mean_value >= 1.0:
            raise ValueError("bernoulli moment fit requires both successes and failures")
        return _result_from_estimate("bernoulli", "mom", ("p",), (mean_value,), sample)

    if family_name == "uniform":
        if variance <= 0.0:
            raise ValueError("uniform moment fit requires non-degenerate sample variance")
        half_range = math.sqrt(3.0 * variance)
        return _result_from_estimate(
            "uniform",
            "mom",
            ("low", "high"),
            (mean_value - half_range, mean_value + half_range),
            sample,
        )

    if family_name == "gamma":
        _require_positive(sample, "gamma")
        if mean_value <= 0.0 or variance <= 0.0:
            raise ValueError("gamma moment fit requires positive mean and variance")
        alpha = mean_value * mean_value / variance
        beta_value = variance / mean_value
        return _result_from_estimate("gamma", "mom", ("alpha", "beta"), (alpha, beta_value), sample)

    if family_name == "weibull":
        _require_positive(sample, "weibull")
        cv = math.sqrt(variance) / mean_value
        k = _mom_weibull_shape_from_cv(cv)
        lam = mean_value / math.gamma(1.0 + 1.0 / k)
        return _result_from_estimate("weibull", "mom", ("k", "lambda"), (k, lam), sample)

    if family_name == "lognormal":
        _require_positive(sample, "lognormal")
        sigma2 = math.log(1.0 + variance / (mean_value * mean_value))
        sigma = math.sqrt(max(sigma2, 0.0))
        if sigma <= 0.0:
            raise ValueError("lognormal moment fit requires non-degenerate positive data")
        mu = math.log(mean_value) - 0.5 * sigma2
        return _result_from_estimate("lognormal", "mom", ("mu", "sigma"), (mu, sigma), sample)

    if family_name == "beta":
        _require_unit_interval(sample, "beta")
        concentration = mean_value * (1.0 - mean_value) / variance - 1.0
        if concentration <= 0.0:
            raise ValueError("beta moment fit requires variance below m(1-m)")
        alpha = mean_value * concentration
        beta_value = (1.0 - mean_value) * concentration
        return _result_from_estimate("beta", "mom", ("alpha", "beta"), (alpha, beta_value), sample)

    if family_name == "laplace":
        if variance <= 0.0:
            raise ValueError("laplace moment fit requires non-degenerate sample variance")
        b = math.sqrt(variance / 2.0)
        return _result_from_estimate("laplace", "mom", ("mu", "b"), (mean_value, b), sample)

    if family_name == "pareto":
        _require_positive(sample, "pareto")
        xm = float(np.min(sample))
        if mean_value <= xm:
            raise ValueError("pareto moment fit requires sample mean above the scale parameter")
        alpha = mean_value / (mean_value - xm)
        return _result_from_estimate("pareto", "mom", ("alpha", "xm"), (alpha, xm), sample)

    raise ValueError(f"unsupported distribution family: {family!r}")


def lmoments(data: ArrayLike) -> Tuple[float, float, float, float]:
    """Return the first four sample L-moments."""

    sample = _as_1d_sample(data)
    native_result = _native_lmoments(sample)
    if native_result is not None:
        return native_result
    sample = np.sort(sample)
    n = sample.size
    if n < 2:
        raise ValueError("L-moments require at least two observations")

    pwms = np.zeros(4, dtype=float)
    for order in range(4):
        if n - 1 < order:
            pwms[order] = np.nan
            continue
        denominator = math.comb(n - 1, order)
        total = 0.0
        for index in range(order, n):
            total += math.comb(index, order) / denominator * sample[index]
        pwms[order] = total / n

    l1 = pwms[0]
    l2 = 2.0 * pwms[1] - pwms[0]
    l3 = 6.0 * pwms[2] - 6.0 * pwms[1] + pwms[0] if n >= 3 else float("nan")
    l4 = 20.0 * pwms[3] - 30.0 * pwms[2] + 12.0 * pwms[1] - pwms[0] if n >= 4 else float("nan")
    return float(l1), float(l2), float(l3), float(l4)


def lmom_fit(family: Union[str, object], data: ArrayLike) -> EstimateResult:
    """L-moment fit for the families with stable closed-form mappings."""

    family_name = _normalize_family(family)
    sample = _as_1d_sample(data)
    native_result = _native_estimate_result(family_name, sample, method="lmom")
    if native_result is not None:
        return native_result
    l1, l2, _, _ = lmoments(sample)
    if l2 <= 0.0:
        raise ValueError("L-moment fitting requires a positive L-scale")

    if family_name == "normal":
        sigma = l2 * math.sqrt(math.pi)
        return _result_from_estimate("normal", "lmom", ("mu", "sigma"), (l1, sigma), sample)

    if family_name == "exponential":
        rate = 1.0 / (2.0 * l2)
        return _result_from_estimate("exponential", "lmom", ("rate",), (rate,), sample)

    if family_name == "uniform":
        low = l1 - 3.0 * l2
        high = l1 + 3.0 * l2
        return _result_from_estimate("uniform", "lmom", ("low", "high"), (low, high), sample)

    raise ValueError(f"L-moment fitting is not implemented for {family_name!r}")


def fit_distribution(
    data: ArrayLike,
    family: Union[str, object],
    method: str = "mle",
    **kwargs,
) -> EstimateResult:
    """Dispatch to the requested fitting method."""

    method_name = str(method).strip().lower()
    if method_name == "mle":
        return mle_fit(family, data, **kwargs)
    if method_name == "mom":
        return mom_fit(family, data)
    if method_name in {"lmom", "l-mom", "l_mom"}:
        return lmom_fit(family, data)
    raise ValueError(f"unsupported fit method: {method!r}")


def _bisect_quantile(
    cdf_fn: Callable[[float], float],
    q: float,
    lo: float,
    hi: float,
    *,
    tol: float = 1.0e-10,
    max_iter: int = 200,
    growth: float = 2.0,
) -> float:
    if q <= 0.0:
        return lo
    if q >= 1.0:
        return hi

    cdf_hi = float(cdf_fn(hi))
    expand_steps = 0
    while cdf_hi < q and expand_steps < max_iter:
        hi *= growth
        cdf_hi = float(cdf_fn(hi))
        expand_steps += 1

    for _ in range(max_iter):
        mid = 0.5 * (lo + hi)
        cdf_mid = float(cdf_fn(mid))
        if abs(cdf_mid - q) <= tol:
            return mid
        if cdf_mid < q:
            lo = mid
        else:
            hi = mid
        if hi - lo <= tol * max(1.0, hi):
            break
    return 0.5 * (lo + hi)


def _chi2_quantile(q: float, df: int) -> float:
    return _bisect_quantile(
        lambda value: float(_chi2.cdf(value, df)),
        q,
        0.0,
        max(float(df), 1.0),
    )


def _beta_quantile(q: float, alpha: float, beta_value: float) -> float:
    return _bisect_quantile(
        lambda value: float(_beta_dist.cdf(value, alpha, beta_value)),
        q,
        0.0,
        1.0,
        growth=1.0,
    )


def ci_wald(
    estimate: float,
    std_error: float,
    confidence: float = 0.95,
    *,
    param_index: int = 0,
    parameter_name: str = "",
) -> ConfidenceInterval:
    """Normal-approximation confidence interval for a scalar estimate."""

    confidence = _validate_confidence(confidence)
    estimate = float(estimate)
    std_error = float(std_error)
    if not np.isfinite(std_error) or std_error < 0.0:
        raise ValueError("std_error must be finite and non-negative")
    lib = _estimation_native_lib()
    capabilities = getattr(lib, "_hala_stats_estimation_available", {}) if lib is not None else {}
    if lib is not None and capabilities.get("ci_wald", False):
        native_ci = lib.hala_ci_wald(ctypes.c_double(estimate), ctypes.c_double(std_error), ctypes.c_double(confidence))
        result = _native_ci_to_python(
            native_ci,
            method="wald",
            parameter_name=parameter_name,
            param_index=param_index,
        )
        if result is not None:
            return result
    z_value = _z_critical(confidence)
    margin = z_value * std_error
    return ConfidenceInterval(
        lower=estimate - margin,
        upper=estimate + margin,
        confidence=confidence,
        point_estimate=estimate,
        method="wald",
        param_index=param_index,
        parameter_name=parameter_name,
    )


def ci_mean(data: ArrayLike, confidence: float = 0.95) -> ConfidenceInterval:
    """t-based confidence interval for the population mean."""

    confidence = _validate_confidence(confidence)
    sample = _as_1d_sample(data)
    if sample.size < 2:
        raise ValueError("mean confidence intervals require at least two observations")
    lib = _estimation_native_lib()
    capabilities = getattr(lib, "_hala_stats_estimation_available", {}) if lib is not None else {}
    if lib is not None and capabilities.get("ci_mean", False):
        data_handle = None
        try:
            data_handle, _ = _native_vector_to_hala(lib, sample)
            native_ci = lib.hala_ci_mean(data_handle, ctypes.c_double(confidence))
            result = _native_ci_to_python(native_ci, method="mean_t", parameter_name="mean")
            if result is not None:
                return result
        finally:
            _native_array_decref(lib, data_handle)
    estimate = float(np.mean(sample))
    std_error = float(np.std(sample, ddof=1) / math.sqrt(sample.size))
    critical = _t_critical(confidence, sample.size - 1)
    margin = critical * std_error
    return ConfidenceInterval(
        lower=estimate - margin,
        upper=estimate + margin,
        confidence=confidence,
        point_estimate=estimate,
        method="mean_t",
        parameter_name="mean",
    )


def ci_variance(data: ArrayLike, confidence: float = 0.95) -> ConfidenceInterval:
    """Chi-square confidence interval for the population variance."""

    confidence = _validate_confidence(confidence)
    sample = _as_1d_sample(data)
    if sample.size < 2:
        raise ValueError("variance confidence intervals require at least two observations")
    lib = _estimation_native_lib()
    capabilities = getattr(lib, "_hala_stats_estimation_available", {}) if lib is not None else {}
    if lib is not None and capabilities.get("ci_variance", False):
        data_handle = None
        try:
            data_handle, _ = _native_vector_to_hala(lib, sample)
            native_ci = lib.hala_ci_variance(data_handle, ctypes.c_double(confidence))
            result = _native_ci_to_python(native_ci, method="variance_chi2", parameter_name="variance")
            if result is not None:
                return result
        finally:
            _native_array_decref(lib, data_handle)
    df = sample.size - 1
    estimate = float(np.var(sample, ddof=1))
    alpha = 1.0 - confidence
    chi2_lower = _chi2_quantile(alpha / 2.0, df)
    chi2_upper = _chi2_quantile(1.0 - alpha / 2.0, df)
    lower = df * estimate / chi2_upper
    upper = df * estimate / chi2_lower
    return ConfidenceInterval(
        lower=lower,
        upper=upper,
        confidence=confidence,
        point_estimate=estimate,
        method="variance_chi2",
        parameter_name="variance",
    )


def ci_mean_diff(
    x: ArrayLike,
    y: ArrayLike,
    confidence: float = 0.95,
    *,
    equal_var: bool = False,
) -> ConfidenceInterval:
    """Confidence interval for the difference between two means."""

    confidence = _validate_confidence(confidence)
    x_sample = _as_1d_sample(x)
    y_sample = _as_1d_sample(y)
    if x_sample.size < 2 or y_sample.size < 2:
        raise ValueError("mean-difference confidence intervals require at least two observations per sample")
    if not equal_var:
        lib = _estimation_native_lib()
        capabilities = getattr(lib, "_hala_stats_estimation_available", {}) if lib is not None else {}
        if lib is not None and capabilities.get("ci_mean_diff", False):
            x_handle = None
            y_handle = None
            try:
                x_handle, _ = _native_vector_to_hala(lib, x_sample)
                y_handle, _ = _native_vector_to_hala(lib, y_sample)
                native_ci = lib.hala_ci_mean_diff(x_handle, y_handle, ctypes.c_double(confidence))
                result = _native_ci_to_python(native_ci, method="mean_diff_welch_t", parameter_name="mean_diff")
                if result is not None:
                    return result
            finally:
                _native_array_decref(lib, y_handle)
                _native_array_decref(lib, x_handle)

    estimate = float(np.mean(x_sample) - np.mean(y_sample))
    vx = float(np.var(x_sample, ddof=1))
    vy = float(np.var(y_sample, ddof=1))
    nx = x_sample.size
    ny = y_sample.size

    if equal_var:
        pooled = ((nx - 1) * vx + (ny - 1) * vy) / (nx + ny - 2)
        std_error = math.sqrt(pooled * (1.0 / nx + 1.0 / ny))
        df = nx + ny - 2
        method = "mean_diff_pooled_t"
    else:
        std_error = math.sqrt(vx / nx + vy / ny)
        numerator = (vx / nx + vy / ny) ** 2
        denominator = (vx * vx) / (nx * nx * max(nx - 1, 1)) + (vy * vy) / (ny * ny * max(ny - 1, 1))
        df = max(int(round(numerator / denominator)), 1)
        method = "mean_diff_welch_t"

    critical = _t_critical(confidence, df)
    margin = critical * std_error
    return ConfidenceInterval(
        lower=estimate - margin,
        upper=estimate + margin,
        confidence=confidence,
        point_estimate=estimate,
        method=method,
        parameter_name="mean_diff",
    )


def ci_proportion(
    successes: int,
    trials: int,
    confidence: float = 0.95,
    method: str = "wilson",
) -> ConfidenceInterval:
    """Confidence interval for a binomial proportion."""

    confidence = _validate_confidence(confidence)
    successes = int(successes)
    trials = int(trials)
    if trials <= 0:
        raise ValueError("trials must be positive")
    if successes < 0 or successes > trials:
        raise ValueError("successes must lie between 0 and trials")

    p_hat = successes / trials
    alpha = 1.0 - confidence
    method_name = str(method).strip().lower()

    if method_name == "wald":
        std_error = math.sqrt(p_hat * (1.0 - p_hat) / trials)
        return ci_wald(
            estimate=p_hat,
            std_error=std_error,
            confidence=confidence,
            parameter_name="p",
        )

    lib = _estimation_native_lib()
    capabilities = getattr(lib, "_hala_stats_estimation_available", {}) if lib is not None else {}
    if method_name == "wilson":
        if lib is not None and capabilities.get("ci_wilson", False):
            native_ci = lib.hala_ci_wilson(ctypes.c_int32(successes), ctypes.c_int32(trials), ctypes.c_double(confidence))
            result = _native_ci_to_python(native_ci, method="wilson", parameter_name="p")
            if result is not None:
                return result
        z_value = _z_critical(confidence)
        denom = 1.0 + z_value * z_value / trials
        center = (p_hat + z_value * z_value / (2.0 * trials)) / denom
        margin = z_value * math.sqrt(p_hat * (1.0 - p_hat) / trials + z_value * z_value / (4.0 * trials * trials)) / denom
        lower = center - margin
        upper = center + margin
    elif method_name in {"clopper-pearson", "clopper_pearson", "exact"}:
        if lib is not None and capabilities.get("ci_clopper_pearson", False):
            native_ci = lib.hala_ci_clopper_pearson(ctypes.c_int32(successes), ctypes.c_int32(trials), ctypes.c_double(confidence))
            result = _native_ci_to_python(native_ci, method="clopper-pearson", parameter_name="p")
            if result is not None:
                return result
        lower = 0.0 if successes == 0 else _beta_quantile(alpha / 2.0, successes, trials - successes + 1)
        upper = 1.0 if successes == trials else _beta_quantile(1.0 - alpha / 2.0, successes + 1, trials - successes)
    elif method_name == "jeffreys":
        if lib is not None and capabilities.get("ci_jeffreys", False):
            native_ci = lib.hala_ci_jeffreys(ctypes.c_int32(successes), ctypes.c_int32(trials), ctypes.c_double(confidence))
            result = _native_ci_to_python(native_ci, method="jeffreys", parameter_name="p")
            if result is not None:
                return result
        lower = _beta_quantile(alpha / 2.0, successes + 0.5, trials - successes + 0.5)
        upper = _beta_quantile(1.0 - alpha / 2.0, successes + 0.5, trials - successes + 0.5)
    else:
        raise ValueError(f"unsupported proportion interval method: {method!r}")

    return ConfidenceInterval(
        lower=lower,
        upper=upper,
        confidence=confidence,
        point_estimate=p_hat,
        method=method_name,
        parameter_name="p",
    )


def bootstrap(
    data: ArrayLike,
    statistic: StatisticLike = "mean",
    *,
    n_bootstrap: int = 1000,
    random_state: Optional[int] = None,
) -> BootstrapResult:
    """Bootstrap a scalar statistic."""

    sample = _as_1d_sample(data)
    if n_bootstrap <= 1:
        raise ValueError("n_bootstrap must be greater than one")

    statistic_fn, statistic_name = _resolve_statistic(statistic)
    if random_state is None and statistic_name in {"mean", "median", "variance"}:
        native_result = _native_bootstrap(sample, statistic_name, n_bootstrap)
        if native_result is not None:
            return native_result
    rng = np.random.default_rng(random_state)
    n = sample.size
    samples = np.empty(n_bootstrap, dtype=float)
    for index in range(n_bootstrap):
        draw = sample[rng.integers(0, n, size=n)]
        samples[index] = statistic_fn(draw)

    estimate = float(np.mean(samples))
    baseline = statistic_fn(sample)
    std_error = float(np.std(samples, ddof=1))
    bias = estimate - baseline
    return BootstrapResult(
        estimate=estimate,
        std_error=std_error,
        bias=bias,
        samples=samples,
        statistic_name=statistic_name,
    )


def ci_bootstrap(
    data: ArrayLike,
    statistic: StatisticLike = "mean",
    *,
    confidence: float = 0.95,
    n_bootstrap: int = 1000,
    random_state: Optional[int] = None,
    method: str = "percentile",
) -> ConfidenceInterval:
    """Bootstrap confidence interval via percentile or BCa methods."""

    confidence = _validate_confidence(confidence)
    method_name = str(method).strip().lower()
    sample = _as_1d_sample(data)
    statistic_fn, statistic_name = _resolve_statistic(statistic)

    result = bootstrap(
        sample,
        statistic=statistic,
        n_bootstrap=n_bootstrap,
        random_state=random_state,
    )
    point_estimate = statistic_fn(sample)
    jackknife_values = None
    if method_name in {"bca", "bc_a", "bias-corrected-accelerated", "bias_corrected_accelerated"}:
        jackknife_values = _jackknife_leave_one_out(sample, statistic_name, statistic_fn)
    lower, upper, interval_method = _bootstrap_interval_bounds(
        result.samples,
        confidence=confidence,
        point_estimate=point_estimate,
        method_name=method_name,
        jackknife_values=jackknife_values,
    )
    return ConfidenceInterval(
        lower=lower,
        upper=upper,
        confidence=confidence,
        point_estimate=point_estimate,
        method=interval_method,
        parameter_name=statistic_name,
    )


def jackknife(
    data: ArrayLike,
    statistic: StatisticLike = "mean",
) -> JackknifeResult:
    """Jackknife a scalar statistic."""

    sample = _as_1d_sample(data)
    if sample.size < 2:
        raise ValueError("jackknife requires at least two observations")

    statistic_fn, statistic_name = _resolve_statistic(statistic)
    full_estimate = statistic_fn(sample)
    leave_one_out = _jackknife_leave_one_out(sample, statistic_name, statistic_fn)

    native_result = None
    if statistic_name in {"mean", "variance"}:
        native_result = _native_jackknife(sample, statistic_name)
    if native_result is not None:
        return JackknifeResult(
            estimate=float(native_result.estimate),
            std_error=float(native_result.std_error),
            bias=float(native_result.bias),
            leave_one_out=leave_one_out,
            statistic_name=statistic_name,
        )

    std_error, bias = _jackknife_summary(full_estimate, leave_one_out)
    return JackknifeResult(
        estimate=full_estimate,
        std_error=std_error,
        bias=bias,
        leave_one_out=leave_one_out,
        statistic_name=statistic_name,
    )


def bootstrap_mean(data: ArrayLike, n_bootstrap: int = 1000, random_state: Optional[int] = None) -> BootstrapResult:
    return bootstrap(data, "mean", n_bootstrap=n_bootstrap, random_state=random_state)


def bootstrap_median(data: ArrayLike, n_bootstrap: int = 1000, random_state: Optional[int] = None) -> BootstrapResult:
    return bootstrap(data, "median", n_bootstrap=n_bootstrap, random_state=random_state)


def bootstrap_var(data: ArrayLike, n_bootstrap: int = 1000, random_state: Optional[int] = None) -> BootstrapResult:
    return bootstrap(data, "variance", n_bootstrap=n_bootstrap, random_state=random_state)


def jackknife_mean(data: ArrayLike) -> JackknifeResult:
    return jackknife(data, "mean")


def jackknife_var(data: ArrayLike) -> JackknifeResult:
    return jackknife(data, "variance")


def silverman_bandwidth(data: ArrayLike) -> float:
    """Silverman's rule-of-thumb bandwidth."""

    sample = _as_1d_sample(data)
    if sample.size < 2:
        return 1.0
    native_value = _native_bandwidth(sample, "silverman")
    if native_value is not None:
        return native_value
    std = float(np.std(sample, ddof=1))
    bandwidth = 1.06 * std * sample.size ** (-0.2)
    if not np.isfinite(bandwidth) or bandwidth <= 0.0:
        return 1.0
    return bandwidth


def scott_bandwidth(data: ArrayLike) -> float:
    """Scott's rule-of-thumb bandwidth."""

    sample = _as_1d_sample(data)
    if sample.size < 2:
        return 1.0
    native_value = _native_bandwidth(sample, "scott")
    if native_value is not None:
        return native_value
    std = float(np.std(sample, ddof=1))
    bandwidth = std * sample.size ** (-0.2)
    if not np.isfinite(bandwidth) or bandwidth <= 0.0:
        return 1.0
    return bandwidth


def _kernel_values(kernel: str, scaled_points: np.ndarray) -> np.ndarray:
    kernel_name = kernel.strip().lower()
    if kernel_name == "gaussian":
        return np.exp(-0.5 * scaled_points * scaled_points) / math.sqrt(2.0 * math.pi)

    abs_u = np.abs(scaled_points)
    inside = abs_u <= 1.0
    values = np.zeros_like(scaled_points, dtype=float)

    if kernel_name == "epanechnikov":
        values[inside] = 0.75 * (1.0 - scaled_points[inside] ** 2)
        return values
    if kernel_name == "triangular":
        values[inside] = 1.0 - abs_u[inside]
        return values
    if kernel_name == "biweight":
        values[inside] = 15.0 / 16.0 * (1.0 - scaled_points[inside] ** 2) ** 2
        return values
    if kernel_name == "cosine":
        values[inside] = math.pi / 4.0 * np.cos(math.pi * scaled_points[inside] / 2.0)
        return values
    if kernel_name == "tophat":
        values[inside] = 0.5
        return values

    raise ValueError(f"unsupported kernel: {kernel!r}")


def kde(
    data: ArrayLike,
    eval_points: ArrayLike,
    bandwidth: Optional[float] = None,
    *,
    kernel: str = "gaussian",
    bandwidth_method: str = "silverman",
) -> np.ndarray:
    """Kernel density estimation with configurable kernels."""

    sample = _as_1d_sample(data)
    points = np.asarray(eval_points, dtype=float).reshape(-1)
    if not np.all(np.isfinite(points)):
        raise ValueError("eval_points must contain only finite values")

    if bandwidth is None:
        method_name = str(bandwidth_method).strip().lower()
        if method_name == "silverman":
            bandwidth = silverman_bandwidth(sample)
        elif method_name == "scott":
            bandwidth = scott_bandwidth(sample)
        else:
            raise ValueError(f"unsupported bandwidth method: {bandwidth_method!r}")

    bandwidth = float(bandwidth)
    if not np.isfinite(bandwidth) or bandwidth <= 0.0:
        raise ValueError("bandwidth must be positive and finite")

    native_density = _native_kde(sample, points, bandwidth=bandwidth, kernel=str(kernel).strip().lower())
    if native_density is not None:
        return native_density

    scaled = (points[:, None] - sample[None, :]) / bandwidth
    density = _kernel_values(kernel, scaled).mean(axis=1) / bandwidth
    return density


def mle_normal(data: ArrayLike) -> EstimateResult:
    return mle_fit("normal", data)


def mle_exponential(data: ArrayLike) -> EstimateResult:
    return mle_fit("exponential", data)


def mle_poisson(data: ArrayLike) -> EstimateResult:
    return mle_fit("poisson", data)


def mle_bernoulli(data: ArrayLike) -> EstimateResult:
    return mle_fit("bernoulli", data)


def mle_uniform(data: ArrayLike) -> EstimateResult:
    return mle_fit("uniform", data)


def mle_gamma(data: ArrayLike, initial: Optional[Sequence[float]] = None, max_iter: int = 100, tol: float = 1.0e-8) -> EstimateResult:
    return mle_fit("gamma", data, initial=initial, max_iter=max_iter, tol=tol)


def mle_weibull(data: ArrayLike, initial: Optional[Sequence[float]] = None, max_iter: int = 100, tol: float = 1.0e-8) -> EstimateResult:
    return mle_fit("weibull", data, initial=initial, max_iter=max_iter, tol=tol)


def mle_lognormal(data: ArrayLike) -> EstimateResult:
    return mle_fit("lognormal", data)


def mle_beta(data: ArrayLike, initial: Optional[Sequence[float]] = None, max_iter: int = 100, tol: float = 1.0e-8) -> EstimateResult:
    return mle_fit("beta", data, initial=initial, max_iter=max_iter, tol=tol)


def mle_laplace(data: ArrayLike) -> EstimateResult:
    return mle_fit("laplace", data)


def mle_cauchy(data: ArrayLike) -> EstimateResult:
    return mle_fit("cauchy", data)


def mle_pareto(data: ArrayLike) -> EstimateResult:
    return mle_fit("pareto", data)


__all__ = [
    "EstimateResult",
    "ConfidenceInterval",
    "BootstrapResult",
    "JackknifeResult",
    "fit_distribution",
    "mle_fit",
    "mle_normal",
    "mle_exponential",
    "mle_poisson",
    "mle_bernoulli",
    "mle_uniform",
    "mle_gamma",
    "mle_weibull",
    "mle_lognormal",
    "mle_beta",
    "mle_laplace",
    "mle_cauchy",
    "mle_pareto",
    "mom_fit",
    "lmom_fit",
    "lmoments",
    "ci_wald",
    "ci_mean",
    "ci_variance",
    "ci_mean_diff",
    "ci_proportion",
    "ci_bootstrap",
    "bootstrap",
    "bootstrap_mean",
    "bootstrap_median",
    "bootstrap_var",
    "jackknife",
    "jackknife_mean",
    "jackknife_var",
    "silverman_bandwidth",
    "scott_bandwidth",
    "kde",
]
