from __future__ import annotations

import ctypes as _ct
from dataclasses import dataclass
from enum import Enum
import struct as _struct
from typing import Callable, Sequence

import numpy as _np

from hala.backends._clib import get_lib
from hala.backends._native_types import (
    HALA_GRID_CUSTOM,
    HALA_GRID_LOG,
    HALA_GRID_UNIFORM,
    HALA_MP_PREC_ARB,
    HALA_MP_PREC_DD,
    HALA_MP_PREC_F64,
    HALA_MP_PREC_QD,
    HALA_MP_PROMOTE_ALWAYS,
    HALA_MP_PROMOTE_NEVER,
    HALA_MP_PROMOTE_ON_ILL,
    HALA_MP_PROMOTE_ON_LOSS,
    HALA_OK,
    HALA_PARALLEL_SERIAL,
    HALA_PARALLEL_SIMD,
    HALA_PARALLEL_THREAD,
    HALA_RNG_QUASI_HALTON,
    HALA_RNG_QUASI_HAMMERSLEY,
    HALA_RNG_QUASI_SOBOL,
    HALA_SIMD_KERNEL_ASUM_F64,
    HALA_SIMD_KERNEL_AXPY_F64,
    HALA_SIMD_KERNEL_COPY_F64,
    HALA_SIMD_KERNEL_DOT_F64,
    HALA_SIMD_KERNEL_FILL_F64,
    HALA_SIMD_KERNEL_KAHAN_SUM_F64,
    HALA_SIMD_KERNEL_MAX_F64,
    HALA_SIMD_KERNEL_MIN_F64,
    HALA_SIMD_KERNEL_NRM2_F64,
    HALA_SIMD_KERNEL_SCAL_F64,
    HALA_SIMD_KERNEL_SUM_F64,
    HALA_SIMD_KERNEL_VADD_F64,
    HALA_SIMD_KERNEL_VMUL_F64,
    HALA_SP_BC_CLAMPED,
    HALA_SP_BC_NATURAL,
    HALA_SP_BC_NOT_A_KNOT,
    HALA_SP_BC_PERIODIC,
    HalaMpDd,
    HalaMpPromoteCard,
    HalaMpSession,
    HalaMpSwitchTrace,
    HalaMpTrustedResult,
    HalaParamAxis,
    HalaRngMcFunc,
    HalaRngMcResult,
    HalaRngQuasiState,
    HalaRngState,
    HalaSimdFallbackStatement,
    HalaSimdIsaDispatchRecord,
    HalaSimdNumericDrift,
    HalaSimdVectorPathAsset,
    HalaSpBc,
    HalaSpCurvatureCard,
    HalaSweepFn,
    HalaSweepPlan,
)

__all__ = [
    "Dimension",
    "Unit",
    "UnitConstraintCard",
    "UnitAutoConversionRecord",
    "UnitViolationEvidence",
    "Interval",
    "IntervalClass",
    "BoundEvidence",
    "ContractionRecord",
    "ContractionLog",
    "IntervalAssertion",
    "IntervalAssertionType",
    "RootSolverStatus",
    "RootHistoryEntry",
    "RootConvergenceCard",
    "RootBracket",
    "RootCandidate",
    "RootMultiplicityReport",
    "RootFindOptions",
    "RootSet",
    "RandomStream",
    "QuasiSequence",
    "MonteCarloResult",
    "BoundaryCondition",
    "CurvatureCard",
    "CubicSpline",
    "BSpline",
    "BezierCurve",
    "DoubleDouble",
    "PrecisionSwitchEvent",
    "PrecisionSwitchTrace",
    "PromotionCard",
    "TrustedResult",
    "PrecisionSession",
    "multiprecision_backend_report",
    "SimdVectorPathAsset",
    "SimdDispatchRecord",
    "SimdNumericDrift",
    "SimdFallbackStatement",
    "ParamAxis",
    "SweepPlan",
    "ParameterGrid",
    "SweepResult",
    "AutoSelectProblemType",
    "AutoSelectSmoothnessClass",
    "AutoSelectProblemParams",
    "AutoSelectAlgorithmCandidate",
    "AutoSelectReport",
    "QualityBenchmarkCase",
    "QualityBenchmarkResult",
    "QualityBenchmarkReport",
    "unit_lookup",
    "unit_convert",
    "unit_convert_record",
    "unit_violation_evidence",
    "halton_point",
    "simd_fallback_statement",
    "simd_dispatch_record",
    "simd_vector_path_assets",
    "simd_numeric_drift",
    "simd_sum",
    "simd_dot",
    "simd_axpy",
    "simd_norm2",
    "simd_scal",
    "simd_copy",
    "simd_abs_sum",
    "simd_max",
    "simd_min",
    "simd_vmul",
    "simd_vadd",
    "simd_fill",
    "simd_kahan_sum",
    "build_parameter_grid",
    "parameter_sweep",
    "autoselect_default_params",
    "autoselect_recommend",
    "autoselect_best_algorithm",
    "autoselect_score_candidate",
    "autoselect_report_text",
    "quality_run",
    "quality_regression_check",
    "interval_newton_step",
    "rootfind_default_options",
    "rootfind_bisection",
    "rootfind_brent",
    "rootfind_illinois",
    "rootfind_ridder",
    "rootfind_newton",
    "rootfind_secant",
    "rootfind_halley",
    "rootfind_bracket_find",
    "rootfind_bracket_subdivide",
    "rootfind_detect_multiplicity",
    "rootfind_polynomial_roots",
    "rootfind_estimate_convergence_rate",
]

_PRECISION_CODES = {
    "f64": HALA_MP_PREC_F64,
    "dd": HALA_MP_PREC_DD,
    "qd": HALA_MP_PREC_QD,
    "arb": HALA_MP_PREC_ARB,
}
_PRECISION_NAMES = {value: key for key, value in _PRECISION_CODES.items()}

_PROMOTION_CODES = {
    "never": HALA_MP_PROMOTE_NEVER,
    "on_loss": HALA_MP_PROMOTE_ON_LOSS,
    "on_ill": HALA_MP_PROMOTE_ON_ILL,
    "always": HALA_MP_PROMOTE_ALWAYS,
}
_PROMOTION_NAMES = {value: key for key, value in _PROMOTION_CODES.items()}

_MULTIPRECISION_CORE_EXPORTS = (
    "hala_mp_dd_from_f64",
    "hala_mp_dd_to_f64",
    "hala_mp_dd_add",
    "hala_mp_dd_sub",
    "hala_mp_dd_mul",
    "hala_mp_dd_div",
    "hala_mp_dd_sqrt",
    "hala_mp_dd_exp",
    "hala_mp_dd_log",
    "hala_mp_dd_sin",
    "hala_mp_dd_cos",
    "hala_mp_dd_pow",
    "hala_mp_trace_init",
    "hala_mp_trace_record",
    "hala_mp_promote_init",
    "hala_mp_promote_check",
    "hala_mp_trusted_from_f64",
    "hala_mp_trusted_from_dd",
    "hala_mp_trusted_verify",
    "hala_mp_session_init",
    "hala_mp_session_promote",
    "hala_mp_session_demote",
)

_MULTIPRECISION_ADVANCED_EXPORTS = (
    "hala_mp_dd_atan",
    "hala_mp_dd_atan2",
    "hala_mp_dd_tan",
    "hala_mp_dd_sinh",
    "hala_mp_dd_cosh",
    "hala_mp_dd_tanh",
    "hala_mp_dd_asin",
    "hala_mp_dd_acos",
    "hala_mp_dd_gamma",
    "hala_mp_dd_lgamma",
    "hala_mp_dd_erf",
)

_MULTIPRECISION_PUBLIC_OBJECTS = (
    "hala.numeric.DoubleDouble",
    "hala.numeric.PrecisionSwitchEvent",
    "hala.numeric.PrecisionSwitchTrace",
    "hala.numeric.PromotionCard",
    "hala.numeric.TrustedResult",
    "hala.numeric.PrecisionSession",
)

_MULTIPRECISION_ADVANCED_METHODS = (
    "atan",
    "atan2",
    "tan",
    "sinh",
    "cosh",
    "tanh",
    "asin",
    "acos",
    "gamma",
    "lgamma",
    "erf",
)

_QUASI_CODES = {
    "halton": HALA_RNG_QUASI_HALTON,
    "sobol": HALA_RNG_QUASI_SOBOL,
    "hammersley": HALA_RNG_QUASI_HAMMERSLEY,
}

_BOUNDARY_CODES = {
    "natural": HALA_SP_BC_NATURAL,
    "clamped": HALA_SP_BC_CLAMPED,
    "not_a_knot": HALA_SP_BC_NOT_A_KNOT,
    "periodic": HALA_SP_BC_PERIODIC,
}

_SPACING_CODES = {
    "uniform": HALA_GRID_UNIFORM,
    "log": HALA_GRID_LOG,
    "custom": HALA_GRID_CUSTOM,
}

_PARALLEL_CODES = {
    "serial": HALA_PARALLEL_SERIAL,
    "thread": HALA_PARALLEL_THREAD,
    "simd": HALA_PARALLEL_SIMD,
}

_SIMD_KERNEL_CODES = {
    "sum": HALA_SIMD_KERNEL_SUM_F64,
    "dot": HALA_SIMD_KERNEL_DOT_F64,
    "axpy": HALA_SIMD_KERNEL_AXPY_F64,
    "norm2": HALA_SIMD_KERNEL_NRM2_F64,
    "scal": HALA_SIMD_KERNEL_SCAL_F64,
    "copy": HALA_SIMD_KERNEL_COPY_F64,
    "abs_sum": HALA_SIMD_KERNEL_ASUM_F64,
    "max": HALA_SIMD_KERNEL_MAX_F64,
    "min": HALA_SIMD_KERNEL_MIN_F64,
    "vmul": HALA_SIMD_KERNEL_VMUL_F64,
    "vadd": HALA_SIMD_KERNEL_VADD_F64,
    "fill": HALA_SIMD_KERNEL_FILL_F64,
    "kahan_sum": HALA_SIMD_KERNEL_KAHAN_SUM_F64,
}

_DD_LANCZOS_COEFFS = (
    0.99999999999980993,
    676.5203681218851,
    -1259.1392167224028,
    771.32342877765313,
    -176.61502916214059,
    12.507343278686905,
    -0.13857109526572012,
    9.9843695780195716e-6,
    1.5056327351493116e-7,
)

_EXTENDED_PROMOTION_LADDER_READY: bool | None = None
_INTERVAL_EXPORTS_READY = False
_ROOTFIND_EXPORTS_READY = False
_UNITS_EXPORTS_READY = False
_QUALITY_EXPORTS_READY = False

HALA_IV_MAX_CONTRACTIONS = 64
HALA_RF_MAX_HISTORY = 256
HALA_RF_MAX_ROOTS = 64

HALA_IV_PROPER = 0
HALA_IV_EMPTY = 1
HALA_IV_ENTIRE = 2
HALA_IV_HALF_INF = 3
HALA_IV_POINT = 4
HALA_IV_INVALID = 5

HALA_IV_ASSERT_CONTAINS = 0
HALA_IV_ASSERT_EXCLUDES = 1
HALA_IV_ASSERT_POSITIVE = 2
HALA_IV_ASSERT_NEGATIVE = 3
HALA_IV_ASSERT_BOUNDED = 4
HALA_IV_ASSERT_MONOTONE = 5

HALA_RF_CONVERGED = 0
HALA_RF_MAX_ITER = 1
HALA_RF_BRACKET_LOST = 2
HALA_RF_DIVERGED = 3
HALA_RF_SINGULAR = 4


class HalaIv(_ct.Structure):
    _fields_ = [
        ("lo", _ct.c_double),
        ("hi", _ct.c_double),
    ]


class HalaIvBoundEvidence(_ct.Structure):
    _fields_ = [
        ("interval", HalaIv),
        ("width", _ct.c_double),
        ("midpoint", _ct.c_double),
        ("radius", _ct.c_double),
        ("relative_width", _ct.c_double),
        ("source", _ct.c_char_p),
    ]


class HalaIvContraction(_ct.Structure):
    _fields_ = [
        ("before", HalaIv),
        ("after", HalaIv),
        ("contraction_ratio", _ct.c_double),
        ("method", _ct.c_char_p),
        ("iteration", _ct.c_uint32),
    ]


class HalaIvContractionLog(_ct.Structure):
    _fields_ = [
        ("items", HalaIvContraction * HALA_IV_MAX_CONTRACTIONS),
        ("count", _ct.c_uint32),
    ]


class HalaIvAssertion(_ct.Structure):
    _fields_ = [
        ("type", _ct.c_int),
        ("interval", HalaIv),
        ("test_value", _ct.c_double),
        ("threshold", _ct.c_double),
        ("passed", _ct.c_int32),
        ("description", _ct.c_char_p),
    ]


class HalaRfHistoryEntry(_ct.Structure):
    _fields_ = [
        ("iteration", _ct.c_uint32),
        ("x", _ct.c_double),
        ("fx", _ct.c_double),
        ("error_est", _ct.c_double),
        ("step_size", _ct.c_double),
    ]


class HalaRfConvergenceCard(_ct.Structure):
    _fields_ = [
        ("entries", HalaRfHistoryEntry * HALA_RF_MAX_HISTORY),
        ("count", _ct.c_uint32),
        ("status", _ct.c_int),
        ("final_x", _ct.c_double),
        ("final_fx", _ct.c_double),
        ("final_error", _ct.c_double),
        ("total_iterations", _ct.c_uint32),
        ("function_evals", _ct.c_uint32),
        ("convergence_rate", _ct.c_double),
    ]


class HalaRfBracket(_ct.Structure):
    _fields_ = [
        ("a", _ct.c_double),
        ("b", _ct.c_double),
        ("fa", _ct.c_double),
        ("fb", _ct.c_double),
        ("valid", _ct.c_int32),
    ]


class HalaRfRoot(_ct.Structure):
    _fields_ = [
        ("x", _ct.c_double),
        ("fx", _ct.c_double),
        ("error_bound", _ct.c_double),
        ("multiplicity", _ct.c_int32),
        ("verified", _ct.c_int32),
    ]


class HalaRfRootSet(_ct.Structure):
    _fields_ = [
        ("roots", HalaRfRoot * HALA_RF_MAX_ROOTS),
        ("count", _ct.c_uint32),
    ]


class HalaRfMultiplicityReport(_ct.Structure):
    _fields_ = [
        ("x", _ct.c_double),
        ("multiplicity", _ct.c_int32),
        ("f_at_root", _ct.c_double),
        ("df_at_root", _ct.c_double),
        ("d2f_at_root", _ct.c_double),
        ("confirmed", _ct.c_int32),
    ]


class HalaRfOptions(_ct.Structure):
    _fields_ = [
        ("tol_abs", _ct.c_double),
        ("tol_rel", _ct.c_double),
        ("tol_f", _ct.c_double),
        ("max_iter", _ct.c_uint32),
        ("record_history", _ct.c_int32),
    ]


class HalaDimension(_ct.Structure):
    _fields_ = [
        ("exp", _ct.c_int8 * 7),
    ]


class HalaUnit(_ct.Structure):
    _fields_ = [
        ("scale", _ct.c_double),
        ("offset", _ct.c_double),
        ("dim", HalaDimension),
        ("symbol", _ct.c_char_p),
    ]


class HalaUnitConstraintCard(_ct.Structure):
    _fields_ = [
        ("expected_dim", HalaDimension),
        ("canonical_unit", _ct.POINTER(HalaUnit)),
        ("require_exact_unit", _ct.c_int32),
        ("allow_auto_convert", _ct.c_int32),
        ("context", _ct.c_char_p),
    ]


class HalaUnitAutoConversionRecord(_ct.Structure):
    _fields_ = [
        ("input_value", _ct.c_double),
        ("output_value", _ct.c_double),
        ("si_value", _ct.c_double),
        ("scale_ratio", _ct.c_double),
        ("source_offset", _ct.c_double),
        ("target_offset", _ct.c_double),
        ("source_unit", _ct.POINTER(HalaUnit)),
        ("target_unit", _ct.POINTER(HalaUnit)),
        ("context", _ct.c_char_p),
        ("compatible", _ct.c_int32),
        ("exact_match", _ct.c_int32),
        ("used_auto_conversion", _ct.c_int32),
    ]


class HalaUnitViolationEvidence(_ct.Structure):
    _fields_ = [
        ("context", _ct.c_char_p),
        ("reason", _ct.c_char_p),
        ("axis_name", _ct.c_char_p),
        ("expected_symbol", _ct.c_char_p),
        ("observed_symbol", _ct.c_char_p),
        ("expected_dim", HalaDimension),
        ("observed_dim", HalaDimension),
        ("compatible", _ct.c_int32),
        ("exact_match", _ct.c_int32),
        ("auto_convert_available", _ct.c_int32),
        ("first_mismatch_axis", _ct.c_int32),
        ("expected_exponent", _ct.c_int32),
        ("observed_exponent", _ct.c_int32),
    ]


class HalaQbCase(_ct.Structure):
    _fields_ = [
        ("name", _ct.c_char_p),
        ("input", _ct.c_double),
        ("expected", _ct.c_double),
        ("tolerance_ulp", _ct.c_int64),
    ]


class HalaQbResult(_ct.Structure):
    _fields_ = [
        ("name", _ct.c_char_p),
        ("computed", _ct.c_double),
        ("expected", _ct.c_double),
        ("abs_error", _ct.c_double),
        ("rel_error", _ct.c_double),
        ("ulp_error", _ct.c_int64),
        ("passed", _ct.c_int32),
    ]


class HalaQbReport(_ct.Structure):
    _fields_ = [
        ("total", _ct.c_int32),
        ("passed", _ct.c_int32),
        ("failed", _ct.c_int32),
        ("worst_ulp", _ct.c_int64),
        ("mean_ulp", _ct.c_double),
    ]


HalaRfFunc = _ct.CFUNCTYPE(_ct.c_double, _ct.c_double, _ct.c_void_p)
HalaRfFuncDf = _ct.CFUNCTYPE(None, _ct.c_double, _ct.c_void_p, _ct.POINTER(_ct.c_double), _ct.POINTER(_ct.c_double))
HalaQbCompute = _ct.CFUNCTYPE(_ct.c_double, _ct.c_char_p, _ct.c_double)


def _require_lib():
    lib = get_lib()
    if lib is None:
        raise RuntimeError("HaLa native C library is not available")
    return lib


