from dataclasses import replace
import math

import numpy as np
import pytest

import hala


def test_native_foundations_are_exported():
    numeric = hala.numeric

    assert callable(numeric.RandomStream)
    assert callable(numeric.QuasiSequence)
    assert callable(numeric.CubicSpline)
    assert callable(numeric.BSpline)
    assert callable(numeric.BezierCurve)
    assert callable(numeric.DoubleDouble)
    assert callable(numeric.autoselect_default_params)
    assert callable(numeric.autoselect_recommend)
    assert callable(numeric.autoselect_best_algorithm)
    assert callable(numeric.autoselect_score_candidate)
    assert callable(numeric.autoselect_report_text)
    assert callable(numeric.simd_fallback_statement)
    assert callable(numeric.simd_sum)
    assert callable(numeric.parameter_sweep)


@pytest.mark.skipif(not hala.native_backends()["c_ctypes"], reason="ctypes native backend unavailable")
def test_native_foundations_execute_against_c_library():
    numeric = hala.numeric

    stream = numeric.RandomStream(seed=123456789)
    assert 0.0 <= stream.next_f64() < 1.0

    mc = stream.monte_carlo(lambda p: p[0], [0.0], [1.0], n_samples=4096)
    assert mc.n_samples == 4096
    assert abs(mc.mean - 0.5) < 0.05

    quasi = numeric.QuasiSequence("halton", 2)
    first = quasi.next()
    second = quasi.next()
    assert np.allclose(first, np.array([0.5, 1.0 / 3.0]))
    assert np.allclose(second, np.array([0.25, 2.0 / 3.0]))

    spline = numeric.CubicSpline(
        [0.0, 1.0, 2.0, 3.0],
        [1.0, 1.0, 3.0, 13.0],
        numeric.BoundaryCondition.not_a_knot(),
    )
    assert abs(spline.eval(1.5) - 1.375) < 1e-12

    bspline = numeric.BSpline(
        [0.0, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0],
        [0.0, 1.0, 2.0, 3.0],
        3,
    )
    assert abs(bspline.eval(0.5) - 1.5) < 1e-12

    curve = numeric.BezierCurve([0.0, 1.0, 2.0, 3.0], [0.0, 2.0, 2.0, 0.0])
    left, right = curve.split(0.5)
    assert np.allclose(left.eval(0.5), curve.eval(0.25))
    assert np.allclose(right.eval(0.5), curve.eval(0.75))

    dd = numeric.DoubleDouble.pi()
    assert abs(float(dd) - math.pi) < 1e-15

    session = numeric.PrecisionSession("f64", "always")
    assert session.promote("ill_conditioned") == "dd"
    assert session.demote("stabilized") == "f64"
    assert len(session.trace) == 2

    integration_params = numeric.autoselect_default_params(
        numeric.AutoSelectProblemType.INTEGRATION
    )
    integration_report = numeric.autoselect_recommend(integration_params, capacity=4)
    assert integration_report.best_candidate is not None
    assert integration_report.best_candidate.name == "gauss_kronrod_g7k15"
    assert numeric.autoselect_best_algorithm(integration_params) == "gauss_kronrod_g7k15"
    assert (
        numeric.autoselect_score_candidate("gauss_kronrod_g7k15", integration_params)
        > numeric.autoselect_score_candidate("tanh_sinh", integration_params)
    )
    integration_text = numeric.autoselect_report_text(integration_params, capacity=4)
    assert "AutoSelectReport(best=gauss_kronrod_g7k15" in integration_text
    assert "Adaptive Gauss-Kronrod" in integration_text

    stiff_ode_params = replace(
        numeric.autoselect_default_params(numeric.AutoSelectProblemType.ODE),
        is_stiff=True,
    )
    stiff_ode_report = numeric.autoselect_recommend(stiff_ode_params, capacity=4)
    assert stiff_ode_report.best_candidate is not None
    assert stiff_ode_report.best_candidate.name == "radau_iia"

    fallback = numeric.simd_fallback_statement()
    assert fallback.enabled is True
    assert numeric.simd_sum([1.0, -2.0, 3.5, 4.0, -0.5]) == pytest.approx(6.0)

    plan = numeric.SweepPlan((numeric.ParamAxis("alpha", 0.0, 1.0, 5),))
    result = numeric.parameter_sweep(lambda p: p[0] * p[0], plan)
    assert result.grid.shape == (5,)
    assert np.allclose(result.values, np.array([0.0, 0.0625, 0.25, 0.5625, 1.0]))
    assert result.convergence_rate == pytest.approx(1.0)


@pytest.mark.skipif(not hala.native_backends()["c_ctypes"], reason="ctypes native backend unavailable")
def test_float_model_native_support_paths_execute_against_c_library():
    numeric = hala.numeric

    family = numeric.precision_family_declaration("float80")
    assert family.name.value == "float80"
    assert family.total_bits == 80

    descriptor = numeric.native_wide_precision_descriptor("float80")
    assert descriptor is not None
    assert descriptor.name.value == "float80"
    assert descriptor.backing_precision == "dd"
    assert descriptor.surface_range_proxy is True

    f128_descriptor = numeric.native_wide_precision_descriptor("float128")
    assert f128_descriptor is not None
    assert f128_descriptor.name.value == "float128"
    assert f128_descriptor.backing_precision == "qd"

    archive = numeric.reference_comparison_archive_f80_dd(
        (1.0, math.ldexp(1.0, -70)),
        (1.0, 0.0),
        tolerance_abs=1.0e-20,
        tolerance_rel=1.0e-20,
        tolerance_ulp=4,
    )
    assert archive.absolute_error > 0.0
    assert archive.within_abs_tol is True
    assert archive.within_rel_tol is True
    assert archive.within_ulp_tol is True
    assert archive.passed is True
