"""
HaLa 仿真模块测试
"""

import pytest
import numpy as np


class TestModel:
    """模型创建测试"""

    def test_create_model(self):
        """创建模型"""
        from hala.simulate import Model

        model = Model("TestModel")
        assert model.name == "TestModel"

    def test_add_variable(self):
        """添加变量"""
        from hala.simulate import Model

        model = Model("Test")
        x = model.variable("x", initial=1.0, unit="m")
        assert x.name == "x"
        assert x.initial == 1.0
        assert "x" in model.variables

    def test_add_parameter(self):
        """添加参数"""
        from hala.simulate import Model

        model = Model("Test")
        k = model.parameter("k", value=10.0, unit="N/m")
        assert k.name == "k"
        assert k.value == 10.0
        assert "k" in model.parameters

    def test_add_equation(self):
        """添加方程"""
        from hala.simulate import Model, der

        model = Model("Test")
        x = model.variable("x", initial=1.0)
        model.equation(der(x) == -x)
        assert len(model.equations) == 1


class TestSimulation:
    """仿真测试"""

    def test_exponential_decay(self):
        """指数衰减仿真"""
        from hala.simulate import Model, der, simulate

        model = Model("Decay")
        x = model.variable("x", initial=1.0)
        model.equation(der(x) == -x)

        result = simulate(model, stop_time=5)

        # 检查最终值接近 exp(-5)
        assert abs(result.states[-1, 0] - np.exp(-5)) < 0.01

    def test_harmonic_oscillator(self):
        """简谐振动仿真"""
        from hala.simulate import Model, der, simulate

        model = Model("Oscillator")
        x = model.variable("x", initial=1.0)
        v = model.variable("v", initial=0.0)
        k = model.parameter("k", 1.0)

        model.equation(der(x) == v)
        model.equation(der(v) == -k * x)

        result = simulate(model, stop_time=2*np.pi)

        # 检查周期性（应回到初始位置附近）
        assert abs(result["x"][-1] - 1.0) < 0.1

    def test_mass_spring_damper(self):
        """质量-弹簧-阻尼系统"""
        from hala.simulate import Model, der, simulate

        model = Model("MSD")
        m = model.parameter("m", 1.0)
        k = model.parameter("k", 10.0)
        c = model.parameter("c", 0.5)

        x = model.variable("x", initial=1.0)
        v = model.variable("v", initial=0.0)

        model.equation(der(x) == v)
        model.equation(m * der(v) == -k * x - c * v)

        result = simulate(model, stop_time=10)

        # 阻尼系统应该衰减到接近 0
        assert abs(result["x"][-1]) < 0.1


class TestComponents:
    """组件测试"""

    def test_gain(self):
        """增益组件"""
        from hala.simulate.components import Gain

        g = Gain(K=2.0)
        assert g.output(0, 3.0) == 6.0

    def test_step(self):
        """阶跃信号"""
        from hala.simulate.components import Step

        step = Step(step_time=1.0, initial_value=0, final_value=1)
        assert step.output(0.5) == 0
        assert step.output(1.5) == 1

    def test_sine(self):
        """正弦信号"""
        from hala.simulate.components import Sine

        sine = Sine(amplitude=1.0, frequency=1.0)
        assert abs(sine.output(0)) < 1e-10
        assert abs(sine.output(0.25) - 1.0) < 0.01

    def test_saturation(self):
        """饱和组件"""
        from hala.simulate.components import Saturation

        sat = Saturation(lower=-1, upper=1)
        assert sat.output(0, 0.5) == 0.5
        assert sat.output(0, 2.0) == 1.0
        assert sat.output(0, -2.0) == -1.0

    def test_dead_zone(self):
        """死区组件"""
        from hala.simulate.components import DeadZone

        dz = DeadZone(start=-0.5, end=0.5)
        assert dz.output(0, 0.3) == 0
        assert dz.output(0, 1.0) == 0.5
        assert dz.output(0, -1.0) == -0.5


class TestAnalysis:
    """分析功能测试"""

    def test_linearize(self):
        """线性化"""
        from hala.simulate import Model, der
        from hala.simulate.analysis import linearize

        model = Model("Linear")
        x = model.variable("x", initial=0)
        model.equation(der(x) == -2 * x)

        A, B, C, D = linearize(model)

        # A 矩阵应该接近 -2
        assert abs(A[0, 0] - (-2)) < 0.01

    def test_parameter_sweep(self):
        """参数扫描"""
        from hala.simulate import Model, der
        from hala.simulate.analysis import parameter_sweep

        model = Model("Sweep")
        k = model.parameter("k", 1.0)
        x = model.variable("x", initial=1.0)
        model.equation(der(x) == -k * x)

        result = parameter_sweep(model, "k", [0.5, 1.0, 2.0], stop_time=5)

        assert len(result.results) == 3
        # 更大的 k 应该衰减更快
        assert result.results[2].states[-1, 0] < result.results[0].states[-1, 0]


class TestSimulationResult:
    """仿真结果测试"""

    def test_getitem(self):
        """通过名称获取数据"""
        from hala.simulate import Model, der, simulate

        model = Model("Test")
        x = model.variable("x", initial=1.0)
        model.equation(der(x) == -x)

        result = simulate(model, stop_time=1)

        assert len(result["x"]) > 0
        assert len(result["time"]) > 0

    def test_to_dataframe(self):
        """转换为 DataFrame"""
        pytest.importorskip("pandas")
        from hala.simulate import Model, der, simulate

        model = Model("Test")
        x = model.variable("x", initial=1.0)
        model.equation(der(x) == -x)

        result = simulate(model, stop_time=1)
        df = result.to_dataframe()

        assert "time" in df.columns
        assert "x" in df.columns


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