def _configure_interval_exports() -> None:
    global _INTERVAL_EXPORTS_READY
    if _INTERVAL_EXPORTS_READY:
        return

    lib = _require_lib()
    signatures = (
        ("hala_iv_from_f64", (HalaIv,)),
        ("hala_iv_from_bounds", (HalaIv,)),
        ("hala_iv_from_midrad", (HalaIv,)),
        ("hala_iv_empty", (HalaIv,)),
        ("hala_iv_entire", (HalaIv,)),
    )
    for name, (restype,) in signatures:
        fn = getattr(lib, name, None)
        if fn is None:
            raise AttributeError(name)
        fn.restype = restype

    lib.hala_iv_from_f64.argtypes = (_ct.c_double,)
    lib.hala_iv_from_bounds.argtypes = (_ct.c_double, _ct.c_double)
    lib.hala_iv_from_midrad.argtypes = (_ct.c_double, _ct.c_double)
    lib.hala_iv_empty.argtypes = ()
    lib.hala_iv_entire.argtypes = ()

    lib.hala_iv_classify.argtypes = (HalaIv,)
    lib.hala_iv_classify.restype = _ct.c_int

    for name in ("hala_iv_width", "hala_iv_midpoint", "hala_iv_radius"):
        fn = getattr(lib, name, None)
        if fn is None:
            raise AttributeError(name)
        fn.argtypes = (HalaIv,)
        fn.restype = _ct.c_double

    for name in ("hala_iv_contains", "hala_iv_is_empty", "hala_iv_is_entire"):
        fn = getattr(lib, name, None)
        if fn is None:
            raise AttributeError(name)
        fn.restype = _ct.c_int32

    lib.hala_iv_contains.argtypes = (HalaIv, _ct.c_double)
    lib.hala_iv_is_empty.argtypes = (HalaIv,)
    lib.hala_iv_is_entire.argtypes = (HalaIv,)

    for name in ("hala_iv_contains_iv", "hala_iv_overlaps"):
        fn = getattr(lib, name, None)
        if fn is None:
            raise AttributeError(name)
        fn.argtypes = (HalaIv, HalaIv)
        fn.restype = _ct.c_int32

    for name in (
        "hala_iv_add",
        "hala_iv_sub",
        "hala_iv_mul",
        "hala_iv_div",
        "hala_iv_neg",
        "hala_iv_abs",
        "hala_iv_sqr",
        "hala_iv_sqrt",
        "hala_iv_recip",
        "hala_iv_intersect",
        "hala_iv_hull",
    ):
        fn = getattr(lib, name, None)
        if fn is None:
            raise AttributeError(name)
        fn.restype = HalaIv

    for name in ("hala_iv_add", "hala_iv_sub", "hala_iv_mul", "hala_iv_div", "hala_iv_intersect", "hala_iv_hull"):
        getattr(lib, name).argtypes = (HalaIv, HalaIv)

    for name in ("hala_iv_neg", "hala_iv_abs", "hala_iv_sqr", "hala_iv_sqrt", "hala_iv_recip"):
        getattr(lib, name).argtypes = (HalaIv,)

    for name in ("hala_iv_add_f64", "hala_iv_mul_f64"):
        fn = getattr(lib, name, None)
        if fn is None:
            raise AttributeError(name)
        fn.argtypes = (HalaIv, _ct.c_double)
        fn.restype = HalaIv

    lib.hala_iv_bound_evidence.argtypes = (HalaIv, _ct.c_char_p, _ct.POINTER(HalaIvBoundEvidence))
    lib.hala_iv_bound_evidence.restype = _ct.c_int

    lib.hala_iv_contraction_log_init.argtypes = (_ct.POINTER(HalaIvContractionLog),)
    lib.hala_iv_contraction_log_init.restype = _ct.c_int
    lib.hala_iv_contraction_record.argtypes = (
        _ct.POINTER(HalaIvContractionLog),
        HalaIv,
        HalaIv,
        _ct.c_char_p,
        _ct.c_uint32,
    )
    lib.hala_iv_contraction_record.restype = _ct.c_int

    lib.hala_iv_assert_contains.argtypes = (HalaIv, _ct.c_double, _ct.c_char_p)
    lib.hala_iv_assert_contains.restype = HalaIvAssertion
    for name in ("hala_iv_assert_positive", "hala_iv_assert_negative"):
        fn = getattr(lib, name, None)
        if fn is None:
            raise AttributeError(name)
        fn.argtypes = (HalaIv, _ct.c_char_p)
        fn.restype = HalaIvAssertion
    lib.hala_iv_assert_bounded.argtypes = (HalaIv, _ct.c_double, _ct.c_char_p)
    lib.hala_iv_assert_bounded.restype = HalaIvAssertion

    _INTERVAL_EXPORTS_READY = True


def _configure_rootfind_exports() -> None:
    global _ROOTFIND_EXPORTS_READY
    if _ROOTFIND_EXPORTS_READY:
        return

    lib = _require_lib()
    signatures = {
        "hala_rf_options_default": (_ct.c_int, (_ct.POINTER(HalaRfOptions),)),
        "hala_rf_bisection": (_ct.c_int, (HalaRfFunc, _ct.c_void_p, _ct.c_double, _ct.c_double, _ct.POINTER(HalaRfOptions), _ct.POINTER(HalaRfConvergenceCard))),
        "hala_rf_brent": (_ct.c_int, (HalaRfFunc, _ct.c_void_p, _ct.c_double, _ct.c_double, _ct.POINTER(HalaRfOptions), _ct.POINTER(HalaRfConvergenceCard))),
        "hala_rf_illinois": (_ct.c_int, (HalaRfFunc, _ct.c_void_p, _ct.c_double, _ct.c_double, _ct.POINTER(HalaRfOptions), _ct.POINTER(HalaRfConvergenceCard))),
        "hala_rf_ridder": (_ct.c_int, (HalaRfFunc, _ct.c_void_p, _ct.c_double, _ct.c_double, _ct.POINTER(HalaRfOptions), _ct.POINTER(HalaRfConvergenceCard))),
        "hala_rf_newton": (_ct.c_int, (HalaRfFuncDf, _ct.c_void_p, _ct.c_double, _ct.POINTER(HalaRfOptions), _ct.POINTER(HalaRfConvergenceCard))),
        "hala_rf_secant": (_ct.c_int, (HalaRfFunc, _ct.c_void_p, _ct.c_double, _ct.c_double, _ct.POINTER(HalaRfOptions), _ct.POINTER(HalaRfConvergenceCard))),
        "hala_rf_halley": (_ct.c_int, (HalaRfFunc, _ct.c_void_p, _ct.c_double, _ct.POINTER(HalaRfOptions), _ct.POINTER(HalaRfConvergenceCard))),
        "hala_rf_bracket_find": (_ct.c_int, (HalaRfFunc, _ct.c_void_p, _ct.c_double, _ct.c_double, _ct.c_uint32, _ct.POINTER(HalaRfBracket))),
        "hala_rf_bracket_subdivide": (_ct.c_int, (HalaRfFunc, _ct.c_void_p, _ct.c_double, _ct.c_double, _ct.c_uint32, _ct.POINTER(HalaRfBracket), _ct.POINTER(_ct.c_uint32))),
        "hala_rf_detect_multiplicity": (_ct.c_int, (HalaRfFunc, _ct.c_void_p, _ct.c_double, _ct.POINTER(HalaRfMultiplicityReport))),
        "hala_rf_poly_roots": (_ct.c_int, (_ct.POINTER(_ct.c_double), _ct.c_int32, _ct.POINTER(_ct.c_double), _ct.POINTER(_ct.c_double), _ct.POINTER(_ct.c_int32))),
        "hala_rf_root_set_init": (_ct.c_int, (_ct.POINTER(HalaRfRootSet),)),
        "hala_rf_root_set_add": (_ct.c_int, (_ct.POINTER(HalaRfRootSet), _ct.c_double, _ct.c_double, _ct.c_double, _ct.c_int32)),
        "hala_rf_root_set_sort": (_ct.c_int, (_ct.POINTER(HalaRfRootSet),)),
        "hala_rf_root_set_dedup": (_ct.c_int, (_ct.POINTER(HalaRfRootSet), _ct.c_double)),
        "hala_rf_estimate_convergence_rate": (_ct.c_double, (_ct.POINTER(HalaRfConvergenceCard),)),
    }
    for name, (restype, argtypes) in signatures.items():
        fn = getattr(lib, name, None)
        if fn is None:
            raise AttributeError(name)
        fn.argtypes = argtypes
        fn.restype = restype

    _ROOTFIND_EXPORTS_READY = True


def _configure_units_exports() -> None:
    global _UNITS_EXPORTS_READY
    if _UNITS_EXPORTS_READY:
        return

    lib = _require_lib()

    lib.hala_dimension_eq.argtypes = (HalaDimension, HalaDimension)
    lib.hala_dimension_eq.restype = _ct.c_int
    for name in ("hala_dimension_mul", "hala_dimension_div", "hala_dimension_pow", "hala_dimension_none"):
        fn = getattr(lib, name, None)
        if fn is None:
            raise AttributeError(name)
        fn.restype = HalaDimension
    lib.hala_dimension_mul.argtypes = (HalaDimension, HalaDimension)
    lib.hala_dimension_div.argtypes = (HalaDimension, HalaDimension)
    lib.hala_dimension_pow.argtypes = (HalaDimension, _ct.c_int)
    lib.hala_dimension_none.argtypes = ()

    lib.hala_unit_convert.argtypes = (
        _ct.c_double,
        _ct.POINTER(HalaUnit),
        _ct.POINTER(HalaUnit),
        _ct.POINTER(_ct.c_int),
    )
    lib.hala_unit_convert.restype = _ct.c_double
    lib.hala_unit_compatible.argtypes = (_ct.POINTER(HalaUnit), _ct.POINTER(HalaUnit))
    lib.hala_unit_compatible.restype = _ct.c_int

    lib.hala_unit_constraint_card_from_unit.argtypes = (
        _ct.POINTER(HalaUnitConstraintCard),
        _ct.POINTER(HalaUnit),
        _ct.c_int32,
        _ct.c_int32,
        _ct.c_char_p,
    )
    lib.hala_unit_constraint_card_from_unit.restype = _ct.c_int
    lib.hala_unit_constraint_card_from_dimension.argtypes = (
        _ct.POINTER(HalaUnitConstraintCard),
        HalaDimension,
        _ct.c_char_p,
    )
    lib.hala_unit_constraint_card_from_dimension.restype = _ct.c_int
    lib.hala_unit_constraint_card_accepts.argtypes = (
        _ct.POINTER(HalaUnitConstraintCard),
        _ct.POINTER(HalaUnit),
        _ct.POINTER(HalaUnitViolationEvidence),
    )
    lib.hala_unit_constraint_card_accepts.restype = _ct.c_int32

    lib.hala_unit_convert_record.argtypes = (
        _ct.c_double,
        _ct.POINTER(HalaUnit),
        _ct.POINTER(HalaUnit),
        _ct.c_char_p,
        _ct.POINTER(HalaUnitAutoConversionRecord),
    )
    lib.hala_unit_convert_record.restype = _ct.c_int
    lib.hala_unit_violation_evidence_build.argtypes = (
        _ct.POINTER(HalaUnitConstraintCard),
        _ct.POINTER(HalaUnit),
        _ct.POINTER(HalaUnitViolationEvidence),
    )
    lib.hala_unit_violation_evidence_build.restype = _ct.c_int

    lib.hala_unit_lookup.argtypes = (_ct.c_char_p,)
    lib.hala_unit_lookup.restype = _ct.POINTER(HalaUnit)

    for name in (
        "hala_unit_meter",
        "hala_unit_kilogram",
        "hala_unit_second",
        "hala_unit_ampere",
        "hala_unit_kelvin",
        "hala_unit_mole",
        "hala_unit_candela",
        "hala_unit_newton",
        "hala_unit_joule",
        "hala_unit_watt",
        "hala_unit_pascal",
        "hala_unit_hertz",
        "hala_unit_volt",
        "hala_unit_ohm",
        "hala_unit_celsius",
        "hala_unit_kilometer",
        "hala_unit_gram",
        "hala_unit_minute",
        "hala_unit_hour",
        "hala_unit_electronvolt",
    ):
        fn = getattr(lib, name, None)
        if fn is None:
            raise AttributeError(name)
        fn.argtypes = ()
        fn.restype = _ct.POINTER(HalaUnit)

    _UNITS_EXPORTS_READY = True


def _interval_lib():
    _configure_interval_exports()
    return _require_lib()


def _rootfind_lib():
    _configure_rootfind_exports()
    return _require_lib()


def _units_lib():
    _configure_units_exports()
    return _require_lib()


def _configure_quality_exports() -> None:
    global _QUALITY_EXPORTS_READY
    if _QUALITY_EXPORTS_READY:
        return

    lib = _require_lib()
    lib.hala_qb_run.argtypes = (
        _ct.POINTER(HalaQbCase),
        _ct.c_int32,
        HalaQbCompute,
        _ct.POINTER(HalaQbResult),
        _ct.POINTER(HalaQbReport),
    )
    lib.hala_qb_run.restype = _ct.c_int
    lib.hala_qb_regression_check.argtypes = (
        _ct.POINTER(HalaQbReport),
        _ct.POINTER(HalaQbReport),
    )
    lib.hala_qb_regression_check.restype = _ct.c_int32
    _QUALITY_EXPORTS_READY = True


def _quality_lib():
    _configure_quality_exports()
    return _require_lib()


def _maybe_quality_lib():
    try:
        return _quality_lib()
    except (AttributeError, RuntimeError):
        return None


def _check_status(status: int, op: str) -> None:
    if int(status) != HALA_OK:
        raise ValueError(f"{op} failed with status {int(status)}")


def _decode(value: bytes | None) -> str:
    return value.decode("utf-8") if value else ""


def _decode_optional(value: bytes | None) -> str | None:
    return value.decode("utf-8") if value else None


def _as_f64_1d(values, name: str) -> _np.ndarray:
    array = _np.ascontiguousarray(_np.asarray(values, dtype=_np.float64))
    if array.ndim != 1:
        raise ValueError(f"{name} must be a 1D array")
    return array


def _as_dd(value) -> HalaMpDd:
    if isinstance(value, DoubleDouble):
        return value._value
    return DoubleDouble(value)._value


def _as_double_double(value) -> "DoubleDouble":
    if isinstance(value, DoubleDouble):
        return value
    return DoubleDouble(value)


def _dd_unary_export(name: str):
    lib = _require_lib()
    if not hasattr(lib, name):
        return None
    fn = getattr(lib, name)
    fn.argtypes = (HalaMpDd,)
    fn.restype = HalaMpDd
    return fn


def _dd_binary_export(name: str):
    lib = _require_lib()
    if not hasattr(lib, name):
        return None
    fn = getattr(lib, name)
    fn.argtypes = (HalaMpDd, HalaMpDd)
    fn.restype = HalaMpDd
    return fn


def _precision_code(value) -> int:
    if isinstance(value, str):
        return _PRECISION_CODES[value]
    return int(value)


def _precision_name(value: int) -> str:
    return _PRECISION_NAMES.get(int(value), str(int(value)))


def _promotion_code(value) -> int:
    if isinstance(value, str):
        return _PROMOTION_CODES[value]
    return int(value)


def _next_precision_code(value: int) -> int:
    value = int(value)
    if value <= HALA_MP_PREC_F64:
        return HALA_MP_PREC_DD
    if value == HALA_MP_PREC_DD:
        return HALA_MP_PREC_QD
    return HALA_MP_PREC_ARB


def _prev_precision_code(value: int) -> int:
    value = int(value)
    if value >= HALA_MP_PREC_ARB:
        return HALA_MP_PREC_QD
    if value == HALA_MP_PREC_QD:
        return HALA_MP_PREC_DD
    return HALA_MP_PREC_F64


def _card_current_precision_code(card: HalaMpPromoteCard) -> int:
    precision = HALA_MP_PREC_F64
    promotions_left = int(card.promotions_done)
    max_precision = int(card.max_prec)
    while promotions_left > 0 and precision < max_precision:
        precision = _next_precision_code(precision)
        promotions_left -= 1
    return precision


def _mp_promote_check_local(
    card: HalaMpPromoteCard,
    digits_lost: float,
    condition_number: float,
) -> int:
    current = _card_current_precision_code(card)
    policy = int(card.policy)

    if policy == HALA_MP_PROMOTE_NEVER:
        return current

    if policy == HALA_MP_PROMOTE_ON_LOSS:
        should_promote = digits_lost > float(card.loss_threshold)
    elif policy == HALA_MP_PROMOTE_ON_ILL:
        should_promote = (
            condition_number > float(card.condition_threshold)
            or digits_lost > float(card.loss_threshold)
        )
    elif policy == HALA_MP_PROMOTE_ALWAYS:
        should_promote = True
    else:
        return current

    if not should_promote:
        return current

    if current < int(card.max_prec):
        card.promotions_done = int(card.promotions_done) + 1
        return _next_precision_code(current)
    return current


def _runtime_supports_extended_promotion_ladder() -> bool:
    global _EXTENDED_PROMOTION_LADDER_READY
    if _EXTENDED_PROMOTION_LADDER_READY is not None:
        return _EXTENDED_PROMOTION_LADDER_READY

    try:
        lib = _require_lib()

        probe_card = HalaMpPromoteCard()
        if int(
            lib.hala_mp_promote_init(
                _ct.byref(probe_card),
                HALA_MP_PROMOTE_ON_ILL,
                HALA_MP_PREC_ARB,
            )
        ) != HALA_OK:
            _EXTENDED_PROMOTION_LADDER_READY = False
            return False

        promotion_probe = [
            int(lib.hala_mp_promote_check(_ct.byref(probe_card), 0.0, 1.0)),
            int(lib.hala_mp_promote_check(_ct.byref(probe_card), 5.0, 1.0)),
            int(lib.hala_mp_promote_check(_ct.byref(probe_card), 0.0, 1.0e12)),
            int(lib.hala_mp_promote_check(_ct.byref(probe_card), 8.0, 1.0e12)),
        ]

        probe_session = HalaMpSession()
        if int(
            lib.hala_mp_session_init(
                _ct.byref(probe_session),
                HALA_MP_PREC_F64,
                HALA_MP_PROMOTE_ALWAYS,
            )
        ) != HALA_OK:
            _EXTENDED_PROMOTION_LADDER_READY = False
            return False

        promote_reason = _ct.c_char_p(b"hala_mp_promote_probe")
        demote_reason = _ct.c_char_p(b"hala_mp_demote_probe")
        session_promotions = [
            int(lib.hala_mp_session_promote(_ct.byref(probe_session), promote_reason)),
            int(lib.hala_mp_session_promote(_ct.byref(probe_session), promote_reason)),
            int(lib.hala_mp_session_promote(_ct.byref(probe_session), promote_reason)),
        ]
        session_demotions = [
            int(lib.hala_mp_session_demote(_ct.byref(probe_session), demote_reason)),
            int(lib.hala_mp_session_demote(_ct.byref(probe_session), demote_reason)),
            int(lib.hala_mp_session_demote(_ct.byref(probe_session), demote_reason)),
        ]

        _EXTENDED_PROMOTION_LADDER_READY = (
            promotion_probe == [HALA_MP_PREC_F64, HALA_MP_PREC_DD, HALA_MP_PREC_QD, HALA_MP_PREC_ARB]
            and session_promotions == [HALA_MP_PREC_DD, HALA_MP_PREC_QD, HALA_MP_PREC_ARB]
            and session_demotions == [HALA_MP_PREC_QD, HALA_MP_PREC_DD, HALA_MP_PREC_F64]
        )
    except Exception:
        _EXTENDED_PROMOTION_LADDER_READY = False

    return bool(_EXTENDED_PROMOTION_LADDER_READY)


def multiprecision_backend_report() -> dict[str, object]:
    lib = get_lib()
    core_exports = tuple(
        name for name in _MULTIPRECISION_CORE_EXPORTS
        if lib is not None and hasattr(lib, name)
    )
    advanced_exports = tuple(
        name for name in _MULTIPRECISION_ADVANCED_EXPORTS
        if lib is not None and hasattr(lib, name)
    )
    extended_ladder_ready = False
    if lib is not None:
        try:
            extended_ladder_ready = _runtime_supports_extended_promotion_ladder()
        except Exception:
            extended_ladder_ready = False

    return {
        "topic": 3,
        "title": "High-Precision Computing & Multi-Precision Workflow",
        "native_library_loaded": lib is not None,
        "core_exports": core_exports,
        "missing_core_exports": tuple(
            name for name in _MULTIPRECISION_CORE_EXPORTS if name not in core_exports
        ),
        "advanced_exports": advanced_exports,
        "missing_advanced_exports": tuple(
            name for name in _MULTIPRECISION_ADVANCED_EXPORTS if name not in advanced_exports
        ),
        "extended_promotion_ladder_ready": bool(extended_ladder_ready),
        "dd_core_ready": len(core_exports) == len(_MULTIPRECISION_CORE_EXPORTS),
        "dd_advanced_ready": len(advanced_exports) == len(_MULTIPRECISION_ADVANCED_EXPORTS),
        "public_objects": _MULTIPRECISION_PUBLIC_OBJECTS,
        "advanced_double_double_methods": _MULTIPRECISION_ADVANCED_METHODS,
        "serialization_methods": (
            "hala.numeric.DoubleDouble.to_dict",
            "hala.numeric.PrecisionSwitchEvent.to_dict",
            "hala.numeric.PrecisionSwitchTrace.to_dict",
            "hala.numeric.PromotionCard.to_dict",
            "hala.numeric.TrustedResult.to_dict",
            "hala.numeric.PrecisionSession.to_dict",
        ),
    }


def _quasi_code(value) -> int:
    if isinstance(value, str):
        return _QUASI_CODES[value]
    return int(value)


def _spacing_code(value) -> int:
    if isinstance(value, str):
        return _SPACING_CODES[value]
    return int(value)


def _parallel_code(value) -> int:
    if isinstance(value, str):
        return _PARALLEL_CODES[value]
    return int(value)


def _simd_kernel_code(value) -> int:
    if isinstance(value, str):
        return _SIMD_KERNEL_CODES[value]
    return int(value)


