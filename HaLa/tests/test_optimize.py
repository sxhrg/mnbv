"""
HaLa 优化模块测试
"""

import pytest
import numpy as np


class TestMinimize:
    """最小化测试"""

    def test_minimize_scalar(self):
        """一元函数最小化"""
        from hala.numeric import minimize_scalar

        result = minimize_scalar(lambda x: (x - 3)**2)
        assert abs(result.x - 3) < 1e-6
        assert abs(result.fun) < 1e-10

    def test_minimize_multivariate(self):
        """多元函数最小化"""
        from hala.numeric import minimize

        def f(x):
            return (x[0] - 1)**2 + (x[1] - 2)**2

        result = minimize(f, [0, 0])
        assert abs(result.x[0] - 1) < 1e-4
        assert abs(result.x[1] - 2) < 1e-4

    def test_minimize_rosenbrock(self):
        """Rosenbrock 函数"""
        from hala.numeric import minimize

        def rosenbrock(x):
            return (1 - x[0])**2 + 100*(x[1] - x[0]**2)**2

        result = minimize(rosenbrock, [0, 0], method='BFGS')
        assert abs(result.x[0] - 1) < 1e-3
        assert abs(result.x[1] - 1) < 1e-3

    def test_minimize_accepts_lbfgsb_alias_without_explicit_gradient(self):
        """L-BFGS-B 别名应复用有限差分梯度路径。"""
        from hala.numeric import minimize

        def f(x):
            return (x[0] - 1.5)**2

        result = minimize(f, [0.0], method='L-BFGS-B')

        assert abs(result.x[0] - 1.5) < 1e-4
        assert abs(result.fun) < 1e-8
        assert result.success


class TestRootFinding:
    """方程求根测试"""

    def test_brentq(self):
        """Brent 方法"""
        from hala.numeric import brentq

        root = brentq(lambda x: x**2 - 2, 0, 2)
        assert abs(root - np.sqrt(2)) < 1e-10

    def test_newton(self):
        """Newton 方法"""
        from hala.numeric import newton

        root = newton(lambda x: x**3 - 8, 1)
        assert abs(root - 2) < 1e-8

    def test_fsolve(self):
        """非线性方程组"""
        from hala.numeric import fsolve

        def equations(x):
            return [x[0] + x[1] - 3, x[0] - x[1] - 1]

        solution = fsolve(equations, [0, 0])
        assert abs(solution[0] - 2) < 1e-8
        assert abs(solution[1] - 1) < 1e-8


class TestCurveFit:
    """曲线拟合测试"""

    def test_curve_fit_linear(self):
        """线性拟合"""
        from hala.numeric import curve_fit

        def linear(x, a, b):
            return a * x + b

        x = np.array([0, 1, 2, 3, 4])
        y = np.array([1, 3, 5, 7, 9])  # y = 2x + 1

        popt, pcov = curve_fit(linear, x, y)
        assert abs(popt[0] - 2) < 1e-10
        assert abs(popt[1] - 1) < 1e-10

    def test_polyfit(self):
        """多项式拟合"""
        from hala.numeric import polyfit, polyval

        x = np.array([0, 1, 2, 3])
        y = np.array([1, 2, 5, 10])  # 近似 y = x^2 + 1

        p = polyfit(x, y, 2)
        y_fit = polyval(p, x)

        # 检查拟合误差
        assert np.max(np.abs(y_fit.data - y)) < 0.5


class TestLinprog:
    """线性规划测试"""

    def test_linprog_basic(self):
        """基础线性规划"""
        from hala.numeric import linprog

        # max x + 2y => min -x - 2y
        # s.t. x + y <= 4, x <= 2, y <= 3
        c = [-1, -2]
        A_ub = [[1, 1], [1, 0], [0, 1]]
        b_ub = [4, 2, 3]

        result = linprog(c, A_ub=A_ub, b_ub=b_ub, bounds=[(0, None), (0, None)])

        assert result.success
        assert abs(result.x[0] - 1) < 1e-6  # x = 1
        assert abs(result.x[1] - 3) < 1e-6  # y = 3


