"""
HaLa Modelica 接口模块

提供与 OpenModelica 的接口功能。
"""

import os
import tempfile
from typing import Optional, Dict, List, Any
from dataclasses import dataclass

try:
    from OMPython import OMCSessionZMQ
    HAS_OMPYTHON = True
except ImportError:
    HAS_OMPYTHON = False


def _check_openmodelica():
    """检查 OpenModelica 是否可用"""
    if not HAS_OMPYTHON:
        raise ImportError(
            "Modelica 功能需要 OMPython 库和 OpenModelica。\n"
            "请安装 OpenModelica: https://openmodelica.org/\n"
            "然后运行: pip install OMPython"
        )


class ModelicaModel:
    """
    Modelica 模型类

    封装 OpenModelica 模型的加载、编译和仿真。

    参数
    ----
    name : str
        模型名称
    code : str, optional
        Modelica 代码

    示例
    ----
    >>> model = ModelicaModel.from_code('''
    ...     model Pendulum
    ...         parameter Real L = 1 "摆长";
    ...         parameter Real g = 9.81 "重力加速度";
    ...         Real theta(start = 0.5) "角度";
    ...         Real omega(start = 0) "角速度";
    ...     equation
    ...         der(theta) = omega;
    ...         der(omega) = -g/L * sin(theta);
    ...     end Pendulum;
    ... ''')
    >>> result = model.simulate(stop_time=10)
    """

    def __init__(self, name: str, code: str = None):
        self.name = name
        self.code = code
        self._omc = None
        self._compiled = False
        self._result_file = None

    @classmethod
    def from_code(cls, code: str) -> 'ModelicaModel':
        """
        从 Modelica 代码创建模型

        参数
        ----
        code : str
            Modelica 模型代码

        返回
        ----
        ModelicaModel
            模型对象
        """
        # 从代码中提取模型名称
        import re
        match = re.search(r'model\s+(\w+)', code)
        if not match:
            raise ValueError("无法从代码中找到模型名称")
        name = match.group(1)
        return cls(name, code)

    @classmethod
    def from_file(cls, filepath: str) -> 'ModelicaModel':
        """
        从文件加载 Modelica 模型

        参数
        ----
        filepath : str
            .mo 文件路径

        返回
        ----
        ModelicaModel
            模型对象
        """
        with open(filepath, 'r', encoding='utf-8') as f:
            code = f.read()
        return cls.from_code(code)

    def _init_omc(self):
        """初始化 OpenModelica 连接"""
        _check_openmodelica()
        if self._omc is None:
            self._omc = OMCSessionZMQ()

    def compile(self):
        """编译模型"""
        if self._compiled:
            return

        self._init_omc()

        # 创建临时文件保存模型代码
        if self.code:
            with tempfile.NamedTemporaryFile(mode='w', suffix='.mo',
                                            delete=False, encoding='utf-8') as f:
                f.write(self.code)
                temp_file = f.name

            # 加载模型
            result = self._omc.sendExpression(f'loadFile("{temp_file}")')
            if not result:
                raise RuntimeError(f"加载模型失败: {self._omc.sendExpression('getErrorString()')}")

            os.unlink(temp_file)

        # 编译模型
        result = self._omc.sendExpression(f'buildModel({self.name})')
        if not result or not result[0]:
            error = self._omc.sendExpression('getErrorString()')
            raise RuntimeError(f"编译模型失败: {error}")

        self._compiled = True

    def simulate(self, start_time: float = 0, stop_time: float = 1,
                 number_of_intervals: int = 500,
                 method: str = "dassl",
                 parameters: Dict[str, float] = None) -> 'ModelicaResult':
        """
        仿真模型

        参数
        ----
        start_time : float
            开始时间
        stop_time : float
            结束时间
        number_of_intervals : int
            输出点数
        method : str
            求解方法
        parameters : dict, optional
            参数覆盖

        返回
        ----
        ModelicaResult
            仿真结果
        """
        self.compile()

        # 构建仿真命令
        sim_options = [
            f'startTime={start_time}',
            f'stopTime={stop_time}',
            f'numberOfIntervals={number_of_intervals}',
            f'method="{method}"',
        ]

        if parameters:
            for name, value in parameters.items():
                sim_options.append(f'{name}={value}')

        sim_cmd = f'simulate({self.name}, {", ".join(sim_options)})'
        result = self._omc.sendExpression(sim_cmd)

        if not result or 'resultFile' not in str(result):
            error = self._omc.sendExpression('getErrorString()')
            raise RuntimeError(f"仿真失败: {error}")

        # 获取结果文件
        self._result_file = result.get('resultFile', '')

        return ModelicaResult(self._omc, self._result_file, self.name)

    def get_variables(self) -> List[str]:
        """获取模型中的所有变量"""
        self._init_omc()
        if self.code:
            self.compile()
        result = self._omc.sendExpression(f'getClassNames({self.name})')
        return result if result else []

    def set_parameter(self, name: str, value: float):
        """设置参数值"""
        self._init_omc()
        self._omc.sendExpression(f'setParameterValue({self.name}, {name}, {value})')

    def __del__(self):
        """清理 OMC 会话"""
        if self._omc is not None:
            try:
                self._omc.sendExpression('quit()')
            except:
                pass


class ModelicaResult:
    """Modelica 仿真结果"""

    def __init__(self, omc, result_file: str, model_name: str):
        self._omc = omc
        self._result_file = result_file
        self._model_name = model_name
        self._data_cache = {}

    def get_variable(self, name: str):
        """获取变量数据"""
        if name in self._data_cache:
            return self._data_cache[name]

        import numpy as np

        # 使用 OMC 读取结果
        cmd = f'readSimulationResult("{self._result_file}", {{{name}}})'
        result = self._omc.sendExpression(cmd)

        if result:
            data = np.array(result[0])
            self._data_cache[name] = data
            return data
        return None

    @property
    def time(self):
        """获取时间向量"""
        return self.get_variable('time')

    def __getitem__(self, name: str):
        return self.get_variable(name)

    def plot(self, variables: List[str], title: str = "Modelica 仿真结果"):
        """绘制结果"""
        import matplotlib.pyplot as plt

        t = self.time
        n_vars = len(variables)

        fig, axes = plt.subplots(n_vars, 1, figsize=(10, 3*n_vars), sharex=True)
        if n_vars == 1:
            axes = [axes]

        for ax, var in zip(axes, variables):
            data = self.get_variable(var)
            if data is not None:
                ax.plot(t, data)
                ax.set_ylabel(var)
                ax.grid(True, alpha=0.3)

        axes[-1].set_xlabel('时间 (s)')
        axes[0].set_title(title)
        plt.tight_layout()

        return fig, axes


def load_modelica(filepath: str) -> ModelicaModel:
    """
    加载 Modelica 模型文件

    参数
    ----
    filepath : str
        .mo 文件路径

    返回
    ----
    ModelicaModel
        模型对象
    """
    return ModelicaModel.from_file(filepath)


def compile_model(model: ModelicaModel):
    """
    编译 Modelica 模型

    参数
    ----
    model : ModelicaModel
        模型对象
    """
    model.compile()