class IntervalClass(str, Enum):
    PROPER = "proper"
    EMPTY = "empty"
    ENTIRE = "entire"
    HALF_INF = "half_infinite"
    POINT = "point"
    INVALID = "invalid"


class IntervalAssertionType(str, Enum):
    CONTAINS = "contains"
    EXCLUDES = "excludes"
    POSITIVE = "positive"
    NEGATIVE = "negative"
    BOUNDED = "bounded"
    MONOTONE = "monotone"


class RootSolverStatus(str, Enum):
    CONVERGED = "converged"
    MAX_ITER = "max_iter"
    BRACKET_LOST = "bracket_lost"
    DIVERGED = "diverged"
    SINGULAR = "singular"


_INTERVAL_CLASS_BY_CODE = {
    HALA_IV_PROPER: IntervalClass.PROPER,
    HALA_IV_EMPTY: IntervalClass.EMPTY,
    HALA_IV_ENTIRE: IntervalClass.ENTIRE,
    HALA_IV_HALF_INF: IntervalClass.HALF_INF,
    HALA_IV_POINT: IntervalClass.POINT,
    HALA_IV_INVALID: IntervalClass.INVALID,
}

_INTERVAL_ASSERTION_BY_CODE = {
    HALA_IV_ASSERT_CONTAINS: IntervalAssertionType.CONTAINS,
    HALA_IV_ASSERT_EXCLUDES: IntervalAssertionType.EXCLUDES,
    HALA_IV_ASSERT_POSITIVE: IntervalAssertionType.POSITIVE,
    HALA_IV_ASSERT_NEGATIVE: IntervalAssertionType.NEGATIVE,
    HALA_IV_ASSERT_BOUNDED: IntervalAssertionType.BOUNDED,
    HALA_IV_ASSERT_MONOTONE: IntervalAssertionType.MONOTONE,
}

_ROOT_STATUS_BY_CODE = {
    HALA_RF_CONVERGED: RootSolverStatus.CONVERGED,
    HALA_RF_MAX_ITER: RootSolverStatus.MAX_ITER,
    HALA_RF_BRACKET_LOST: RootSolverStatus.BRACKET_LOST,
    HALA_RF_DIVERGED: RootSolverStatus.DIVERGED,
    HALA_RF_SINGULAR: RootSolverStatus.SINGULAR,
}


def _interval_class(code: int) -> IntervalClass:
    return _INTERVAL_CLASS_BY_CODE.get(int(code), IntervalClass.INVALID)


def _interval_assertion_type(code: int) -> IntervalAssertionType:
    return _INTERVAL_ASSERTION_BY_CODE.get(int(code), IntervalAssertionType.CONTAINS)


def _root_solver_status(code: int) -> RootSolverStatus:
    return _ROOT_STATUS_BY_CODE.get(int(code), RootSolverStatus.DIVERGED)


@dataclass(frozen=True)
class Interval:
    lo: float
    hi: float

    def __post_init__(self) -> None:
        object.__setattr__(self, "lo", float(self.lo))
        object.__setattr__(self, "hi", float(self.hi))

    @classmethod
    def _from_c(cls, value: HalaIv) -> "Interval":
        return cls(float(value.lo), float(value.hi))

    @classmethod
    def _coerce(cls, value, name: str) -> "Interval":
        if isinstance(value, cls):
            return value
        if isinstance(value, HalaIv):
            return cls._from_c(value)
        if isinstance(value, (int, float, _np.integer, _np.floating)):
            return cls.from_f64(float(value))
        raise TypeError(f"{name} must be an Interval or real scalar")

    def to_c(self) -> HalaIv:
        return HalaIv(self.lo, self.hi)

    @classmethod
    def from_f64(cls, value: float) -> "Interval":
        return cls._from_c(_interval_lib().hala_iv_from_f64(float(value)))

    @classmethod
    def from_value(cls, value: float) -> "Interval":
        return cls.from_f64(value)

    @classmethod
    def from_bounds(cls, lo: float, hi: float) -> "Interval":
        return cls._from_c(_interval_lib().hala_iv_from_bounds(float(lo), float(hi)))

    @classmethod
    def from_midrad(cls, midpoint: float, radius: float) -> "Interval":
        return cls._from_c(_interval_lib().hala_iv_from_midrad(float(midpoint), float(radius)))

    @classmethod
    def empty(cls) -> "Interval":
        return cls._from_c(_interval_lib().hala_iv_empty())

    @classmethod
    def entire(cls) -> "Interval":
        return cls._from_c(_interval_lib().hala_iv_entire())

    def classify(self) -> IntervalClass:
        return _interval_class(_interval_lib().hala_iv_classify(self.to_c()))

    def width(self) -> float:
        return float(_interval_lib().hala_iv_width(self.to_c()))

    def midpoint(self) -> float:
        return float(_interval_lib().hala_iv_midpoint(self.to_c()))

    def radius(self) -> float:
        return float(_interval_lib().hala_iv_radius(self.to_c()))

    def contains(self, value: float) -> bool:
        return bool(_interval_lib().hala_iv_contains(self.to_c(), float(value)))

    def contains_interval(self, other) -> bool:
        rhs = self._coerce(other, "other")
        return bool(_interval_lib().hala_iv_contains_iv(self.to_c(), rhs.to_c()))

    def overlaps(self, other) -> bool:
        rhs = self._coerce(other, "other")
        return bool(_interval_lib().hala_iv_overlaps(self.to_c(), rhs.to_c()))

    def is_empty(self) -> bool:
        return bool(_interval_lib().hala_iv_is_empty(self.to_c()))

    def is_entire(self) -> bool:
        return bool(_interval_lib().hala_iv_is_entire(self.to_c()))

    def absolute(self) -> "Interval":
        return self._from_c(_interval_lib().hala_iv_abs(self.to_c()))

    def square(self) -> "Interval":
        return self._from_c(_interval_lib().hala_iv_sqr(self.to_c()))

    def sqr(self) -> "Interval":
        return self.square()

    def sqrt(self) -> "Interval":
        return self._from_c(_interval_lib().hala_iv_sqrt(self.to_c()))

    def reciprocal(self) -> "Interval":
        return self._from_c(_interval_lib().hala_iv_recip(self.to_c()))

    def recip(self) -> "Interval":
        return self.reciprocal()

    def add_scalar(self, value: float) -> "Interval":
        return self._from_c(_interval_lib().hala_iv_add_f64(self.to_c(), float(value)))

    def mul_scalar(self, value: float) -> "Interval":
        return self._from_c(_interval_lib().hala_iv_mul_f64(self.to_c(), float(value)))

    def intersect(self, other) -> "Interval":
        rhs = self._coerce(other, "other")
        return self._from_c(_interval_lib().hala_iv_intersect(self.to_c(), rhs.to_c()))

    def hull(self, other) -> "Interval":
        rhs = self._coerce(other, "other")
        return self._from_c(_interval_lib().hala_iv_hull(self.to_c(), rhs.to_c()))

    def bound_evidence(self, source: str = "") -> "BoundEvidence":
        lib = _interval_lib()
        out = HalaIvBoundEvidence()
        source_bytes = source.encode("utf-8")
        _check_status(
            lib.hala_iv_bound_evidence(self.to_c(), _ct.c_char_p(source_bytes), _ct.byref(out)),
            "hala_iv_bound_evidence",
        )
        return BoundEvidence(
            self._from_c(out.interval),
            float(out.width),
            float(out.midpoint),
            float(out.radius),
            float(out.relative_width),
            source,
        )

    def assert_contains(self, value: float, description: str = "") -> "IntervalAssertion":
        lib = _interval_lib()
        desc_bytes = description.encode("utf-8")
        result = lib.hala_iv_assert_contains(self.to_c(), float(value), _ct.c_char_p(desc_bytes))
        return _copy_interval_assertion(result, description)

    def assert_positive(self, description: str = "") -> "IntervalAssertion":
        lib = _interval_lib()
        desc_bytes = description.encode("utf-8")
        result = lib.hala_iv_assert_positive(self.to_c(), _ct.c_char_p(desc_bytes))
        return _copy_interval_assertion(result, description)

    def assert_negative(self, description: str = "") -> "IntervalAssertion":
        lib = _interval_lib()
        desc_bytes = description.encode("utf-8")
        result = lib.hala_iv_assert_negative(self.to_c(), _ct.c_char_p(desc_bytes))
        return _copy_interval_assertion(result, description)

    def assert_bounded(self, threshold: float, description: str = "") -> "IntervalAssertion":
        lib = _interval_lib()
        desc_bytes = description.encode("utf-8")
        result = lib.hala_iv_assert_bounded(
            self.to_c(),
            float(threshold),
            _ct.c_char_p(desc_bytes),
        )
        return _copy_interval_assertion(result, description)

    def newton_step(
        self,
        f: Callable[["Interval"], "Interval | float"],
        df: Callable[["Interval"], "Interval | float"],
    ) -> "Interval":
        return interval_newton_step(f, df, self)

    def __contains__(self, value) -> bool:
        return self.contains(float(value))

    def __add__(self, other) -> "Interval":
        rhs = self._coerce(other, "other")
        return self._from_c(_interval_lib().hala_iv_add(self.to_c(), rhs.to_c()))

    def __radd__(self, other) -> "Interval":
        return self._coerce(other, "other") + self

    def __sub__(self, other) -> "Interval":
        rhs = self._coerce(other, "other")
        return self._from_c(_interval_lib().hala_iv_sub(self.to_c(), rhs.to_c()))

    def __rsub__(self, other) -> "Interval":
        return self._coerce(other, "other") - self

    def __mul__(self, other) -> "Interval":
        rhs = self._coerce(other, "other")
        return self._from_c(_interval_lib().hala_iv_mul(self.to_c(), rhs.to_c()))

    def __rmul__(self, other) -> "Interval":
        return self._coerce(other, "other") * self

    def __truediv__(self, other) -> "Interval":
        rhs = self._coerce(other, "other")
        return self._from_c(_interval_lib().hala_iv_div(self.to_c(), rhs.to_c()))

    def __rtruediv__(self, other) -> "Interval":
        return self._coerce(other, "other") / self

    def __neg__(self) -> "Interval":
        return self._from_c(_interval_lib().hala_iv_neg(self.to_c()))

    def __abs__(self) -> "Interval":
        return self.absolute()

    def __str__(self) -> str:
        return f"[{self.lo:.16e}, {self.hi:.16e}]"


@dataclass(frozen=True)
class BoundEvidence:
    interval: Interval
    width: float
    midpoint: float
    radius: float
    relative_width: float
    source: str


@dataclass(frozen=True)
class ContractionRecord:
    before: Interval
    after: Interval
    contraction_ratio: float
    method: str
    iteration: int


@dataclass(frozen=True)
class IntervalAssertion:
    assertion_type: IntervalAssertionType
    interval: Interval
    test_value: float
    threshold: float
    passed: bool
    description: str


def _copy_interval_assertion(result: HalaIvAssertion, description: str) -> IntervalAssertion:
    return IntervalAssertion(
        _interval_assertion_type(result.type),
        Interval._from_c(result.interval),
        float(result.test_value),
        float(result.threshold),
        bool(result.passed),
        description if description else _decode(result.description),
    )


def _copy_contraction_record(record: HalaIvContraction) -> ContractionRecord:
    return ContractionRecord(
        Interval._from_c(record.before),
        Interval._from_c(record.after),
        float(record.contraction_ratio),
        _decode(record.method),
        int(record.iteration),
    )


class ContractionLog:
    def __init__(self):
        lib = _interval_lib()
        self._log = HalaIvContractionLog()
        self._method_refs: list[bytes] = []
        _check_status(lib.hala_iv_contraction_log_init(_ct.byref(self._log)), "hala_iv_contraction_log_init")

    def record(self, before, after, method: str = "", iteration: int = 0) -> "ContractionLog":
        lib = _interval_lib()
        before_iv = Interval._coerce(before, "before")
        after_iv = Interval._coerce(after, "after")
        method_bytes = method.encode("utf-8")
        self._method_refs.append(method_bytes)
        _check_status(
            lib.hala_iv_contraction_record(
                _ct.byref(self._log),
                before_iv.to_c(),
                after_iv.to_c(),
                _ct.c_char_p(method_bytes),
                int(iteration),
            ),
            "hala_iv_contraction_record",
        )
        return self

    @property
    def count(self) -> int:
        return int(self._log.count)

    @property
    def items(self) -> tuple[ContractionRecord, ...]:
        return tuple(_copy_contraction_record(self._log.items[index]) for index in range(self.count))

    def __len__(self) -> int:
        return self.count


def interval_newton_step(
    f: Callable[[Interval], "Interval | float"],
    df: Callable[[Interval], "Interval | float"],
    interval,
) -> Interval:
    if not callable(f):
        raise TypeError("f must be callable")
    if not callable(df):
        raise TypeError("df must be callable")

    x = Interval._coerce(interval, "interval")
    midpoint = Interval.from_f64(x.midpoint())
    fm = Interval._coerce(f(midpoint), "f(midpoint)")
    dfx = Interval._coerce(df(x), "df(interval)")
    if dfx.lo <= 0.0 and dfx.hi >= 0.0:
        return x
    return (midpoint - (fm / dfx)).intersect(x)


@dataclass(frozen=True)
class RootHistoryEntry:
    iteration: int
    x: float
    fx: float
    error_est: float
    step_size: float


@dataclass(frozen=True)
class RootConvergenceCard:
    entries: tuple[RootHistoryEntry, ...]
    status: RootSolverStatus
    final_x: float
    final_fx: float
    final_error: float
    total_iterations: int
    function_evals: int
    convergence_rate: float

    @property
    def converged(self) -> bool:
        return self.status == RootSolverStatus.CONVERGED


@dataclass(frozen=True)
class RootBracket:
    a: float
    b: float
    fa: float
    fb: float
    valid: bool

    @property
    def width(self) -> float:
        return abs(self.b - self.a)

    @property
    def midpoint(self) -> float:
        return 0.5 * (self.a + self.b)


@dataclass(frozen=True)
class RootCandidate:
    x: float
    fx: float
    error_bound: float
    multiplicity: int
    verified: bool


@dataclass(frozen=True)
class RootMultiplicityReport:
    x: float
    multiplicity: int
    f_at_root: float
    df_at_root: float
    d2f_at_root: float
    confirmed: bool


@dataclass(frozen=True)
class RootFindOptions:
    tol_abs: float
    tol_rel: float
    tol_f: float
    max_iter: int
    record_history: bool = True

    @classmethod
    def default(cls) -> "RootFindOptions":
        return rootfind_default_options()


def _copy_root_history_entry(entry: HalaRfHistoryEntry) -> RootHistoryEntry:
    return RootHistoryEntry(
        int(entry.iteration),
        float(entry.x),
        float(entry.fx),
        float(entry.error_est),
        float(entry.step_size),
    )


def _copy_root_bracket(bracket: HalaRfBracket) -> RootBracket:
    return RootBracket(
        float(bracket.a),
        float(bracket.b),
        float(bracket.fa),
        float(bracket.fb),
        bool(bracket.valid),
    )


def _copy_root_candidate(root: HalaRfRoot) -> RootCandidate:
    return RootCandidate(
        float(root.x),
        float(root.fx),
        float(root.error_bound),
        int(root.multiplicity),
        bool(root.verified),
    )


def _copy_root_multiplicity_report(report: HalaRfMultiplicityReport) -> RootMultiplicityReport:
    return RootMultiplicityReport(
        float(report.x),
        int(report.multiplicity),
        float(report.f_at_root),
        float(report.df_at_root),
        float(report.d2f_at_root),
        bool(report.confirmed),
    )


def _copy_root_options(options: HalaRfOptions) -> RootFindOptions:
    return RootFindOptions(
        float(options.tol_abs),
        float(options.tol_rel),
        float(options.tol_f),
        int(options.max_iter),
        bool(options.record_history),
    )


def _root_options_to_c(options: RootFindOptions | None) -> HalaRfOptions:
    lib = _rootfind_lib()
    native = HalaRfOptions()
    if options is None:
        _check_status(lib.hala_rf_options_default(_ct.byref(native)), "hala_rf_options_default")
        return native
    return HalaRfOptions(
        float(options.tol_abs),
        float(options.tol_rel),
        float(options.tol_f),
        int(options.max_iter),
        int(bool(options.record_history)),
    )


def _copy_root_convergence_card(card: HalaRfConvergenceCard) -> RootConvergenceCard:
    lib = _rootfind_lib()
    entries = tuple(_copy_root_history_entry(card.entries[index]) for index in range(int(card.count)))
    rate = float(lib.hala_rf_estimate_convergence_rate(_ct.byref(card)))
    return RootConvergenceCard(
        entries,
        _root_solver_status(int(card.status)),
        float(card.final_x),
        float(card.final_fx),
        float(card.final_error),
        int(card.total_iterations),
        int(card.function_evals),
        rate,
    )


def _root_card_to_c(card: RootConvergenceCard) -> HalaRfConvergenceCard:
    native = HalaRfConvergenceCard()
    native.count = min(len(card.entries), HALA_RF_MAX_HISTORY)
    native.status = next(
        (code for code, status in _ROOT_STATUS_BY_CODE.items() if status == card.status),
        HALA_RF_DIVERGED,
    )
    native.final_x = float(card.final_x)
    native.final_fx = float(card.final_fx)
    native.final_error = float(card.final_error)
    native.total_iterations = int(card.total_iterations)
    native.function_evals = int(card.function_evals)
    native.convergence_rate = float(card.convergence_rate)
    for index, entry in enumerate(card.entries[:HALA_RF_MAX_HISTORY]):
        native.entries[index] = HalaRfHistoryEntry(
            int(entry.iteration),
            float(entry.x),
            float(entry.fx),
            float(entry.error_est),
            float(entry.step_size),
        )
    return native


def _make_root_callback(func: Callable[[float], float]):
    errors: list[BaseException] = []

    @HalaRfFunc
    def _callback(x, _ctx):
        try:
            return float(func(float(x)))
        except BaseException as exc:  # pragma: no cover - re-raised after native return
            errors.append(exc)
            return float("nan")

    return _callback, errors


def _make_root_df_callback(
    func: Callable[[float], float] | Callable[[float], tuple[float, float]],
    derivative: Callable[[float], float] | None,
):
    errors: list[BaseException] = []

    @HalaRfFuncDf
    def _callback(x, _ctx, out_fx, out_df):
        try:
            value = float(x)
            if derivative is None:
                result = func(value)
                if not isinstance(result, (tuple, list)) or len(result) != 2:
                    raise TypeError("rootfind_newton expects func(x) -> (f, df) when derivative is not provided")
                fx, dfx = result
            else:
                fx = func(value)
                dfx = derivative(value)
            out_fx[0] = float(fx)
            out_df[0] = float(dfx)
        except BaseException as exc:  # pragma: no cover - re-raised after native return
            errors.append(exc)
            out_fx[0] = float("nan")
            out_df[0] = float("nan")

    return _callback, errors


def _raise_root_callback_error(errors: list[BaseException]) -> None:
    if errors:
        raise errors[0]


def rootfind_default_options() -> RootFindOptions:
    lib = _rootfind_lib()
    native = HalaRfOptions()
    _check_status(lib.hala_rf_options_default(_ct.byref(native)), "hala_rf_options_default")
    return _copy_root_options(native)


def rootfind_bisection(func: Callable[[float], float], a: float, b: float, options: RootFindOptions | None = None) -> RootConvergenceCard:
    lib = _rootfind_lib()
    native_options = _root_options_to_c(options)
    native_card = HalaRfConvergenceCard()
    callback, errors = _make_root_callback(func)
    _check_status(
        lib.hala_rf_bisection(callback, None, float(a), float(b), _ct.byref(native_options), _ct.byref(native_card)),
        "hala_rf_bisection",
    )
    _raise_root_callback_error(errors)
    return _copy_root_convergence_card(native_card)


def rootfind_brent(func: Callable[[float], float], a: float, b: float, options: RootFindOptions | None = None) -> RootConvergenceCard:
    lib = _rootfind_lib()
    native_options = _root_options_to_c(options)
    native_card = HalaRfConvergenceCard()
    callback, errors = _make_root_callback(func)
    _check_status(
        lib.hala_rf_brent(callback, None, float(a), float(b), _ct.byref(native_options), _ct.byref(native_card)),
        "hala_rf_brent",
    )
    _raise_root_callback_error(errors)
    return _copy_root_convergence_card(native_card)