class TestLpTextRoundtrip:
    """LP text import/export regressions."""

    @staticmethod
    def _named_model():
        from hala.optim import hala_lp_model_object_create

        return hala_lp_model_object_create(
            objective=(1.5, -2.0),
            constraint_matrix=((1.0, 2.0), (3.0, 4.0)),
            constraint_lower=(-np.inf, -np.inf),
            constraint_upper=(7.0, 11.0),
            constraint_types=("le", "le"),
            bounds=((0.0, 9.0), (1.0, 12.0)),
            objective_sense="max",
            objective_offset=0.5,
            model_name="factory_mix_custom",
            variable_names=("steel", "copper"),
            constraint_names=("capacity_a", "capacity_b"),
        )

    @staticmethod
    def _default_model():
        from hala.optim import hala_lp_model_object_create

        return hala_lp_model_object_create(
            objective=(2.0, 3.0),
            constraint_matrix=((1.0, 0.0), (0.0, 1.0)),
            constraint_lower=(-np.inf, -np.inf),
            constraint_upper=(5.0, 6.0),
            constraint_types=("le", "le"),
        )

    @staticmethod
    def _assert_roundtrip(actual, expected):
        assert actual.model_name == expected.model_name
        assert actual.variable_names == expected.variable_names
        assert actual.constraint_archive.row_names == expected.constraint_archive.row_names
        assert actual.objective_sense == expected.objective_sense
        assert actual.constraint_types == expected.constraint_types
        assert actual.objective_offset == expected.objective_offset
        np.testing.assert_allclose(actual.objective, expected.objective)
        np.testing.assert_allclose(actual.lower_bounds, expected.lower_bounds)
        np.testing.assert_allclose(actual.upper_bounds, expected.upper_bounds)
        np.testing.assert_allclose(actual.constraint_lower, expected.constraint_lower)
        np.testing.assert_allclose(actual.constraint_upper, expected.constraint_upper)
        np.testing.assert_allclose(actual.constraint_archive.values, expected.constraint_archive.values)

    @pytest.mark.parametrize(
        ("suffix", "writer_name", "reader_name"),
        (
            ("lp", "hala_lp_write_lp_format", "hala_lp_read_lp_format"),
            ("mps", "hala_lp_write_mps", "hala_lp_read_mps"),
        ),
    )
    def test_roundtrip_preserves_explicit_metadata(self, tmp_path, suffix, writer_name, reader_name):
        import hala.optim as optim

        model = self._named_model()
        target = tmp_path / f"named_roundtrip.{suffix}"
        getattr(optim, writer_name)(target, model)
        loaded = getattr(optim, reader_name)(target)

        self._assert_roundtrip(loaded, model)

    @pytest.mark.parametrize(
        ("suffix", "writer_name", "reader_name"),
        (
            ("lp", "hala_lp_write_lp_format", "hala_lp_read_lp_format"),
            ("mps", "hala_lp_write_mps", "hala_lp_read_mps"),
        ),
    )
    def test_roundtrip_preserves_default_metadata(self, tmp_path, suffix, writer_name, reader_name):
        import hala.optim as optim

        model = self._default_model()
        target = tmp_path / f"default_roundtrip.{suffix}"
        getattr(optim, writer_name)(target, model)
        loaded = getattr(optim, reader_name)(target)

        self._assert_roundtrip(loaded, model)

    @pytest.mark.parametrize(
        ("suffix", "writer_name"),
        (
            ("lp", "hala_lp_write_lp_format"),
            ("mps", "hala_lp_write_mps"),
        ),
    )
    def test_named_models_use_native_writer_when_bridge_ready(self, tmp_path, monkeypatch, suffix, writer_name):
        import hala.optim.lp_packet as lp_packet

        if not lp_packet._lp_native_bridge_ready():
            pytest.skip("native LP bridge is unavailable in this environment")

        def _fallback_writer(*args, **kwargs):
            raise AssertionError("expected native LP text writer, but Python fallback was invoked")

        monkeypatch.setattr(lp_packet, "_write_lp_text_format", _fallback_writer)

        model = self._named_model()
        target = tmp_path / f"native_named.{suffix}"
        getattr(lp_packet, writer_name)(target, model)
        text = target.read_text(encoding="utf-8")

        assert f"NAME {model.model_name}" in text
        assert "VAR_NAMES " + " ".join(model.variable_names) in text
        assert "CON_NAMES " + " ".join(model.constraint_archive.row_names) in text


class TestLpFoundation:
    """LP foundation-freeze packet smoke checks."""

    def test_lp_foundation_packet_and_workspace_are_consistent(self):
        from hala.optim import (
            hala_lp_acceptance_report,
            hala_lp_foundation_bundle,
            hala_lp_foundation_packet,
            hala_lp_workspace_entry,
        )

        packet = hala_lp_foundation_packet()
        bundle = hala_lp_foundation_bundle()
        workspace = hala_lp_workspace_entry()
        report = hala_lp_acceptance_report()

        assert packet.packet == "P1-LP-001"
        assert packet.workspace_entry_id == workspace.entry_id
        assert packet.acceptance_report_id == report.report_id
        assert bundle.foundation_packet.packet == packet.packet
        assert bundle.workspace_entry.entry_id == workspace.entry_id
        assert len(bundle.formal_objects) == 7
        assert len(bundle.acceptance_cases) == 3
        assert {item.workflow_id for item in bundle.workflow_contracts} == set(workspace.workflow_ids)
        assert tuple(item.case_id for item in bundle.acceptance_cases) == report.case_ids
        assert report.failed_case_ids == ()
        assert all(item.passed for item in report.gate_results)


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