def rootfind_illinois(func: Callable[[float], float], a: float, b: float, options: RootFindOptions | None = None) -> RootConvergenceCard:
    lib = _rootfind_lib()
    native_options = _root_options_to_c(options)
    native_card = HalaRfConvergenceCard()
    callback, errors = _make_root_callback(func)
    _check_status(
        lib.hala_rf_illinois(callback, None, float(a), float(b), _ct.byref(native_options), _ct.byref(native_card)),
        "hala_rf_illinois",
    )
    _raise_root_callback_error(errors)
    return _copy_root_convergence_card(native_card)


def rootfind_ridder(func: Callable[[float], float], a: float, b: float, options: RootFindOptions | None = None) -> RootConvergenceCard:
    lib = _rootfind_lib()
    native_options = _root_options_to_c(options)
    native_card = HalaRfConvergenceCard()
    callback, errors = _make_root_callback(func)
    _check_status(
        lib.hala_rf_ridder(callback, None, float(a), float(b), _ct.byref(native_options), _ct.byref(native_card)),
        "hala_rf_ridder",
    )
    _raise_root_callback_error(errors)
    return _copy_root_convergence_card(native_card)


def rootfind_newton(
    func: Callable[[float], float] | Callable[[float], tuple[float, float]],
    x0: float,
    options: RootFindOptions | None = None,
    *,
    derivative: Callable[[float], float] | None = None,
) -> RootConvergenceCard:
    lib = _rootfind_lib()
    native_options = _root_options_to_c(options)
    native_card = HalaRfConvergenceCard()
    callback, errors = _make_root_df_callback(func, derivative)
    _check_status(
        lib.hala_rf_newton(callback, None, float(x0), _ct.byref(native_options), _ct.byref(native_card)),
        "hala_rf_newton",
    )
    _raise_root_callback_error(errors)
    return _copy_root_convergence_card(native_card)


def rootfind_secant(func: Callable[[float], float], x0: float, x1: float, options: RootFindOptions | None = None) -> RootConvergenceCard:
    lib = _rootfind_lib()
    native_options = _root_options_to_c(options)
    native_card = HalaRfConvergenceCard()
    callback, errors = _make_root_callback(func)
    _check_status(
        lib.hala_rf_secant(callback, None, float(x0), float(x1), _ct.byref(native_options), _ct.byref(native_card)),
        "hala_rf_secant",
    )
    _raise_root_callback_error(errors)
    return _copy_root_convergence_card(native_card)


def rootfind_halley(func: Callable[[float], float], x0: float, options: RootFindOptions | None = None) -> RootConvergenceCard:
    lib = _rootfind_lib()
    native_options = _root_options_to_c(options)
    native_card = HalaRfConvergenceCard()
    callback, errors = _make_root_callback(func)
    _check_status(
        lib.hala_rf_halley(callback, None, float(x0), _ct.byref(native_options), _ct.byref(native_card)),
        "hala_rf_halley",
    )
    _raise_root_callback_error(errors)
    return _copy_root_convergence_card(native_card)


def rootfind_bracket_find(func: Callable[[float], float], x0: float, step: float, max_expand: int = 32) -> RootBracket:
    lib = _rootfind_lib()
    native_bracket = HalaRfBracket()
    callback, errors = _make_root_callback(func)
    _check_status(
        lib.hala_rf_bracket_find(callback, None, float(x0), float(step), int(max_expand), _ct.byref(native_bracket)),
        "hala_rf_bracket_find",
    )
    _raise_root_callback_error(errors)
    return _copy_root_bracket(native_bracket)


def rootfind_bracket_subdivide(func: Callable[[float], float], a: float, b: float, n_sub: int) -> tuple[RootBracket, ...]:
    if int(n_sub) <= 0:
        raise ValueError("n_sub must be positive")
    lib = _rootfind_lib()
    brackets = (HalaRfBracket * int(n_sub))()
    count = _ct.c_uint32()
    callback, errors = _make_root_callback(func)
    _check_status(
        lib.hala_rf_bracket_subdivide(
            callback,
            None,
            float(a),
            float(b),
            int(n_sub),
            brackets,
            _ct.byref(count),
        ),
        "hala_rf_bracket_subdivide",
    )
    _raise_root_callback_error(errors)
    return tuple(_copy_root_bracket(brackets[index]) for index in range(int(count.value)))


def rootfind_detect_multiplicity(func: Callable[[float], float], x_root: float) -> RootMultiplicityReport:
    lib = _rootfind_lib()
    native_report = HalaRfMultiplicityReport()
    callback, errors = _make_root_callback(func)
    _check_status(
        lib.hala_rf_detect_multiplicity(callback, None, float(x_root), _ct.byref(native_report)),
        "hala_rf_detect_multiplicity",
    )
    _raise_root_callback_error(errors)
    return _copy_root_multiplicity_report(native_report)


def rootfind_polynomial_roots(coeffs) -> _np.ndarray:
    coeff_array = _as_f64_1d(coeffs, "coeffs")
    degree = int(coeff_array.shape[0]) - 1
    if degree <= 0:
        return _np.empty(0, dtype=_np.complex128)
    lib = _rootfind_lib()
    roots_re = _np.empty(degree, dtype=_np.float64)
    roots_im = _np.empty(degree, dtype=_np.float64)
    count = _ct.c_int32()
    _check_status(
        lib.hala_rf_poly_roots(
            coeff_array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            degree,
            roots_re.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            roots_im.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            _ct.byref(count),
        ),
        "hala_rf_poly_roots",
    )
    complex_roots = roots_re[: int(count.value)] + 1j * roots_im[: int(count.value)]
    return _np.asarray(complex_roots, dtype=_np.complex128)


def rootfind_estimate_convergence_rate(card: RootConvergenceCard) -> float:
    native_card = _root_card_to_c(card)
    return float(_rootfind_lib().hala_rf_estimate_convergence_rate(_ct.byref(native_card)))


class RootSet:
    def __init__(self):
        self._set = HalaRfRootSet()
        _check_status(_rootfind_lib().hala_rf_root_set_init(_ct.byref(self._set)), "hala_rf_root_set_init")

    def __len__(self) -> int:
        return int(self._set.count)

    def __iter__(self):
        return iter(self.roots)

    @property
    def roots(self) -> tuple[RootCandidate, ...]:
        return tuple(_copy_root_candidate(self._set.roots[index]) for index in range(int(self._set.count)))

    def add(self, x: float, fx: float, error_bound: float = 0.0, multiplicity: int = 1) -> "RootSet":
        _check_status(
            _rootfind_lib().hala_rf_root_set_add(
                _ct.byref(self._set),
                float(x),
                float(fx),
                float(error_bound),
                int(multiplicity),
            ),
            "hala_rf_root_set_add",
        )
        return self

    def sort(self) -> "RootSet":
        _check_status(_rootfind_lib().hala_rf_root_set_sort(_ct.byref(self._set)), "hala_rf_root_set_sort")
        return self

    def dedup(self, tol: float) -> "RootSet":
        _check_status(_rootfind_lib().hala_rf_root_set_dedup(_ct.byref(self._set), float(tol)), "hala_rf_root_set_dedup")
        return self


@dataclass(frozen=True)
class MonteCarloResult:
    mean: float
    variance: float
    std_error: float
    n_samples: int
    converged: bool


@dataclass(frozen=True)
class BoundaryCondition:
    kind: str = "natural"
    left_value: float = 0.0
    right_value: float = 0.0

    def to_c(self) -> HalaSpBc:
        return HalaSpBc(
            _BOUNDARY_CODES[self.kind],
            float(self.left_value),
            float(self.right_value),
        )

    @classmethod
    def natural(cls) -> "BoundaryCondition":
        return cls("natural")

    @classmethod
    def clamped(cls, left_value: float, right_value: float) -> "BoundaryCondition":
        return cls("clamped", left_value, right_value)

    @classmethod
    def not_a_knot(cls) -> "BoundaryCondition":
        return cls("not_a_knot")

    @classmethod
    def periodic(cls) -> "BoundaryCondition":
        return cls("periodic")


@dataclass(frozen=True)
class CurvatureCard:
    max_curvature: float
    min_curvature: float
    max_curvature_x: float
    inflection_count: int
    total_arc_length: float
    c2_continuous: bool


class RandomStream:
    def __init__(self, seed: int | None = None, seeds: Sequence[int] | None = None):
        self._state = HalaRngState()
        if seeds is not None:
            self.seed_array(seeds)
        else:
            self.seed(0 if seed is None else seed)

    def seed(self, seed: int) -> "RandomStream":
        lib = _require_lib()
        _check_status(lib.hala_rng_seed(_ct.byref(self._state), int(seed)), "hala_rng_seed")
        return self

    def seed_array(self, seeds: Sequence[int]) -> "RandomStream":
        lib = _require_lib()
        seeds_array = _np.ascontiguousarray(_np.asarray(seeds, dtype=_np.uint64))
        _check_status(
            lib.hala_rng_seed_array(
                _ct.byref(self._state),
                seeds_array.ctypes.data_as(_ct.POINTER(_ct.c_uint64)),
                int(seeds_array.shape[0]),
            ),
            "hala_rng_seed_array",
        )
        return self

    def next_u64(self) -> int:
        return int(_require_lib().hala_rng_next_u64(_ct.byref(self._state)))

    def next_f64(self) -> float:
        return float(_require_lib().hala_rng_next_f64(_ct.byref(self._state)))

    def uniform(self, low: float = 0.0, high: float = 1.0) -> float:
        return float(
            _require_lib().hala_rng_uniform(_ct.byref(self._state), float(low), float(high))
        )

    def normal(self, mean: float = 0.0, sigma: float = 1.0) -> float:
        return float(
            _require_lib().hala_rng_normal(_ct.byref(self._state), float(mean), float(sigma))
        )

    def exponential(self, rate: float = 1.0) -> float:
        return float(_require_lib().hala_rng_exponential(_ct.byref(self._state), float(rate)))

    def poisson(self, lam: float) -> int:
        return int(_require_lib().hala_rng_poisson(_ct.byref(self._state), float(lam)))

    def gamma(self, alpha: float, beta: float) -> float:
        return float(
            _require_lib().hala_rng_gamma_dist(
                _ct.byref(self._state), float(alpha), float(beta)
            )
        )

    def beta(self, a: float, b: float) -> float:
        return float(_require_lib().hala_rng_beta_dist(_ct.byref(self._state), float(a), float(b)))

    def cauchy(self, x0: float = 0.0, gamma: float = 1.0) -> float:
        return float(
            _require_lib().hala_rng_cauchy(_ct.byref(self._state), float(x0), float(gamma))
        )

    def lognormal(self, mu: float = 0.0, sigma: float = 1.0) -> float:
        return float(
            _require_lib().hala_rng_lognormal(_ct.byref(self._state), float(mu), float(sigma))
        )

    def shuffle(self, values) -> _np.ndarray:
        lib = _require_lib()
        out = _as_f64_1d(values, "values").copy()
        _check_status(
            lib.hala_rng_shuffle(
                _ct.byref(self._state),
                out.ctypes.data_as(_ct.POINTER(_ct.c_double)),
                int(out.shape[0]),
            ),
            "hala_rng_shuffle",
        )
        return out

    def choice(self, values, k: int, replace: bool = False) -> _np.ndarray:
        lib = _require_lib()
        source = _as_f64_1d(values, "values")
        out = _np.empty(int(k), dtype=_np.float64)
        _check_status(
            lib.hala_rng_choice(
                _ct.byref(self._state),
                source.ctypes.data_as(_ct.POINTER(_ct.c_double)),
                int(source.shape[0]),
                out.ctypes.data_as(_ct.POINTER(_ct.c_double)),
                int(k),
                int(bool(replace)),
            ),
            "hala_rng_choice",
        )
        return out

    def fill_uniform(self, n: int, low: float = 0.0, high: float = 1.0) -> _np.ndarray:
        lib = _require_lib()
        out = _np.empty(int(n), dtype=_np.float64)
        _check_status(
            lib.hala_rng_fill_uniform(
                _ct.byref(self._state),
                out.ctypes.data_as(_ct.POINTER(_ct.c_double)),
                int(out.shape[0]),
                float(low),
                float(high),
            ),
            "hala_rng_fill_uniform",
        )
        return out

    def fill_normal(self, n: int, mean: float = 0.0, sigma: float = 1.0) -> _np.ndarray:
        lib = _require_lib()
        out = _np.empty(int(n), dtype=_np.float64)
        _check_status(
            lib.hala_rng_fill_normal(
                _ct.byref(self._state),
                out.ctypes.data_as(_ct.POINTER(_ct.c_double)),
                int(out.shape[0]),
                float(mean),
                float(sigma),
            ),
            "hala_rng_fill_normal",
        )
        return out

    def monte_carlo(self, func: Callable[[_np.ndarray], float], lo, hi, n_samples: int) -> MonteCarloResult:
        lib = _require_lib()
        lo_array = _as_f64_1d(lo, "lo")
        hi_array = _as_f64_1d(hi, "hi")
        if lo_array.shape != hi_array.shape:
            raise ValueError("lo and hi must have the same shape")

        result = HalaRngMcResult()

        @HalaRngMcFunc
        def _callback(ptr, dim, _ctx):
            view = _np.ctypeslib.as_array(ptr, shape=(dim,))
            return float(func(view))

        _check_status(
            lib.hala_rng_monte_carlo(
                _callback,
                None,
                int(lo_array.shape[0]),
                int(n_samples),
                lo_array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
                hi_array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
                _ct.byref(self._state),
                _ct.byref(result),
            ),
            "hala_rng_monte_carlo",
        )
        return MonteCarloResult(
            float(result.mean),
            float(result.variance),
            float(result.std_error),
            int(result.n_samples),
            bool(result.converged),
        )


def halton_point(index: int, dim: int) -> _np.ndarray:
    lib = _require_lib()
    out = _np.empty(int(dim), dtype=_np.float64)
    _check_status(
        lib.hala_rng_halton(
            int(index),
            int(dim),
            out.ctypes.data_as(_ct.POINTER(_ct.c_double)),
        ),
        "hala_rng_halton",
    )
    return out


class QuasiSequence:
    def __init__(self, kind: str = "halton", dim: int = 1):
        lib = _require_lib()
        self._state = HalaRngQuasiState()
        _check_status(
            lib.hala_rng_quasi_init(_ct.byref(self._state), _quasi_code(kind), int(dim)),
            "hala_rng_quasi_init",
        )

    def next(self) -> _np.ndarray:
        lib = _require_lib()
        out = _np.empty(int(self._state.dimension), dtype=_np.float64)
        _check_status(
            lib.hala_rng_quasi_next(
                _ct.byref(self._state),
                out.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            ),
            "hala_rng_quasi_next",
        )
        return out


class CubicSpline:
    def __init__(self, x, y, bc: BoundaryCondition | None = None):
        lib = _require_lib()
        x_array = _as_f64_1d(x, "x")
        y_array = _as_f64_1d(y, "y")
        if x_array.shape != y_array.shape:
            raise ValueError("x and y must have the same shape")
        ptr = lib.hala_sp_cubic_create(
            x_array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            y_array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            int(x_array.shape[0]),
            (bc or BoundaryCondition.natural()).to_c(),
        )
        if not ptr:
            raise ValueError("hala_sp_cubic_create failed")
        self._ptr = ptr

    def close(self) -> None:
        if getattr(self, "_ptr", None):
            _require_lib().hala_sp_cubic_destroy(self._ptr)
            self._ptr = None

    def __enter__(self) -> "CubicSpline":
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close()

    def __del__(self) -> None:  # pragma: no cover
        self.close()

    def _eval_many(self, values, fn) -> _np.ndarray:
        points = _np.asarray(values, dtype=_np.float64)
        flat = points.reshape(-1)
        out = _np.empty_like(flat)
        for index, value in enumerate(flat):
            out[index] = fn(self._ptr, float(value))
        return out.reshape(points.shape)

    def eval(self, values):
        lib = _require_lib()
        points = _np.asarray(values, dtype=_np.float64)
        if points.ndim == 0:
            return float(lib.hala_sp_cubic_eval(self._ptr, float(points)))
        return self._eval_many(points, lib.hala_sp_cubic_eval)

    def derivative(self, values):
        lib = _require_lib()
        points = _np.asarray(values, dtype=_np.float64)
        if points.ndim == 0:
            return float(lib.hala_sp_cubic_deriv(self._ptr, float(points)))
        return self._eval_many(points, lib.hala_sp_cubic_deriv)

    def second_derivative(self, values):
        lib = _require_lib()
        points = _np.asarray(values, dtype=_np.float64)
        if points.ndim == 0:
            return float(lib.hala_sp_cubic_deriv2(self._ptr, float(points)))
        return self._eval_many(points, lib.hala_sp_cubic_deriv2)

    def integrate(self, a: float, b: float) -> float:
        return float(_require_lib().hala_sp_cubic_integrate(self._ptr, float(a), float(b)))

    def curvature(self) -> CurvatureCard:
        lib = _require_lib()
        card = HalaSpCurvatureCard()
        _check_status(
            lib.hala_sp_cubic_curvature(self._ptr, _ct.byref(card)),
            "hala_sp_cubic_curvature",
        )
        return CurvatureCard(
            float(card.max_curvature),
            float(card.min_curvature),
            float(card.max_curvature_x),
            int(card.inflection_count),
            float(card.total_arc_length),
            bool(card.c2_continuous),
        )


class BSpline:
    def __init__(self, knots, control_points, degree: int):
        lib = _require_lib()
        knots_array = _as_f64_1d(knots, "knots")
        ctrl_array = _as_f64_1d(control_points, "control_points")
        ptr = lib.hala_sp_bspline_create(
            knots_array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            int(knots_array.shape[0]),
            ctrl_array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            int(ctrl_array.shape[0]),
            int(degree),
        )
        if not ptr:
            raise ValueError("hala_sp_bspline_create failed")
        self._ptr = ptr

    def close(self) -> None:
        if getattr(self, "_ptr", None):
            _require_lib().hala_sp_bspline_destroy(self._ptr)
            self._ptr = None

    def __enter__(self) -> "BSpline":
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close()

    def __del__(self) -> None:  # pragma: no cover
        self.close()

    def eval(self, values):
        lib = _require_lib()
        points = _np.asarray(values, dtype=_np.float64)
        if points.ndim == 0:
            return float(lib.hala_sp_bspline_eval(self._ptr, float(points)))
        flat = points.reshape(-1)
        out = _np.empty_like(flat)
        for index, value in enumerate(flat):
            out[index] = lib.hala_sp_bspline_eval(self._ptr, float(value))
        return out.reshape(points.shape)

    @staticmethod
    def basis(knots, i: int, degree: int, t: float) -> float:
        lib = _require_lib()
        knots_array = _as_f64_1d(knots, "knots")
        return float(
            lib.hala_sp_bspline_basis(
                knots_array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
                int(knots_array.shape[0]),
                int(i),
                int(degree),
                float(t),
            )
        )


class BezierCurve:
    def __init__(self, cx, cy):
        lib = _require_lib()
        cx_array = _as_f64_1d(cx, "cx")
        cy_array = _as_f64_1d(cy, "cy")
        if cx_array.shape != cy_array.shape:
            raise ValueError("cx and cy must have the same shape")
        ptr = lib.hala_sp_bezier_create(
            cx_array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            cy_array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            int(cx_array.shape[0]),
        )
        if not ptr:
            raise ValueError("hala_sp_bezier_create failed")
        self._ptr = ptr

    def close(self) -> None:
        if getattr(self, "_ptr", None):
            _require_lib().hala_sp_bezier_destroy(self._ptr)
            self._ptr = None

    def __enter__(self) -> "BezierCurve":
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close()

    def __del__(self) -> None:  # pragma: no cover
        self.close()

    @property
    def control_x(self) -> _np.ndarray:
        count = int(self._ptr.contents.n)
        return _np.ctypeslib.as_array(self._ptr.contents.cx, shape=(count,)).copy()

    @property
    def control_y(self) -> _np.ndarray:
        count = int(self._ptr.contents.n)
        return _np.ctypeslib.as_array(self._ptr.contents.cy, shape=(count,)).copy()

    def eval(self, values):
        lib = _require_lib()
        points = _np.asarray(values, dtype=_np.float64)
        if points.ndim == 0:
            out_x = _ct.c_double()
            out_y = _ct.c_double()
            lib.hala_sp_bezier_eval(self._ptr, float(points), _ct.byref(out_x), _ct.byref(out_y))
            return float(out_x.value), float(out_y.value)

        flat = points.reshape(-1)
        out = _np.empty((flat.shape[0], 2), dtype=_np.float64)
        for index, value in enumerate(flat):
            out_x = _ct.c_double()
            out_y = _ct.c_double()
            lib.hala_sp_bezier_eval(self._ptr, float(value), _ct.byref(out_x), _ct.byref(out_y))
            out[index, 0] = out_x.value
            out[index, 1] = out_y.value
        return out.reshape(points.shape + (2,))

    def split(self, t: float) -> tuple["BezierCurve", "BezierCurve"]:
        points = _np.stack((self.control_x, self.control_y), axis=1)
        levels = [points]
        while levels[-1].shape[0] > 1:
            levels.append((1.0 - t) * levels[-1][:-1] + t * levels[-1][1:])
        left = _np.vstack([level[0] for level in levels])
        right = _np.vstack([level[-1] for level in levels[::-1]])
        return BezierCurve(left[:, 0], left[:, 1]), BezierCurve(right[:, 0], right[:, 1])


@dataclass(frozen=True)
class Dimension:
    length: int = 0
    mass: int = 0
    time: int = 0
    current: int = 0
    temperature: int = 0
    amount: int = 0
    luminosity: int = 0

    def __post_init__(self) -> None:
        for name in (
            "length",
            "mass",
            "time",
            "current",
            "temperature",
            "amount",
            "luminosity",
        ):
            object.__setattr__(self, name, int(getattr(self, name)))

    @classmethod
    def _from_c(cls, value: HalaDimension) -> "Dimension":
        return cls(*(int(item) for item in value.exp))

    @classmethod
    def _coerce(cls, value, name: str = "dimension") -> "Dimension":
        if isinstance(value, cls):
            return value
        if isinstance(value, HalaDimension):
            return cls._from_c(value)
        if isinstance(value, Sequence) and len(value) == 7:
            return cls(*(int(item) for item in value))
        raise TypeError(f"{name} must be a Dimension or a length-7 exponent sequence")

    @classmethod
    def none(cls) -> "Dimension":
        return cls._from_c(_units_lib().hala_dimension_none())

    def to_c(self) -> HalaDimension:
        native = HalaDimension()
        native.exp[:] = [
            self.length,
            self.mass,
            self.time,
            self.current,
            self.temperature,
            self.amount,
            self.luminosity,
        ]
        return native

    def compatible(self, other) -> bool:
        rhs = self._coerce(other, "other")
        return bool(_units_lib().hala_dimension_eq(self.to_c(), rhs.to_c()))

    def __mul__(self, other) -> "Dimension":
        rhs = self._coerce(other, "other")
        return self._from_c(_units_lib().hala_dimension_mul(self.to_c(), rhs.to_c()))

    def __truediv__(self, other) -> "Dimension":
        rhs = self._coerce(other, "other")
        return self._from_c(_units_lib().hala_dimension_div(self.to_c(), rhs.to_c()))

    def __pow__(self, power: int) -> "Dimension":
        return self._from_c(_units_lib().hala_dimension_pow(self.to_c(), int(power)))


@dataclass(frozen=True)
class Unit:
    scale: float
    offset: float
    dimension: Dimension
    symbol: str

    def __post_init__(self) -> None:
        object.__setattr__(self, "scale", float(self.scale))
        object.__setattr__(self, "offset", float(self.offset))
        object.__setattr__(self, "dimension", Dimension._coerce(self.dimension, "dimension"))
        object.__setattr__(self, "symbol", str(self.symbol))

    @classmethod
    def _from_c(cls, value: HalaUnit) -> "Unit":
        return cls(
            float(value.scale),
            float(value.offset),
            Dimension._from_c(value.dim),
            _decode(value.symbol),
        )

    @classmethod
    def _from_ptr(cls, ptr) -> "Unit | None":
        if not ptr:
            return None
        return cls._from_c(ptr.contents)

    @classmethod
    def lookup(cls, symbol: str) -> "Unit | None":
        return unit_lookup(symbol)

    @classmethod
    def from_symbol(cls, symbol: str) -> "Unit | None":
        return unit_lookup(symbol)

    @classmethod
    def meter(cls) -> "Unit":
        return _unit_getter("hala_unit_meter")

    @classmethod
    def kilogram(cls) -> "Unit":
        return _unit_getter("hala_unit_kilogram")

    @classmethod
    def second(cls) -> "Unit":
        return _unit_getter("hala_unit_second")

    @classmethod
    def ampere(cls) -> "Unit":
        return _unit_getter("hala_unit_ampere")

    @classmethod
    def kelvin(cls) -> "Unit":
        return _unit_getter("hala_unit_kelvin")

    @classmethod
    def mole(cls) -> "Unit":
        return _unit_getter("hala_unit_mole")

    @classmethod
    def candela(cls) -> "Unit":
        return _unit_getter("hala_unit_candela")

    @classmethod
    def newton(cls) -> "Unit":
        return _unit_getter("hala_unit_newton")

    @classmethod
    def joule(cls) -> "Unit":
        return _unit_getter("hala_unit_joule")

    @classmethod
    def watt(cls) -> "Unit":
        return _unit_getter("hala_unit_watt")

    @classmethod
    def pascal(cls) -> "Unit":
        return _unit_getter("hala_unit_pascal")

    @classmethod
    def hertz(cls) -> "Unit":
        return _unit_getter("hala_unit_hertz")

    @classmethod
    def volt(cls) -> "Unit":
        return _unit_getter("hala_unit_volt")

    @classmethod
    def ohm(cls) -> "Unit":
        return _unit_getter("hala_unit_ohm")

    @classmethod
    def celsius(cls) -> "Unit":
        return _unit_getter("hala_unit_celsius")

    @classmethod
    def kilometer(cls) -> "Unit":
        return _unit_getter("hala_unit_kilometer")

    @classmethod
    def gram(cls) -> "Unit":
        return _unit_getter("hala_unit_gram")

    @classmethod
    def minute(cls) -> "Unit":
        return _unit_getter("hala_unit_minute")

    @classmethod
    def hour(cls) -> "Unit":
        return _unit_getter("hala_unit_hour")

    @classmethod
    def electronvolt(cls) -> "Unit":
        return _unit_getter("hala_unit_electronvolt")

    def compatible(self, other) -> bool:
        rhs = _coerce_unit(other, "other")
        lhs_ptr, lhs_backing, lhs_symbol = _unit_pointer(self, "self")
        rhs_ptr, rhs_backing, rhs_symbol = _unit_pointer(rhs, "other")
        return bool(_units_lib().hala_unit_compatible(lhs_ptr, rhs_ptr))

    def convert(self, value: float, other) -> float:
        return unit_convert(value, self, other)

    def __str__(self) -> str:
        return self.symbol


@dataclass(frozen=True)
class UnitConstraintCard:
    expected_dimension: Dimension
    canonical_unit: Unit | None = None
    require_exact_unit: bool = False
    allow_auto_convert: bool = True
    context: str = ""

    def __post_init__(self) -> None:
        object.__setattr__(
            self,
            "expected_dimension",
            Dimension._coerce(self.expected_dimension, "expected_dimension"),
        )
        if self.canonical_unit is not None and not isinstance(self.canonical_unit, Unit):
            object.__setattr__(
                self,
                "canonical_unit",
                _coerce_unit(self.canonical_unit, "canonical_unit"),
            )
        object.__setattr__(self, "require_exact_unit", bool(self.require_exact_unit))
        object.__setattr__(
            self,
            "allow_auto_convert",
            False if self.require_exact_unit else bool(self.allow_auto_convert),
        )
        object.__setattr__(self, "context", str(self.context))

    @classmethod
    def from_unit(
        cls,
        canonical_unit,
        require_exact_unit: bool = False,
        allow_auto_convert: bool = True,
        context: str = "",
    ) -> "UnitConstraintCard":
        lib = _units_lib()
        native_card = HalaUnitConstraintCard()
        canonical_ptr, canonical_backing, canonical_symbol = _unit_pointer(
            canonical_unit,
            "canonical_unit",
        )
        context_bytes = context.encode("utf-8")
        _check_status(
            lib.hala_unit_constraint_card_from_unit(
                _ct.byref(native_card),
                canonical_ptr,
                int(bool(require_exact_unit)),
                int(bool(allow_auto_convert)),
                _ct.c_char_p(context_bytes),
            ),
            "hala_unit_constraint_card_from_unit",
        )
        return _copy_unit_constraint_card(native_card)

    @classmethod
    def from_dimension(cls, expected_dimension, context: str = "") -> "UnitConstraintCard":
        lib = _units_lib()
        native_card = HalaUnitConstraintCard()
        context_bytes = context.encode("utf-8")
        _check_status(
            lib.hala_unit_constraint_card_from_dimension(
                _ct.byref(native_card),
                Dimension._coerce(expected_dimension, "expected_dimension").to_c(),
                _ct.c_char_p(context_bytes),
            ),
            "hala_unit_constraint_card_from_dimension",
        )
        return _copy_unit_constraint_card(native_card)

    def accepts(self, observed_unit) -> bool:
        lib = _units_lib()
        native_card, canonical_backing, canonical_symbol, context_bytes = _unit_constraint_card_to_c(self)
        observed_ptr, observed_backing, observed_symbol = _unit_pointer(
            observed_unit,
            "observed_unit",
            allow_none=True,
        )
        return bool(
            lib.hala_unit_constraint_card_accepts(
                _ct.byref(native_card),
                observed_ptr,
                None,
            )
        )

    def violation_evidence(self, observed_unit) -> "UnitViolationEvidence":
        return unit_violation_evidence(self, observed_unit)


@dataclass(frozen=True)
class UnitAutoConversionRecord:
    status: int
    input_value: float
    output_value: float
    si_value: float
    scale_ratio: float
    source_offset: float
    target_offset: float
    source_unit: Unit | None
    target_unit: Unit | None
    context: str
    compatible: bool
    exact_match: bool
    used_auto_conversion: bool


@dataclass(frozen=True)
class UnitViolationEvidence:
    context: str | None
    reason: str | None
    axis_name: str | None
    expected_symbol: str | None
    observed_symbol: str | None
    expected_dimension: Dimension
    observed_dimension: Dimension
    compatible: bool
    exact_match: bool
    auto_convert_available: bool
    first_mismatch_axis: int
    expected_exponent: int
    observed_exponent: int


def _copy_unit_constraint_card(card: HalaUnitConstraintCard) -> UnitConstraintCard:
    return UnitConstraintCard(
        expected_dimension=Dimension._from_c(card.expected_dim),
        canonical_unit=Unit._from_ptr(card.canonical_unit),
        require_exact_unit=bool(card.require_exact_unit),
        allow_auto_convert=bool(card.allow_auto_convert),
        context=_decode(card.context),
    )


def _copy_unit_auto_conversion_record(
    record: HalaUnitAutoConversionRecord,
    status: int,
    context_override: str | None = None,
) -> UnitAutoConversionRecord:
    return UnitAutoConversionRecord(
        status=int(status),
        input_value=float(record.input_value),
        output_value=float(record.output_value),
        si_value=float(record.si_value),
        scale_ratio=float(record.scale_ratio),
        source_offset=float(record.source_offset),
        target_offset=float(record.target_offset),
        source_unit=Unit._from_ptr(record.source_unit),
        target_unit=Unit._from_ptr(record.target_unit),
        context=context_override if context_override is not None else _decode(record.context),
        compatible=bool(record.compatible),
        exact_match=bool(record.exact_match),
        used_auto_conversion=bool(record.used_auto_conversion),
    )


def _copy_unit_violation_evidence(evidence: HalaUnitViolationEvidence) -> UnitViolationEvidence:
    return UnitViolationEvidence(
        context=_decode_optional(evidence.context),
        reason=_decode_optional(evidence.reason),
        axis_name=_decode_optional(evidence.axis_name),
        expected_symbol=_decode_optional(evidence.expected_symbol),
        observed_symbol=_decode_optional(evidence.observed_symbol),
        expected_dimension=Dimension._from_c(evidence.expected_dim),
        observed_dimension=Dimension._from_c(evidence.observed_dim),
        compatible=bool(evidence.compatible),
        exact_match=bool(evidence.exact_match),
        auto_convert_available=bool(evidence.auto_convert_available),
        first_mismatch_axis=int(evidence.first_mismatch_axis),
        expected_exponent=int(evidence.expected_exponent),
        observed_exponent=int(evidence.observed_exponent),
    )


def _unit_getter(native_name: str) -> Unit:
    ptr = getattr(_units_lib(), native_name)()
    if not ptr:
        raise RuntimeError(f"{native_name} returned NULL")
    return Unit._from_c(ptr.contents)


def _coerce_unit(value, name: str, *, allow_none: bool = False) -> Unit | None:
    if value is None:
        if allow_none:
            return None
        raise TypeError(f"{name} must be a Unit or unit symbol")
    if isinstance(value, Unit):
        return value
    if isinstance(value, HalaUnit):
        return Unit._from_c(value)
    if isinstance(value, str):
        resolved = unit_lookup(value)
        if resolved is None:
            raise KeyError(f"{name} unit symbol '{value}' was not found in the registry")
        return resolved
    raise TypeError(f"{name} must be a Unit or unit symbol")


def _unit_pointer(value, name: str, *, allow_none: bool = False):
    unit = _coerce_unit(value, name, allow_none=allow_none)
    if unit is None:
        return None, None, None

    symbol_bytes = unit.symbol.encode("utf-8") if unit.symbol else None
    if symbol_bytes is not None:
        registered = _units_lib().hala_unit_lookup(_ct.c_char_p(symbol_bytes))
        if registered:
            registered_unit = Unit._from_c(registered.contents)
            if registered_unit == unit:
                return registered, None, symbol_bytes

    backing = HalaUnit()
    backing.scale = float(unit.scale)
    backing.offset = float(unit.offset)
    backing.dim = unit.dimension.to_c()
    backing.symbol = _ct.c_char_p(symbol_bytes) if symbol_bytes is not None else None
    return _ct.pointer(backing), backing, symbol_bytes


def _unit_constraint_card_to_c(card: UnitConstraintCard):
    if not isinstance(card, UnitConstraintCard):
        raise TypeError("card must be a UnitConstraintCard")
    canonical_ptr, canonical_backing, canonical_symbol = _unit_pointer(
        card.canonical_unit,
        "canonical_unit",
        allow_none=True,
    )
    context_bytes = card.context.encode("utf-8")
    native_card = HalaUnitConstraintCard(
        card.expected_dimension.to_c(),
        canonical_ptr,
        int(bool(card.require_exact_unit)),
        int(bool(card.allow_auto_convert)),
        _ct.c_char_p(context_bytes),
    )
    return native_card, canonical_backing, canonical_symbol, context_bytes


def unit_lookup(symbol: str) -> Unit | None:
    if not isinstance(symbol, str):
        raise TypeError("symbol must be a string")
    symbol_bytes = symbol.encode("utf-8")
    return Unit._from_ptr(_units_lib().hala_unit_lookup(_ct.c_char_p(symbol_bytes)))


def unit_convert(value: float, from_unit, to_unit) -> float:
    lib = _units_lib()
    from_ptr, from_backing, from_symbol = _unit_pointer(from_unit, "from_unit")
    to_ptr, to_backing, to_symbol = _unit_pointer(to_unit, "to_unit")
    ok = _ct.c_int()
    result = lib.hala_unit_convert(float(value), from_ptr, to_ptr, _ct.byref(ok))
    if int(ok.value) == 0:
        raise ValueError("from_unit and to_unit are incompatible")
    return float(result)


def unit_convert_record(value: float, from_unit, to_unit, context: str = "") -> UnitAutoConversionRecord:
    lib = _units_lib()
    record = HalaUnitAutoConversionRecord()
    from_ptr, from_backing, from_symbol = _unit_pointer(
        from_unit,
        "from_unit",
        allow_none=True,
    )
    to_ptr, to_backing, to_symbol = _unit_pointer(
        to_unit,
        "to_unit",
        allow_none=True,
    )
    context_bytes = context.encode("utf-8")
    status = int(
        lib.hala_unit_convert_record(
            float(value),
            from_ptr,
            to_ptr,
            _ct.c_char_p(context_bytes),
            _ct.byref(record),
        )
    )
    return _copy_unit_auto_conversion_record(record, status, context)


def unit_violation_evidence(card: UnitConstraintCard, observed_unit) -> UnitViolationEvidence:
    lib = _units_lib()
    evidence = HalaUnitViolationEvidence()
    native_card, canonical_backing, canonical_symbol, context_bytes = _unit_constraint_card_to_c(card)
    observed_ptr, observed_backing, observed_symbol = _unit_pointer(
        observed_unit,
        "observed_unit",
        allow_none=True,
    )
    _check_status(
        lib.hala_unit_violation_evidence_build(
            _ct.byref(native_card),
            observed_ptr,
            _ct.byref(evidence),
        ),
        "hala_unit_violation_evidence_build",
    )
    return _copy_unit_violation_evidence(evidence)


class DoubleDouble:
    def __init__(self, value=0.0):
        if isinstance(value, HalaMpDd):
            self._value = value
        elif isinstance(value, DoubleDouble):
            self._value = value._value
        else:
            self._value = _require_lib().hala_mp_dd_from_f64(float(value))

    @classmethod
    def from_parts(cls, hi: float, lo: float = 0.0) -> "DoubleDouble":
        return cls(HalaMpDd(float(hi), float(lo)))

    @classmethod
    def zero(cls) -> "DoubleDouble":
        return cls(0.0)

    @classmethod
    def one(cls) -> "DoubleDouble":
        return cls(1.0)

    @classmethod
    def pi(cls) -> "DoubleDouble":
        return cls(_require_lib().hala_mp_dd_pi())

    @classmethod
    def e(cls) -> "DoubleDouble":
        return cls(_require_lib().hala_mp_dd_e())

    @classmethod
    def ln2(cls) -> "DoubleDouble":
        return cls(_require_lib().hala_mp_dd_ln2())

    @property
    def hi(self) -> float:
        return float(self._value.hi)

    @property
    def lo(self) -> float:
        return float(self._value.lo)

    def to_float(self) -> float:
        return float(_require_lib().hala_mp_dd_to_f64(self._value))

    def compare(self, other) -> int:
        return int(_require_lib().hala_mp_dd_cmp(self._value, _as_dd(other)))

    def is_zero(self) -> bool:
        return bool(_require_lib().hala_mp_dd_is_zero(self._value))

    def sqrt(self) -> "DoubleDouble":
        return DoubleDouble(_require_lib().hala_mp_dd_sqrt(self._value))

    def exp(self) -> "DoubleDouble":
        return DoubleDouble(_require_lib().hala_mp_dd_exp(self._value))

    def log(self) -> "DoubleDouble":
        return DoubleDouble(_require_lib().hala_mp_dd_log(self._value))

    def sin(self) -> "DoubleDouble":
        return DoubleDouble(_require_lib().hala_mp_dd_sin(self._value))

    def cos(self) -> "DoubleDouble":
        return DoubleDouble(_require_lib().hala_mp_dd_cos(self._value))

    def tan(self) -> "DoubleDouble":
        native = _dd_unary_export("hala_mp_dd_tan")
        if native is not None:
            return DoubleDouble(native(self._value))
        return self.sin() / self.cos()

    def sinh(self) -> "DoubleDouble":
        native = _dd_unary_export("hala_mp_dd_sinh")
        if native is not None:
            return DoubleDouble(native(self._value))
        positive = self.exp()
        negative = (-self).exp()
        return (positive - negative) * 0.5

    def cosh(self) -> "DoubleDouble":
        native = _dd_unary_export("hala_mp_dd_cosh")
        if native is not None:
            return DoubleDouble(native(self._value))
        positive = self.exp()
        negative = (-self).exp()
        return (positive + negative) * 0.5

    def tanh(self) -> "DoubleDouble":
        native = _dd_unary_export("hala_mp_dd_tanh")
        if native is not None:
            return DoubleDouble(native(self._value))
        positive = self.exp()
        negative = (-self).exp()
        return (positive - negative) / (positive + negative)

    def atan(self) -> "DoubleDouble":
        native = _dd_unary_export("hala_mp_dd_atan")
        if native is not None:
            return DoubleDouble(native(self._value))
        one = DoubleDouble.one()
        x = DoubleDouble(self)
        reductions = 0
        neg = x.hi < 0.0 or (x.hi == 0.0 and x.lo < 0.0)
        if neg:
            x = -x

        while x.hi > 0.5 and reductions < 20:
            x = x / (one + (one + x * x).sqrt())
            reductions += 1

        x2 = x * x
        neg_x2 = -x2
        total = DoubleDouble(x)
        term = DoubleDouble(x)
        for order in range(1, 31):
            term = term * neg_x2
            contribution = term / float(2 * order + 1)
            total = total + contribution
            if abs(contribution.hi) < 1e-32:
                break

        for _ in range(reductions):
            total = total + total
        return -total if neg else total

    def atan2(self, other) -> "DoubleDouble":
        native = _dd_binary_export("hala_mp_dd_atan2")
        if native is not None:
            return DoubleDouble(native(self._value, _as_dd(other)))
        x = _as_double_double(other)
        y = DoubleDouble(self)
        pi = DoubleDouble.pi()
        half_pi = pi * 0.5

        if x.is_zero():
            if y.hi > 0.0:
                return half_pi
            if y.hi < 0.0:
                return -half_pi
            return DoubleDouble.zero()

        base = (y / x).atan()
        if x.hi > 0.0:
            return base
        if y.hi >= 0.0:
            return base + pi
        return base - pi

    def asin(self) -> "DoubleDouble":
        native = _dd_unary_export("hala_mp_dd_asin")
        if native is not None:
            return DoubleDouble(native(self._value))
        one = DoubleDouble.one()
        a2 = self * self
        denom = (one - a2).sqrt()
        if denom.is_zero():
            half_pi = DoubleDouble.pi() * 0.5
            return half_pi if self.hi >= 0.0 else -half_pi
        return (self / denom).atan()

    def acos(self) -> "DoubleDouble":
        native = _dd_unary_export("hala_mp_dd_acos")
        if native is not None:
            return DoubleDouble(native(self._value))
        return DoubleDouble.pi() * 0.5 - self.asin()

    def gamma(self) -> "DoubleDouble":
        native = _dd_unary_export("hala_mp_dd_gamma")
        if native is not None:
            return DoubleDouble(native(self._value))
        value = DoubleDouble(self)
        pi = DoubleDouble.pi()
        one = DoubleDouble.one()
        if value.hi < 0.5:
            reflected = (pi * value).sin()
            return pi / (reflected * (one - value).gamma())

        x = value - one
        t = x + 7.5
        total = DoubleDouble(_DD_LANCZOS_COEFFS[0])
        for index, coefficient in enumerate(_DD_LANCZOS_COEFFS[1:], start=1):
            total = total + DoubleDouble(coefficient) / (x + float(index))

        sqrt_two_pi = DoubleDouble(2.5066282746310002)
        x_half = x + 0.5
        return sqrt_two_pi * (x_half * t.log()).exp() * (-t).exp() * total

    def lgamma(self) -> "DoubleDouble":
        native = _dd_unary_export("hala_mp_dd_lgamma")
        if native is not None:
            return DoubleDouble(native(self._value))
        return self.gamma().__abs__().log()

    def erf(self) -> "DoubleDouble":
        native = _dd_unary_export("hala_mp_dd_erf")
        if native is not None:
            return DoubleDouble(native(self._value))
        if self.hi > 6.0:
            return DoubleDouble.one()
        if self.hi < -6.0:
            return -DoubleDouble.one()

        x = DoubleDouble(self)
        x2 = x * x
        neg_x2 = -x2
        total = DoubleDouble(x)
        term = DoubleDouble(x)
        for order in range(1, 41):
            term = (term * neg_x2) / float(order)
            contribution = term / float(2 * order + 1)
            total = total + contribution
            if abs(contribution.hi) < 1e-32:
                break

        return DoubleDouble(1.1283791670955126) * total

    def __float__(self) -> float:
        return self.to_float()

    def to_dict(self) -> dict[str, float]:
        return {
            "hi": self.hi,
            "lo": self.lo,
            "value_f64": self.to_float(),
        }

    def __repr__(self) -> str:
        return f"DoubleDouble(hi={self.hi:.17g}, lo={self.lo:.17g})"

    def __eq__(self, other) -> bool:
        return self.compare(other) == 0

    def __lt__(self, other) -> bool:
        return self.compare(other) < 0

    def __le__(self, other) -> bool:
        return self.compare(other) <= 0

    def __gt__(self, other) -> bool:
        return self.compare(other) > 0

    def __ge__(self, other) -> bool:
        return self.compare(other) >= 0

    def __add__(self, other) -> "DoubleDouble":
        return DoubleDouble(_require_lib().hala_mp_dd_add(self._value, _as_dd(other)))

    def __radd__(self, other) -> "DoubleDouble":
        return DoubleDouble(other) + self

    def __sub__(self, other) -> "DoubleDouble":
        return DoubleDouble(_require_lib().hala_mp_dd_sub(self._value, _as_dd(other)))

    def __rsub__(self, other) -> "DoubleDouble":
        return DoubleDouble(other) - self

    def __mul__(self, other) -> "DoubleDouble":
        return DoubleDouble(_require_lib().hala_mp_dd_mul(self._value, _as_dd(other)))

    def __rmul__(self, other) -> "DoubleDouble":
        return DoubleDouble(other) * self

    def __truediv__(self, other) -> "DoubleDouble":
        return DoubleDouble(_require_lib().hala_mp_dd_div(self._value, _as_dd(other)))

    def __rtruediv__(self, other) -> "DoubleDouble":
        return DoubleDouble(other) / self

    def __pow__(self, other) -> "DoubleDouble":
        return DoubleDouble(_require_lib().hala_mp_dd_pow(self._value, _as_dd(other)))

    def __neg__(self) -> "DoubleDouble":
        return DoubleDouble(_require_lib().hala_mp_dd_neg(self._value))

    def __abs__(self) -> "DoubleDouble":
        return DoubleDouble(_require_lib().hala_mp_dd_abs(self._value))


@dataclass(frozen=True)
class PrecisionSwitchEvent:
    from_precision: str
    to_precision: str
    timestamp_ns: int
    reason: str

    def to_dict(self) -> dict[str, object]:
        return {
            "from_precision": self.from_precision,
            "to_precision": self.to_precision,
            "timestamp_ns": self.timestamp_ns,
            "reason": self.reason,
        }


class PrecisionSwitchTrace:
    def __init__(self):
        lib = _require_lib()
        self._trace = HalaMpSwitchTrace()
        self._reason_refs: list[bytes] = []
        _check_status(lib.hala_mp_trace_init(_ct.byref(self._trace)), "hala_mp_trace_init")

    def record(self, from_precision, to_precision, reason: str) -> "PrecisionSwitchTrace":
        lib = _require_lib()
        reason_bytes = reason.encode("utf-8")
        self._reason_refs.append(reason_bytes)
        _check_status(
            lib.hala_mp_trace_record(
                _ct.byref(self._trace),
                _precision_code(from_precision),
                _precision_code(to_precision),
                _ct.c_char_p(reason_bytes),
            ),
            "hala_mp_trace_record",
        )
        return self

    @property
    def current_precision(self) -> str:
        return _precision_name(self._trace.current_prec)

    @property
    def count(self) -> int:
        return int(self._trace.count)

    @property
    def events(self) -> tuple[PrecisionSwitchEvent, ...]:
        items = []
        for index in range(int(self._trace.count)):
            event = self._trace.events[index]
            items.append(
                PrecisionSwitchEvent(
                    _precision_name(event.from_prec),
                    _precision_name(event.to_prec),
                    int(event.timestamp_ns),
                    _decode(event.reason),
                )
            )
        return tuple(items)

    def to_dict(self) -> dict[str, object]:
        events = self.events
        return {
            "current_precision": self.current_precision,
            "count": self.count,
            "events": tuple(event.to_dict() for event in events),
        }


class PromotionCard:
    def __init__(self, policy: str = "on_loss", max_precision: str = "dd"):
        lib = _require_lib()
        self._card = HalaMpPromoteCard()
        self._compat_ladder = False
        _check_status(
            lib.hala_mp_promote_init(
                _ct.byref(self._card),
                _promotion_code(policy),
                _precision_code(max_precision),
            ),
            "hala_mp_promote_init",
        )
        self._compat_ladder = not _runtime_supports_extended_promotion_ladder()

    def check(self, digits_lost: float, condition_number: float) -> str:
        digits_lost = float(digits_lost)
        condition_number = float(condition_number)
        if self._compat_ladder:
            result = _mp_promote_check_local(self._card, digits_lost, condition_number)
        else:
            result = _require_lib().hala_mp_promote_check(
                _ct.byref(self._card),
                digits_lost,
                condition_number,
            )
        return _precision_name(result)

    @property
    def policy(self) -> str:
        return _PROMOTION_NAMES.get(int(self._card.policy), str(int(self._card.policy)))

    @property
    def max_precision(self) -> str:
        return _precision_name(self._card.max_prec)

    @property
    def current_precision(self) -> str:
        return _precision_name(_card_current_precision_code(self._card))

    @property
    def loss_threshold(self) -> float:
        return float(self._card.loss_threshold)

    @property
    def condition_threshold(self) -> float:
        return float(self._card.condition_threshold)

    @property
    def promotions_done(self) -> int:
        return int(self._card.promotions_done)

    @property
    def demotions_done(self) -> int:
        return int(self._card.demotions_done)

    def to_dict(self) -> dict[str, object]:
        return {
            "policy": self.policy,
            "max_precision": self.max_precision,
            "current_precision": self.current_precision,
            "loss_threshold": self.loss_threshold,
            "condition_threshold": self.condition_threshold,
            "promotions_done": self.promotions_done,
            "demotions_done": self.demotions_done,
        }


class TrustedResult:
    def __init__(self, payload: HalaMpTrustedResult):
        self._payload = payload

    @classmethod
    def from_float(cls, value: float, estimated_error: float) -> "TrustedResult":
        return cls(_require_lib().hala_mp_trusted_from_f64(float(value), float(estimated_error)))

    @classmethod
    def from_dd(cls, value, estimated_error: float) -> "TrustedResult":
        return cls(_require_lib().hala_mp_trusted_from_dd(_as_dd(value), float(estimated_error)))

    def verify(self, higher_precision_value) -> "TrustedResult":
        _check_status(
            _require_lib().hala_mp_trusted_verify(
                _ct.byref(self._payload),
                _as_dd(higher_precision_value),
            ),
            "hala_mp_trusted_verify",
        )
        return self

    @property
    def value(self) -> float:
        return float(self._payload.value_f64)

    @property
    def value_dd(self) -> DoubleDouble:
        return DoubleDouble(self._payload.value_dd)

    @property
    def computed_at(self) -> str:
        return _precision_name(self._payload.computed_at)

    @property
    def estimated_error(self) -> float:
        return float(self._payload.estimated_error)

    @property
    def reliable_digits(self) -> int:
        return int(self._payload.reliable_digits)

    @property
    def verified(self) -> bool:
        return bool(self._payload.verified)

    def to_dict(self) -> dict[str, object]:
        return {
            "value": self.value,
            "value_dd": self.value_dd.to_dict(),
            "computed_at": self.computed_at,
            "estimated_error": self.estimated_error,
            "reliable_digits": self.reliable_digits,
            "verified": self.verified,
        }


class PrecisionSession:
    def __init__(self, precision: str = "f64", policy: str = "always"):
        lib = _require_lib()
        self._session = HalaMpSession()
        self._reason_refs: list[bytes] = []
        self._compat_ladder = False
        _check_status(
            lib.hala_mp_session_init(
                _ct.byref(self._session),
                _precision_code(precision),
                _promotion_code(policy),
            ),
            "hala_mp_session_init",
        )
        self._compat_ladder = not _runtime_supports_extended_promotion_ladder()
        if self._compat_ladder:
            # Older bundled runtimes cap session promotion at DD even though the
            # current Topic 03 contract promotes through QD and ARB.
            self._session.promote.max_prec = HALA_MP_PREC_ARB

    def _record_transition(self, from_precision: int, to_precision: int, reason_bytes: bytes) -> None:
        _check_status(
            _require_lib().hala_mp_trace_record(
                _ct.byref(self._session.trace),
                int(from_precision),
                int(to_precision),
                _ct.c_char_p(reason_bytes),
            ),
            "hala_mp_trace_record",
        )

    def promote(self, reason: str) -> str:
        lib = _require_lib()
        reason_bytes = reason.encode("utf-8")
        self._reason_refs.append(reason_bytes)
        if not self._compat_ladder:
            return _precision_name(
                lib.hala_mp_session_promote(_ct.byref(self._session), _ct.c_char_p(reason_bytes))
            )

        current = int(self._session.active_prec)
        next_precision = min(
            _next_precision_code(current),
            int(self._session.promote.max_prec),
        )
        if next_precision > current:
            self._session.active_prec = next_precision
            self._session.promote.promotions_done = int(self._session.promote.promotions_done) + 1
            self._session.operation_count = int(self._session.operation_count) + 1
            self._record_transition(current, next_precision, reason_bytes)
        return _precision_name(self._session.active_prec)

    def demote(self, reason: str) -> str:
        lib = _require_lib()
        reason_bytes = reason.encode("utf-8")
        self._reason_refs.append(reason_bytes)
        if not self._compat_ladder:
            return _precision_name(
                lib.hala_mp_session_demote(_ct.byref(self._session), _ct.c_char_p(reason_bytes))
            )

        current = int(self._session.active_prec)
        prev_precision = _prev_precision_code(current)
        if prev_precision < current:
            self._session.active_prec = prev_precision
            self._session.promote.demotions_done = int(self._session.promote.demotions_done) + 1
            self._session.operation_count = int(self._session.operation_count) + 1
            self._record_transition(current, prev_precision, reason_bytes)
        return _precision_name(self._session.active_prec)

    @property
    def active_precision(self) -> str:
        return _precision_name(self._session.active_prec)

    @property
    def operation_count(self) -> int:
        return int(self._session.operation_count)

    @property
    def promotions_done(self) -> int:
        return int(self._session.promote.promotions_done)

    @property
    def demotions_done(self) -> int:
        return int(self._session.promote.demotions_done)

    @property
    def trace(self) -> tuple[PrecisionSwitchEvent, ...]:
        items = []
        for index in range(int(self._session.trace.count)):
            event = self._session.trace.events[index]
            items.append(
                PrecisionSwitchEvent(
                    _precision_name(event.from_prec),
                    _precision_name(event.to_prec),
                    int(event.timestamp_ns),
                    _decode(event.reason),
                )
            )
        return tuple(items)

    def to_dict(self) -> dict[str, object]:
        events = self.trace
        return {
            "active_precision": self.active_precision,
            "operation_count": self.operation_count,
            "promotions_done": self.promotions_done,
            "demotions_done": self.demotions_done,
            "promotion_card": {
                "policy": _PROMOTION_NAMES.get(
                    int(self._session.promote.policy),
                    str(int(self._session.promote.policy)),
                ),
                "max_precision": _precision_name(self._session.promote.max_prec),
                "current_precision": self.active_precision,
                "loss_threshold": float(self._session.promote.loss_threshold),
                "condition_threshold": float(self._session.promote.condition_threshold),
                "promotions_done": self.promotions_done,
                "demotions_done": self.demotions_done,
            },
            "trace": {
                "current_precision": _precision_name(self._session.trace.current_prec),
                "count": int(self._session.trace.count),
                "events": tuple(event.to_dict() for event in events),
            },
        }


@dataclass(frozen=True)
class SimdVectorPathAsset:
    kernel: int
    kernel_name: str
    path_kind: int
    path_name: str
    lane_width: int
    unroll_factor: int
    requires_alignment: bool
    overlap_safe: bool
    deterministic: bool
    drift_policy: str


@dataclass(frozen=True)
class SimdDispatchRecord:
    requested_isa: str
    resolved_isa: str
    compiler_name: str
    os_name: str
    lane_width: int
    uses_scalar_fallback: bool
    supports_unaligned_access: bool
    overlap_safe_copy: bool
    prefers_compensated_reduction: bool
    asset_count: int


@dataclass(frozen=True)
class SimdNumericDrift:
    kernel: int
    kernel_name: str
    sample_count: int
    compared_as_vector: bool
    reference_metric: float
    candidate_metric: float
    aggregate_abs_diff: float
    max_abs_diff: float
    max_rel_diff: float
    tolerance_abs: float
    tolerance_rel: float
    within_tolerance: bool


@dataclass(frozen=True)
class SimdFallbackStatement:
    backend_name: str
    os_name: str
    compiler_name: str
    enabled: bool
    lane_width: int
    max_unroll_factor: int
    supports_unaligned_access: bool
    overlap_safe_copy: bool
    deterministic_reduction: bool
    supports_low_end_cpu: bool
    statement: str


def _copy_simd_asset(asset: HalaSimdVectorPathAsset) -> SimdVectorPathAsset:
    return SimdVectorPathAsset(
        int(asset.kernel),
        _decode(asset.kernel_name),
        int(asset.path_kind),
        _decode(asset.path_name),
        int(asset.lane_width),
        int(asset.unroll_factor),
        bool(asset.requires_alignment),
        bool(asset.overlap_safe),
        bool(asset.deterministic),
        _decode(asset.drift_policy),
    )


def simd_fallback_statement() -> SimdFallbackStatement:
    lib = _require_lib()
    statement = HalaSimdFallbackStatement()
    _check_status(
        lib.hala_simd_fallback_statement_init(_ct.byref(statement)),
        "hala_simd_fallback_statement_init",
    )
    return SimdFallbackStatement(
        _decode(statement.backend_name),
        _decode(statement.os_name),
        _decode(statement.compiler_name),
        bool(statement.enabled),
        int(statement.lane_width),
        int(statement.max_unroll_factor),
        bool(statement.supports_unaligned_access),
        bool(statement.overlap_safe_copy),
        bool(statement.deterministic_reduction),
        bool(statement.supports_low_end_cpu),
        _decode(statement.statement),
    )


def simd_dispatch_record() -> SimdDispatchRecord:
    lib = _require_lib()
    record = HalaSimdIsaDispatchRecord()
    _check_status(
        lib.hala_simd_dispatch_record_init(_ct.byref(record)),
        "hala_simd_dispatch_record_init",
    )
    return SimdDispatchRecord(
        _decode(record.requested_isa),
        _decode(record.resolved_isa),
        _decode(record.compiler_name),
        _decode(record.os_name),
        int(record.lane_width),
        bool(record.uses_scalar_fallback),
        bool(record.supports_unaligned_access),
        bool(record.overlap_safe_copy),
        bool(record.prefers_compensated_reduction),
        int(record.asset_count),
    )


def simd_vector_path_assets() -> tuple[SimdVectorPathAsset, ...]:
    lib = _require_lib()
    count = int(lib.hala_simd_vector_path_asset_count())
    return tuple(
        _copy_simd_asset(lib.hala_simd_vector_path_asset_get(index).contents)
        for index in range(count)
    )


def simd_numeric_drift(kernel, a=None, b=None, *, scalar_param: float = 0.0, n: int | None = None, tol_abs: float = 0.0, tol_rel: float = 0.0) -> SimdNumericDrift:
    lib = _require_lib()
    kernel_code = _simd_kernel_code(kernel)
    left = _as_f64_1d(a, "a") if a is not None else None
    right = _as_f64_1d(b, "b") if b is not None else None
    size = int(n if n is not None else (0 if left is None else left.shape[0]))
    result = HalaSimdNumericDrift()
    _check_status(
        lib.hala_simd_numeric_drift_compare(
            kernel_code,
            float(scalar_param),
            None if left is None else left.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            None if right is None else right.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            size,
            float(tol_abs),
            float(tol_rel),
            _ct.byref(result),
        ),
        "hala_simd_numeric_drift_compare",
    )
    return SimdNumericDrift(
        int(result.kernel),
        _decode(result.kernel_name),
        int(result.sample_count),
        bool(result.compared_as_vector),
        float(result.reference_metric),
        float(result.candidate_metric),
        float(result.aggregate_abs_diff),
        float(result.max_abs_diff),
        float(result.max_rel_diff),
        float(result.tolerance_abs),
        float(result.tolerance_rel),
        bool(result.within_tolerance),
    )


def simd_sum(values) -> float:
    array = _as_f64_1d(values, "values")
    return float(
        _require_lib().hala_simd_sum_f64(
            array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            int(array.shape[0]),
        )
    )


def simd_abs_sum(values) -> float:
    array = _as_f64_1d(values, "values")
    return float(
        _require_lib().hala_simd_asum_f64(
            array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            int(array.shape[0]),
        )
    )


def simd_dot(a, b) -> float:
    left = _as_f64_1d(a, "a")
    right = _as_f64_1d(b, "b")
    if left.shape != right.shape:
        raise ValueError("a and b must have the same shape")
    return float(
        _require_lib().hala_simd_dot_f64(
            left.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            right.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            int(left.shape[0]),
        )
    )


def simd_norm2(values) -> float:
    array = _as_f64_1d(values, "values")
    return float(
        _require_lib().hala_simd_nrm2_f64(
            array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            int(array.shape[0]),
        )
    )


def simd_copy(values) -> _np.ndarray:
    lib = _require_lib()
    source = _as_f64_1d(values, "values")
    out = _np.empty_like(source)
    lib.hala_simd_copy_f64(
        source.ctypes.data_as(_ct.POINTER(_ct.c_double)),
        out.ctypes.data_as(_ct.POINTER(_ct.c_double)),
        int(source.shape[0]),
    )
    return out


def simd_scal(alpha: float, values) -> _np.ndarray:
    lib = _require_lib()
    out = _as_f64_1d(values, "values").copy()
    lib.hala_simd_scal_f64(
        float(alpha),
        out.ctypes.data_as(_ct.POINTER(_ct.c_double)),
        int(out.shape[0]),
    )
    return out


def simd_axpy(alpha: float, x, y) -> _np.ndarray:
    lib = _require_lib()
    source = _as_f64_1d(x, "x")
    target = _as_f64_1d(y, "y")
    if source.shape != target.shape:
        raise ValueError("x and y must have the same shape")
    out = target.copy()
    lib.hala_simd_axpy_f64(
        float(alpha),
        source.ctypes.data_as(_ct.POINTER(_ct.c_double)),
        out.ctypes.data_as(_ct.POINTER(_ct.c_double)),
        int(out.shape[0]),
    )
    return out


def simd_vmul(a, b) -> _np.ndarray:
    lib = _require_lib()
    left = _as_f64_1d(a, "a")
    right = _as_f64_1d(b, "b")
    if left.shape != right.shape:
        raise ValueError("a and b must have the same shape")
    out = _np.empty_like(left)
    lib.hala_simd_vmul_f64(
        left.ctypes.data_as(_ct.POINTER(_ct.c_double)),
        right.ctypes.data_as(_ct.POINTER(_ct.c_double)),
        out.ctypes.data_as(_ct.POINTER(_ct.c_double)),
        int(out.shape[0]),
    )
    return out


def simd_vadd(a, b) -> _np.ndarray:
    lib = _require_lib()
    left = _as_f64_1d(a, "a")
    right = _as_f64_1d(b, "b")
    if left.shape != right.shape:
        raise ValueError("a and b must have the same shape")
    out = _np.empty_like(left)
    lib.hala_simd_vadd_f64(
        left.ctypes.data_as(_ct.POINTER(_ct.c_double)),
        right.ctypes.data_as(_ct.POINTER(_ct.c_double)),
        out.ctypes.data_as(_ct.POINTER(_ct.c_double)),
        int(out.shape[0]),
    )
    return out


def simd_fill(value: float, n: int) -> _np.ndarray:
    lib = _require_lib()
    out = _np.empty(int(n), dtype=_np.float64)
    lib.hala_simd_fill_f64(
        float(value),
        out.ctypes.data_as(_ct.POINTER(_ct.c_double)),
        int(out.shape[0]),
    )
    return out


def simd_max(values) -> float:
    array = _as_f64_1d(values, "values")
    return float(
        _require_lib().hala_simd_max_f64(
            array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            int(array.shape[0]),
        )
    )


def simd_min(values) -> float:
    array = _as_f64_1d(values, "values")
    return float(
        _require_lib().hala_simd_min_f64(
            array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            int(array.shape[0]),
        )
    )


def simd_kahan_sum(values) -> float:
    array = _as_f64_1d(values, "values")
    return float(
        _require_lib().hala_simd_kahan_sum_f64(
            array.ctypes.data_as(_ct.POINTER(_ct.c_double)),
            int(array.shape[0]),
        )
    )


@dataclass(frozen=True)
class ParamAxis:
    name: str
    lo: float
    hi: float
    n_steps: int
    spacing: str = "uniform"
    custom_points: tuple[float, ...] | None = None


@dataclass(frozen=True)
class SweepPlan:
    axes: tuple[ParamAxis, ...]
    parallel: str = "serial"
    n_threads: int = 0
    timeout_ms: float = 0.0
    store_all: bool = True


@dataclass(frozen=True)
class ParameterGrid:
    coords: _np.ndarray
    shape: tuple[int, ...]

    @property
    def n_points(self) -> int:
        return int(self.coords.shape[0])

    @property
    def n_axes(self) -> int:
        return int(self.coords.shape[1])


@dataclass(frozen=True)
class SweepResult:
    grid: ParameterGrid
    values: _np.ndarray
    errors: _np.ndarray
    converged: _np.ndarray
    elapsed_ms: float
    n_failed: int
    convergence_rate: float


def _build_plan(plan: SweepPlan):
    axes_array = (HalaParamAxis * len(plan.axes))()
    refs: list[object] = []
    for index, axis in enumerate(plan.axes):
        name_bytes = axis.name.encode("utf-8")
        refs.append(name_bytes)
        custom_ptr = None
        if axis.custom_points is not None:
            custom_array = _as_f64_1d(axis.custom_points, f"{axis.name}.custom_points")
            refs.append(custom_array)
            custom_ptr = custom_array.ctypes.data_as(_ct.POINTER(_ct.c_double))
        axes_array[index] = HalaParamAxis(
            _ct.c_char_p(name_bytes),
            float(axis.lo),
            float(axis.hi),
            int(axis.n_steps),
            _spacing_code(axis.spacing),
            custom_ptr,
        )
    c_plan = HalaSweepPlan(
        axes_array,
        len(plan.axes),
        _parallel_code(plan.parallel),
        int(plan.n_threads),
        float(plan.timeout_ms),
        int(bool(plan.store_all)),
    )
    refs.append(axes_array)
    return c_plan, refs


def _copy_grid(grid_ptr) -> ParameterGrid:
    grid = grid_ptr.contents
    shape = tuple(int(grid.shape[index]) for index in range(int(grid.n_axes)))
    coords = _np.ctypeslib.as_array(
        grid.coords,
        shape=(int(grid.n_points) * int(grid.n_axes),),
    ).copy().reshape(int(grid.n_points), int(grid.n_axes))
    return ParameterGrid(coords=coords, shape=shape)


def build_parameter_grid(plan: SweepPlan) -> ParameterGrid:
    lib = _require_lib()
    c_plan, refs = _build_plan(plan)
    _ = refs
    grid_ptr = lib.hala_grid_new(_ct.byref(c_plan))
    if not grid_ptr:
        raise ValueError("hala_grid_new failed")
    try:
        return _copy_grid(grid_ptr)
    finally:
        lib.hala_grid_free(grid_ptr)


def parameter_sweep(func: Callable[[_np.ndarray], float], plan: SweepPlan) -> SweepResult:
    lib = _require_lib()
    c_plan, refs = _build_plan(plan)
    _ = refs
    n_points = 1
    for axis in plan.axes:
        n_points *= int(axis.n_steps)
    result_ptr = lib.hala_sweep_result_new(n_points)
    if not result_ptr:
        raise ValueError("hala_sweep_result_new failed")

    @HalaSweepFn
    def _callback(ptr, n_params, _ctx):
        params = _np.ctypeslib.as_array(ptr, shape=(n_params,))
        return float(func(params))

    try:
        _check_status(
            lib.hala_sweep_nd(_callback, None, _ct.byref(c_plan), result_ptr),
            "hala_sweep_nd",
        )
        grid = _copy_grid(result_ptr.contents.grid)
        result = result_ptr.contents
        values = _np.ctypeslib.as_array(result.values, shape=(n_points,)).copy()
        errors = _np.ctypeslib.as_array(result.errors, shape=(n_points,)).copy()
        converged = _np.ctypeslib.as_array(result.converged, shape=(n_points,)).copy().astype(bool)
        rate = float(lib.hala_sweep_convergence_rate(result_ptr))
        return SweepResult(
            grid=grid,
            values=values,
            errors=errors,
            converged=converged,
            elapsed_ms=float(result.elapsed_ms),
            n_failed=int(result.n_failed),
            convergence_rate=rate,
        )
    finally:
        lib.hala_sweep_result_free(result_ptr)


HALA_AS_ROOT_FINDING = 0
HALA_AS_INTEGRATION = 1
HALA_AS_ODE = 2
HALA_AS_INTERPOLATION = 3
HALA_AS_OPTIMIZATION = 4

HALA_AS_SMOOTH_ANALYTIC = 0
HALA_AS_SMOOTH_C_INF = 1
HALA_AS_SMOOTH_C_K = 2
HALA_AS_SMOOTH_LIPSCHITZ = 3
HALA_AS_SMOOTH_DISCONTINUOUS = 4


class HalaAsProblemParams(_ct.Structure):
    _fields_ = [
        ("type", _ct.c_int),
        ("dimension", _ct.c_int),
        ("domain_lo", _ct.c_double),
        ("domain_hi", _ct.c_double),
        ("tol", _ct.c_double),
        ("is_stiff", _ct.c_int),
        ("smoothness", _ct.c_int),
        ("has_singularities", _ct.c_int),
        ("is_periodic", _ct.c_int),
        ("budget_ms", _ct.c_double),
    ]


class HalaAsAlgorithmCandidate(_ct.Structure):
    _fields_ = [
        ("name", _ct.c_char_p),
        ("family", _ct.c_char_p),
        ("expected_cost", _ct.c_double),
        ("expected_accuracy", _ct.c_double),
        ("score", _ct.c_double),
        ("rank", _ct.c_int),
        ("constraints", _ct.c_char_p),
        ("notes", _ct.c_char_p),
    ]


class HalaAsAutoSelectReport(_ct.Structure):
    _fields_ = [
        ("candidates", _ct.POINTER(HalaAsAlgorithmCandidate)),
        ("n_candidates", _ct.c_size_t),
        ("best_index", _ct.c_int),
        ("reasoning", _ct.c_char_p),
        ("problem", HalaAsProblemParams),
    ]


_QUALITY_ULP_NAN = (1 << 63) - 1


@dataclass(frozen=True)
class QualityBenchmarkCase:
    name: str
    input: float
    expected: float
    tolerance_ulp: int

    def __post_init__(self) -> None:
        if not isinstance(self.name, str) or not self.name:
            raise ValueError("name must be a non-empty string")
        tolerance = int(self.tolerance_ulp)
        if tolerance < 0:
            raise ValueError("tolerance_ulp must be non-negative")
        object.__setattr__(self, "input", float(self.input))
        object.__setattr__(self, "expected", float(self.expected))
        object.__setattr__(self, "tolerance_ulp", tolerance)


@dataclass(frozen=True)
class QualityBenchmarkResult:
    name: str
    computed: float
    expected: float
    abs_error: float
    rel_error: float
    ulp_error: int
    passed: bool


@dataclass(frozen=True)
class QualityBenchmarkReport:
    results: tuple[QualityBenchmarkResult, ...]
    total: int
    passed: int
    failed: int
    worst_ulp: int
    mean_ulp: float

    @property
    def pass_rate(self) -> float:
        if self.total <= 0:
            return 0.0
        return float(self.passed) / float(self.total)


def _quality_bits(value: float) -> int:
    return int(_struct.unpack("<Q", _struct.pack("<d", float(value)))[0])


def _quality_is_nan(value: float) -> bool:
    value = float(value)
    return value != value


def _quality_ordered_int(value: float) -> int:
    bits = _quality_bits(value)
    signed = bits if bits < (1 << 63) else bits - (1 << 64)
    if signed < 0:
        signed = -(1 << 63) - signed
    return int(signed)


def _quality_ulp_distance(a: float, b: float) -> int:
    if _quality_is_nan(a) or _quality_is_nan(b):
        return _QUALITY_ULP_NAN
    return abs(_quality_ordered_int(a) - _quality_ordered_int(b))


def _copy_quality_result(value: HalaQbResult) -> QualityBenchmarkResult:
    return QualityBenchmarkResult(
        name=_decode(value.name),
        computed=float(value.computed),
        expected=float(value.expected),
        abs_error=float(value.abs_error),
        rel_error=float(value.rel_error),
        ulp_error=int(value.ulp_error),
        passed=bool(value.passed),
    )


def _quality_report_from_native(results, report: HalaQbReport) -> QualityBenchmarkReport:
    n_results = max(0, int(report.total))
    return QualityBenchmarkReport(
        results=tuple(_copy_quality_result(results[index]) for index in range(n_results)),
        total=int(report.total),
        passed=int(report.passed),
        failed=int(report.failed),
        worst_ulp=int(report.worst_ulp),
        mean_ulp=float(report.mean_ulp),
    )


def _coerce_quality_case(value, index: int) -> QualityBenchmarkCase:
    if isinstance(value, QualityBenchmarkCase):
        return value
    if isinstance(value, dict):
        return QualityBenchmarkCase(**value)
    raise TypeError(f"cases[{index}] must be a QualityBenchmarkCase or dict")


def _coerce_quality_report(value, name: str) -> QualityBenchmarkReport:
    if isinstance(value, QualityBenchmarkReport):
        return value
    raise TypeError(f"{name} must be a QualityBenchmarkReport")


def _quality_report_to_c(report: QualityBenchmarkReport) -> HalaQbReport:
    return HalaQbReport(
        int(report.total),
        int(report.passed),
        int(report.failed),
        int(report.worst_ulp),
        float(report.mean_ulp),
    )


def _quality_run_python(
    cases: tuple[QualityBenchmarkCase, ...],
    compute: Callable[[str, float], float],
) -> QualityBenchmarkReport:
    results: list[QualityBenchmarkResult] = []
    total_ulp = 0
    worst_ulp = 0
    passed = 0

    for case in cases:
        computed = float(compute(case.name, case.input))
        ulp_error = _quality_ulp_distance(computed, case.expected)
        if _quality_is_nan(computed) or _quality_is_nan(case.expected):
            abs_error = float("nan")
            rel_error = float("nan")
            case_passed = False
        else:
            abs_error = abs(computed - case.expected)
            rel_error = abs_error / abs(case.expected) if abs(case.expected) > 0.0 else abs_error
            case_passed = ulp_error <= case.tolerance_ulp

        if ulp_error < _QUALITY_ULP_NAN:
            total_ulp += ulp_error
            if ulp_error > worst_ulp:
                worst_ulp = ulp_error
        if case_passed:
            passed += 1

        results.append(
            QualityBenchmarkResult(
                name=case.name,
                computed=computed,
                expected=case.expected,
                abs_error=abs_error,
                rel_error=rel_error,
                ulp_error=ulp_error,
                passed=case_passed,
            )
        )

    total = len(results)
    return QualityBenchmarkReport(
        results=tuple(results),
        total=total,
        passed=passed,
        failed=total - passed,
        worst_ulp=worst_ulp,
        mean_ulp=(float(total_ulp) / float(total)) if total > 0 else 0.0,
    )


def _quality_regression_check_python(
    baseline: QualityBenchmarkReport,
    current: QualityBenchmarkReport,
) -> int:
    issues = 0
    if current.failed > baseline.failed:
        issues += 1
    if current.worst_ulp > baseline.worst_ulp * 2:
        issues += 1
    if current.mean_ulp > baseline.mean_ulp * 1.5:
        issues += 1
    return issues


def quality_run(
    cases,
    compute: Callable[[str, float], float],
) -> QualityBenchmarkReport:
    if not callable(compute):
        raise TypeError("compute must be callable")

    case_list = tuple(_coerce_quality_case(value, index) for index, value in enumerate(cases))
    if not case_list:
        return QualityBenchmarkReport(
            results=(),
            total=0,
            passed=0,
            failed=0,
            worst_ulp=0,
            mean_ulp=0.0,
        )

    lib = _maybe_quality_lib()
    if lib is None:
        return _quality_run_python(case_list, compute)

    name_bytes = [case.name.encode("utf-8") for case in case_list]
    native_cases = (HalaQbCase * len(case_list))(
        *(
            HalaQbCase(
                name_bytes[index],
                float(case.input),
                float(case.expected),
                int(case.tolerance_ulp),
            )
            for index, case in enumerate(case_list)
        )
    )
    native_results = (HalaQbResult * len(case_list))()
    native_report = HalaQbReport()
    callback_errors: list[BaseException] = []

    @HalaQbCompute
    def _callback(case_name, input_value):
        if callback_errors:
            return float("nan")
        try:
            return float(compute(_decode(case_name), float(input_value)))
        except BaseException as exc:  # pragma: no cover - native callback path
            callback_errors.append(exc)
            return float("nan")

    _check_status(
        lib.hala_qb_run(
            native_cases,
            len(case_list),
            _callback,
            native_results,
            _ct.byref(native_report),
        ),
        "hala_qb_run",
    )
    if callback_errors:
        raise callback_errors[0]
    return _quality_report_from_native(native_results, native_report)


def quality_regression_check(
    baseline: QualityBenchmarkReport,
    current: QualityBenchmarkReport,
) -> int:
    baseline_report = _coerce_quality_report(baseline, "baseline")
    current_report = _coerce_quality_report(current, "current")

    lib = _maybe_quality_lib()
    if lib is None:
        return _quality_regression_check_python(baseline_report, current_report)

    native_baseline = _quality_report_to_c(baseline_report)
    native_current = _quality_report_to_c(current_report)
    return int(
        lib.hala_qb_regression_check(
            _ct.byref(native_baseline),
            _ct.byref(native_current),
        )
    )


_AUTOSELECT_EXPORTS_READY = False


class AutoSelectProblemType(str, Enum):
    ROOT_FINDING = "root_finding"
    INTEGRATION = "integration"
    ODE = "ode"
    INTERPOLATION = "interpolation"
    OPTIMIZATION = "optimization"


class AutoSelectSmoothnessClass(str, Enum):
    ANALYTIC = "analytic"
    C_INF = "c_inf"
    C_K = "c_k"
    LIPSCHITZ = "lipschitz"
    DISCONTINUOUS = "discontinuous"


_AUTOSELECT_PROBLEM_CODES = {
    AutoSelectProblemType.ROOT_FINDING.value: HALA_AS_ROOT_FINDING,
    AutoSelectProblemType.INTEGRATION.value: HALA_AS_INTEGRATION,
    AutoSelectProblemType.ODE.value: HALA_AS_ODE,
    AutoSelectProblemType.INTERPOLATION.value: HALA_AS_INTERPOLATION,
    AutoSelectProblemType.OPTIMIZATION.value: HALA_AS_OPTIMIZATION,
}

_AUTOSELECT_PROBLEM_NAMES = {
    HALA_AS_ROOT_FINDING: AutoSelectProblemType.ROOT_FINDING,
    HALA_AS_INTEGRATION: AutoSelectProblemType.INTEGRATION,
    HALA_AS_ODE: AutoSelectProblemType.ODE,
    HALA_AS_INTERPOLATION: AutoSelectProblemType.INTERPOLATION,
    HALA_AS_OPTIMIZATION: AutoSelectProblemType.OPTIMIZATION,
}

_AUTOSELECT_SMOOTHNESS_CODES = {
    AutoSelectSmoothnessClass.ANALYTIC.value: HALA_AS_SMOOTH_ANALYTIC,
    AutoSelectSmoothnessClass.C_INF.value: HALA_AS_SMOOTH_C_INF,
    AutoSelectSmoothnessClass.C_K.value: HALA_AS_SMOOTH_C_K,
    AutoSelectSmoothnessClass.LIPSCHITZ.value: HALA_AS_SMOOTH_LIPSCHITZ,
    AutoSelectSmoothnessClass.DISCONTINUOUS.value: HALA_AS_SMOOTH_DISCONTINUOUS,
}

_AUTOSELECT_SMOOTHNESS_NAMES = {
    HALA_AS_SMOOTH_ANALYTIC: AutoSelectSmoothnessClass.ANALYTIC,
    HALA_AS_SMOOTH_C_INF: AutoSelectSmoothnessClass.C_INF,
    HALA_AS_SMOOTH_C_K: AutoSelectSmoothnessClass.C_K,
    HALA_AS_SMOOTH_LIPSCHITZ: AutoSelectSmoothnessClass.LIPSCHITZ,
    HALA_AS_SMOOTH_DISCONTINUOUS: AutoSelectSmoothnessClass.DISCONTINUOUS,
}


def _autoselect_problem_code(value) -> int:
    if isinstance(value, AutoSelectProblemType):
        return _AUTOSELECT_PROBLEM_CODES[value.value]
    if isinstance(value, str):
        return _AUTOSELECT_PROBLEM_CODES[value]
    return int(value)


def _autoselect_problem_name(code: int) -> AutoSelectProblemType:
    return _AUTOSELECT_PROBLEM_NAMES.get(int(code), AutoSelectProblemType.ROOT_FINDING)


def _autoselect_smoothness_code(value) -> int:
    if isinstance(value, AutoSelectSmoothnessClass):
        return _AUTOSELECT_SMOOTHNESS_CODES[value.value]
    if isinstance(value, str):
        return _AUTOSELECT_SMOOTHNESS_CODES[value]
    return int(value)


def _autoselect_smoothness_name(code: int) -> AutoSelectSmoothnessClass:
    return _AUTOSELECT_SMOOTHNESS_NAMES.get(int(code), AutoSelectSmoothnessClass.ANALYTIC)


def _configure_autoselect_exports() -> None:
    global _AUTOSELECT_EXPORTS_READY
    if _AUTOSELECT_EXPORTS_READY:
        return

    lib = _require_lib()
    lib.hala_problem_params_default.argtypes = (_ct.c_int,)
    lib.hala_problem_params_default.restype = HalaAsProblemParams
    lib.hala_autoselect_report_new.argtypes = (_ct.c_size_t,)
    lib.hala_autoselect_report_new.restype = _ct.POINTER(HalaAsAutoSelectReport)
    lib.hala_autoselect_report_free.argtypes = (_ct.POINTER(HalaAsAutoSelectReport),)
    lib.hala_autoselect_report_free.restype = None
    lib.hala_auto_select.argtypes = (_ct.POINTER(HalaAsProblemParams), _ct.POINTER(HalaAsAutoSelectReport))
    lib.hala_auto_select.restype = _ct.c_int
    lib.hala_best_algorithm.argtypes = (_ct.POINTER(HalaAsProblemParams),)
    lib.hala_best_algorithm.restype = _ct.c_char_p
    lib.hala_score_candidate.argtypes = (_ct.c_char_p, _ct.POINTER(HalaAsProblemParams))
    lib.hala_score_candidate.restype = _ct.c_double
    lib.hala_autoselect_report_str.argtypes = (_ct.POINTER(HalaAsAutoSelectReport), _ct.c_char_p, _ct.c_int)
    lib.hala_autoselect_report_str.restype = _ct.c_int
    _AUTOSELECT_EXPORTS_READY = True


def _autoselect_lib():
    _configure_autoselect_exports()
    return _require_lib()


def _maybe_autoselect_lib():
    try:
        return _autoselect_lib()
    except (AttributeError, RuntimeError):
        return None


@dataclass(frozen=True)
class AutoSelectProblemParams:
    problem_type: AutoSelectProblemType
    dimension: int = 1
    domain_lo: float = 0.0
    domain_hi: float = 1.0
    tol: float = 1e-8
    is_stiff: bool = False
    smoothness: AutoSelectSmoothnessClass = AutoSelectSmoothnessClass.ANALYTIC
    has_singularities: bool = False
    is_periodic: bool = False
    budget_ms: float = 0.0


@dataclass(frozen=True)
class AutoSelectAlgorithmCandidate:
    name: str
    family: str
    expected_cost: float
    expected_accuracy: float
    score: float
    rank: int
    constraints: str
    notes: str


@dataclass(frozen=True)
class AutoSelectReport:
    candidates: tuple[AutoSelectAlgorithmCandidate, ...]
    best_index: int
    reasoning: str
    problem: AutoSelectProblemParams

    @property
    def best_candidate(self) -> AutoSelectAlgorithmCandidate | None:
        if 0 <= self.best_index < len(self.candidates):
            return self.candidates[self.best_index]
        return None


@dataclass(frozen=True)
class _AutoSelectRule:
    name: str
    family: str
    expected_cost: float
    expected_accuracy: float
    constraints: str
    notes: str
    scorer: Callable[[AutoSelectProblemParams], float]


def _autoselect_adjusted_score(raw_score: float, rule: _AutoSelectRule, params: AutoSelectProblemParams) -> float:
    score = float(raw_score)
    if params.budget_ms > 0.0 and rule.expected_cost > 2.0:
        score -= 0.1
    if params.tol < 1e-10:
        score += max(rule.expected_accuracy - 40.0, 0.0) / 100.0
    return max(0.0, min(1.0, score))


def _py_root_brentq_score(params: AutoSelectProblemParams) -> float:
    score = 0.8
    if params.smoothness == AutoSelectSmoothnessClass.DISCONTINUOUS:
        score -= 0.4
    if params.has_singularities:
        score -= 0.2
    return score


def _py_root_newton_score(params: AutoSelectProblemParams) -> float:
    score = 0.7
    if params.smoothness == AutoSelectSmoothnessClass.ANALYTIC:
        score += 0.2
    if params.smoothness == AutoSelectSmoothnessClass.DISCONTINUOUS:
        score = 0.1
    return score


def _py_root_bisection_score(params: AutoSelectProblemParams) -> float:
    return 0.6 if params.has_singularities else 0.5


def _py_integration_gk_score(params: AutoSelectProblemParams) -> float:
    score = 0.85
    if params.smoothness == AutoSelectSmoothnessClass.ANALYTIC:
        score += 0.1
    if params.has_singularities:
        score -= 0.3
    if params.is_periodic:
        score -= 0.1
    return score


def _py_integration_clenshaw_score(params: AutoSelectProblemParams) -> float:
    score = 0.7
    if params.is_periodic:
        score += 0.25
    if params.smoothness == AutoSelectSmoothnessClass.ANALYTIC:
        score += 0.1
    return score


def _py_integration_legendre_score(params: AutoSelectProblemParams) -> float:
    score = 0.6
    if params.smoothness == AutoSelectSmoothnessClass.ANALYTIC:
        score += 0.2
    if params.has_singularities:
        score -= 0.4
    return score


def _py_integration_tanh_sinh_score(params: AutoSelectProblemParams) -> float:
    return 0.9 if params.has_singularities else 0.5


def _py_ode_dopri5_score(params: AutoSelectProblemParams) -> float:
    return 0.3 if params.is_stiff else 0.8


def _py_ode_radau_score(params: AutoSelectProblemParams) -> float:
    return 0.95 if params.is_stiff else 0.5


def _py_ode_bdf_score(params: AutoSelectProblemParams) -> float:
    return 0.8 if params.is_stiff else 0.6


def _py_interp_cubic_spline_score(params: AutoSelectProblemParams) -> float:
    return 0.4 if params.smoothness == AutoSelectSmoothnessClass.DISCONTINUOUS else 0.8


def _py_interp_barycentric_score(params: AutoSelectProblemParams) -> float:
    return 0.9 if params.smoothness == AutoSelectSmoothnessClass.ANALYTIC else 0.65


def _py_interp_pchip_score(params: AutoSelectProblemParams) -> float:
    return 0.7 if params.has_singularities else 0.6


def _py_opt_lbfgs_score(params: AutoSelectProblemParams) -> float:
    score = 0.75
    if params.dimension > 10:
        score += 0.15
    if params.smoothness == AutoSelectSmoothnessClass.ANALYTIC:
        score += 0.1
    return score


def _py_opt_nelder_mead_score(params: AutoSelectProblemParams) -> float:
    score = 0.6
    if params.dimension <= 5:
        score += 0.2
    if params.smoothness == AutoSelectSmoothnessClass.DISCONTINUOUS:
        score += 0.1
    return score


def _py_opt_golden_score(params: AutoSelectProblemParams) -> float:
    return 0.9 if params.dimension == 1 else 0.4


_PY_AUTOSELECT_RULES = {
    AutoSelectProblemType.ROOT_FINDING: (
        _AutoSelectRule(
            "brentq",
            "rootfind",
            1.0,
            52.0,
            "continuous function with a sign-changing bracket",
            "Robust first choice for bracketed root finding.",
            _py_root_brentq_score,
        ),
        _AutoSelectRule(
            "newton_raphson",
            "rootfind",
            0.6,
            52.0,
            "requires derivative information and a smooth local model",
            "Fast local convergence when a good initial guess is available.",
            _py_root_newton_score,
        ),
        _AutoSelectRule(
            "bisection",
            "rootfind",
            2.0,
            48.0,
            "continuous function with a sign-changing bracket",
            "Most conservative choice when robustness dominates speed.",
            _py_root_bisection_score,
        ),
    ),
    AutoSelectProblemType.INTEGRATION: (
        _AutoSelectRule(
            "gauss_kronrod_g7k15",
            "quadrature",
            1.0,
            50.0,
            "smooth finite-interval integrand",
            "Adaptive Gauss-Kronrod is the default smooth quadrature choice.",
            _py_integration_gk_score,
        ),
        _AutoSelectRule(
            "clenshaw_curtis",
            "quadrature",
            1.2,
            50.0,
            "smooth finite-interval or periodic integrand",
            "Chebyshev-style sampling works well for periodic structure.",
            _py_integration_clenshaw_score,
        ),
        _AutoSelectRule(
            "gauss_legendre_n32",
            "quadrature",
            0.5,
            45.0,
            "analytic integrand with a fixed-order budget",
            "Low fixed cost when the integrand is smooth and well behaved.",
            _py_integration_legendre_score,
        ),
        _AutoSelectRule(
            "tanh_sinh",
            "quadrature",
            1.5,
            50.0,
            "endpoint singularities or sharp boundary layers",
            "Best suited to endpoint singular behavior and heavy tails.",
            _py_integration_tanh_sinh_score,
        ),
    ),
    AutoSelectProblemType.ODE: (
        _AutoSelectRule(
            "dopri5",
            "ode",
            1.0,
            45.0,
            "non-stiff initial-value ODE",
            "Dormand-Prince RK45 is the default non-stiff time integrator.",
            _py_ode_dopri5_score,
        ),
        _AutoSelectRule(
            "radau_iia",
            "ode",
            3.0,
            50.0,
            "stiff ODE system",
            "Implicit Radau is the preferred stiff-system solver.",
            _py_ode_radau_score,
        ),
        _AutoSelectRule(
            "bdf_adams",
            "ode",
            2.0,
            48.0,
            "moderately stiff or long-horizon ODE",
            "Multistep methods trade startup cost for long-run efficiency.",
            _py_ode_bdf_score,
        ),
    ),
    AutoSelectProblemType.INTERPOLATION: (
        _AutoSelectRule(
            "cubic_spline",
            "interpolation",
            1.0,
            40.0,
            "smooth sampled data",
            "General-purpose cubic spline interpolation.",
            _py_interp_cubic_spline_score,
        ),
        _AutoSelectRule(
            "barycentric_rational",
            "interpolation",
            1.5,
            50.0,
            "analytic target with high-accuracy needs",
            "Rational barycentric interpolation favors smooth analytic data.",
            _py_interp_barycentric_score,
        ),
        _AutoSelectRule(
            "pchip",
            "interpolation",
            0.8,
            35.0,
            "shape-preserving monotone data",
            "PCHIP helps avoid overshoot near non-smooth transitions.",
            _py_interp_pchip_score,
        ),
    ),
    AutoSelectProblemType.OPTIMIZATION: (
        _AutoSelectRule(
            "lbfgs",
            "optimization",
            1.0,
            45.0,
            "smooth high-dimensional objective",
            "L-BFGS is the default smooth large-scale optimizer.",
            _py_opt_lbfgs_score,
        ),
        _AutoSelectRule(
            "nelder_mead",
            "optimization",
            2.0,
            35.0,
            "low-dimensional or derivative-free search",
            "Simplex search is useful when derivatives are unavailable.",
            _py_opt_nelder_mead_score,
        ),
        _AutoSelectRule(
            "golden_section",
            "optimization",
            0.8,
            48.0,
            "one-dimensional unimodal objective",
            "Golden-section search is the stable one-dimensional choice.",
            _py_opt_golden_score,
        ),
    ),
}


def _py_autoselect_candidates(params: AutoSelectProblemParams) -> tuple[AutoSelectAlgorithmCandidate, ...]:
    rules = _PY_AUTOSELECT_RULES[params.problem_type]
    candidates = [
        AutoSelectAlgorithmCandidate(
            name=rule.name,
            family=rule.family,
            expected_cost=rule.expected_cost,
            expected_accuracy=rule.expected_accuracy,
            score=_autoselect_adjusted_score(rule.scorer(params), rule, params),
            rank=0,
            constraints=rule.constraints,
            notes=rule.notes,
        )
        for rule in rules
    ]
    candidates.sort(key=lambda item: (-item.score, item.expected_cost, item.name))
    ranked = []
    for index, candidate in enumerate(candidates, start=1):
        ranked.append(
            AutoSelectAlgorithmCandidate(
                candidate.name,
                candidate.family,
                candidate.expected_cost,
                candidate.expected_accuracy,
                candidate.score,
                index,
                candidate.constraints,
                candidate.notes,
            )
        )
    return tuple(ranked)


def _py_autoselect_report(params: AutoSelectProblemParams, capacity: int) -> AutoSelectReport:
    candidates = _py_autoselect_candidates(params)[:capacity]
    best_index = 0 if candidates else -1
    reasoning = candidates[0].notes if candidates else "no recommendation"
    return AutoSelectReport(candidates=candidates, best_index=best_index, reasoning=reasoning, problem=params)


def _py_autoselect_report_text(report: AutoSelectReport) -> str:
    lines = [
        f"AutoSelectReport(best={report.best_candidate.name if report.best_candidate else 'none'}, candidates={len(report.candidates)})",
        f"reason={report.reasoning}",
        (
            "problem: "
            f"type={report.problem.problem_type.value} "
            f"dim={report.problem.dimension} "
            f"smooth={report.problem.smoothness.value} "
            f"stiff={int(report.problem.is_stiff)} "
            f"singular={int(report.problem.has_singularities)} "
            f"periodic={int(report.problem.is_periodic)} "
            f"tol={report.problem.tol:.3e} "
            f"budget_ms={report.problem.budget_ms:.3f}"
        ),
    ]
    for candidate in report.candidates:
        lines.append(
            f"{candidate.rank}. {candidate.name} [{candidate.family}] "
            f"score={candidate.score:.3f} cost={candidate.expected_cost:.2f} "
            f"acc={candidate.expected_accuracy:.1f} "
            f"constraints={candidate.constraints} notes={candidate.notes}"
        )
    return "\n".join(lines)


def _copy_autoselect_problem_params(value: HalaAsProblemParams) -> AutoSelectProblemParams:
    return AutoSelectProblemParams(
        problem_type=_autoselect_problem_name(value.type),
        dimension=int(value.dimension),
        domain_lo=float(value.domain_lo),
        domain_hi=float(value.domain_hi),
        tol=float(value.tol),
        is_stiff=bool(value.is_stiff),
        smoothness=_autoselect_smoothness_name(value.smoothness),
        has_singularities=bool(value.has_singularities),
        is_periodic=bool(value.is_periodic),
        budget_ms=float(value.budget_ms),
    )


def _as_autoselect_problem_params(params) -> HalaAsProblemParams:
    if isinstance(params, HalaAsProblemParams):
        return params
    if not isinstance(params, AutoSelectProblemParams):
        raise TypeError("params must be an AutoSelectProblemParams instance")
    return HalaAsProblemParams(
        _autoselect_problem_code(params.problem_type),
        int(params.dimension),
        float(params.domain_lo),
        float(params.domain_hi),
        float(params.tol),
        int(bool(params.is_stiff)),
        _autoselect_smoothness_code(params.smoothness),
        int(bool(params.has_singularities)),
        int(bool(params.is_periodic)),
        float(params.budget_ms),
    )


def _copy_autoselect_candidate(value: HalaAsAlgorithmCandidate) -> AutoSelectAlgorithmCandidate:
    return AutoSelectAlgorithmCandidate(
        _decode(value.name),
        _decode(value.family),
        float(value.expected_cost),
        float(value.expected_accuracy),
        float(value.score),
        int(value.rank),
        _decode(value.constraints),
        _decode(value.notes),
    )


def _copy_autoselect_report(report_ptr) -> AutoSelectReport:
    report = report_ptr.contents
    candidates = tuple(
        _copy_autoselect_candidate(report.candidates[index])
        for index in range(int(report.n_candidates))
    )
    return AutoSelectReport(
        candidates=candidates,
        best_index=int(report.best_index),
        reasoning=_decode(report.reasoning),
        problem=_copy_autoselect_problem_params(report.problem),
    )


def autoselect_default_params(problem_type) -> AutoSelectProblemParams:
    lib = _maybe_autoselect_lib()
    if lib is None:
        return AutoSelectProblemParams(problem_type=_autoselect_problem_name(_autoselect_problem_code(problem_type)))
    params = lib.hala_problem_params_default(_autoselect_problem_code(problem_type))
    return _copy_autoselect_problem_params(params)


def autoselect_recommend(params: AutoSelectProblemParams, capacity: int | None = None) -> AutoSelectReport:
    report_capacity = 4 if capacity is None else int(capacity)
    if report_capacity <= 0:
        raise ValueError("capacity must be positive")
    lib = _maybe_autoselect_lib()
    if lib is None:
        return _py_autoselect_report(params, report_capacity)

    c_params = _as_autoselect_problem_params(params)
    report_ptr = lib.hala_autoselect_report_new(report_capacity)
    if not report_ptr:
        raise MemoryError("hala_autoselect_report_new failed")
    try:
        _check_status(
            lib.hala_auto_select(_ct.byref(c_params), report_ptr),
            "hala_auto_select",
        )
        return _copy_autoselect_report(report_ptr)
    finally:
        lib.hala_autoselect_report_free(report_ptr)


def autoselect_best_algorithm(params: AutoSelectProblemParams) -> str:
    lib = _maybe_autoselect_lib()
    if lib is None:
        report = _py_autoselect_report(params, capacity=4)
        return "none" if report.best_candidate is None else report.best_candidate.name
    c_params = _as_autoselect_problem_params(params)
    return _decode(lib.hala_best_algorithm(_ct.byref(c_params)))


def autoselect_score_candidate(name: str, params: AutoSelectProblemParams) -> float:
    if not isinstance(name, str) or not name:
        raise ValueError("name must be a non-empty string")
    lib = _maybe_autoselect_lib()
    if lib is None:
        for candidate in _py_autoselect_candidates(params):
            if candidate.name == name:
                return float(candidate.score)
        return 0.0
    c_params = _as_autoselect_problem_params(params)
    return float(
        lib.hala_score_candidate(
            name.encode("utf-8"),
            _ct.byref(c_params),
        )
    )


def autoselect_report_text(
    params: AutoSelectProblemParams,
    capacity: int | None = None,
    *,
    buffer_size: int = 4096,
) -> str:
    report_capacity = 4 if capacity is None else int(capacity)
    if report_capacity <= 0:
        raise ValueError("capacity must be positive")
    if buffer_size <= 0:
        raise ValueError("buffer_size must be positive")
    lib = _maybe_autoselect_lib()
    if lib is None:
        return _py_autoselect_report_text(_py_autoselect_report(params, report_capacity))

    c_params = _as_autoselect_problem_params(params)
    report_ptr = lib.hala_autoselect_report_new(report_capacity)
    if not report_ptr:
        raise MemoryError("hala_autoselect_report_new failed")
    try:
        _check_status(
            lib.hala_auto_select(_ct.byref(c_params), report_ptr),
            "hala_auto_select",
        )
        buffer = _ct.create_string_buffer(buffer_size)
        written = int(lib.hala_autoselect_report_str(report_ptr, buffer, buffer_size))
        if written < 0:
            raise ValueError(f"hala_autoselect_report_str failed with status {written}")
        return _decode(buffer.value)
    finally:
        lib.hala_autoselect_report_free(report_ptr)
