"""
HaLa 有限元核心类

提供网格、函数空间、边界条件等基础类。
"""

import numpy as np
from typing import Union, List, Tuple, Optional, Callable, Any
from dataclasses import dataclass

try:
    import fenics as fe
    HAS_FENICS = True
except ImportError:
    try:
        import dolfin as fe
        HAS_FENICS = True
    except ImportError:
        HAS_FENICS = False


def _check_fenics():
    """检查 FEniCS 是否可用"""
    if not HAS_FENICS:
        raise ImportError(
            "有限元模块需要 FEniCS 库。\n"
            "请参考安装指南: https://fenicsproject.org/download/\n"
            "推荐使用 conda: conda install -c conda-forge fenics"
        )


class Mesh:
    """
    有限元网格类

    封装 FEniCS 网格对象。

    参数
    ----
    mesh : fenics.Mesh, optional
        FEniCS 网格对象

    示例
    ----
    >>> mesh = Mesh.unit_square(32, 32)
    >>> print(f"单元数: {mesh.num_cells}")
    """

    def __init__(self, mesh=None):
        _check_fenics()
        self._mesh = mesh

    @classmethod
    def unit_square(cls, nx: int = 8, ny: int = 8,
                    diagonal: str = "right") -> 'Mesh':
        """
        创建单位正方形网格 [0,1] x [0,1]

        参数
        ----
        nx : int
            x 方向单元数
        ny : int
            y 方向单元数
        diagonal : str
            对角线方向 ("left", "right", "crossed")
        """
        _check_fenics()
        mesh = fe.UnitSquareMesh(nx, ny, diagonal)
        return cls(mesh)

    @classmethod
    def unit_cube(cls, nx: int = 8, ny: int = 8, nz: int = 8) -> 'Mesh':
        """
        创建单位立方体网格 [0,1] x [0,1] x [0,1]
        """
        _check_fenics()
        mesh = fe.UnitCubeMesh(nx, ny, nz)
        return cls(mesh)

    @classmethod
    def rectangle(cls, p0: Tuple[float, float], p1: Tuple[float, float],
                  nx: int, ny: int) -> 'Mesh':
        """
        创建矩形网格

        参数
        ----
        p0 : tuple
            左下角坐标
        p1 : tuple
            右上角坐标
        nx, ny : int
            各方向单元数
        """
        _check_fenics()
        mesh = fe.RectangleMesh(fe.Point(p0), fe.Point(p1), nx, ny)
        return cls(mesh)

    @classmethod
    def box(cls, p0: Tuple[float, float, float],
            p1: Tuple[float, float, float],
            nx: int, ny: int, nz: int) -> 'Mesh':
        """
        创建长方体网格
        """
        _check_fenics()
        mesh = fe.BoxMesh(fe.Point(p0), fe.Point(p1), nx, ny, nz)
        return cls(mesh)

    @property
    def num_cells(self) -> int:
        """单元数量"""
        return self._mesh.num_cells()

    @property
    def num_vertices(self) -> int:
        """顶点数量"""
        return self._mesh.num_vertices()

    @property
    def num_edges(self) -> int:
        """边数量"""
        return self._mesh.num_edges()

    @property
    def dim(self) -> int:
        """几何维度"""
        return self._mesh.geometry().dim()

    @property
    def coordinates(self) -> np.ndarray:
        """顶点坐标"""
        return self._mesh.coordinates()

    @property
    def cells(self) -> np.ndarray:
        """单元连接关系"""
        return self._mesh.cells()

    def __repr__(self):
        return f"Mesh(cells={self.num_cells}, vertices={self.num_vertices}, dim={self.dim})"


class FunctionSpace:
    """
    函数空间类

    参数
    ----
    mesh : Mesh
        网格对象
    family : str
        有限元族 ("CG", "DG", "RT", "BDM", etc.)
    degree : int
        多项式次数

    示例
    ----
    >>> mesh = Mesh.unit_square(32, 32)
    >>> V = FunctionSpace(mesh, "CG", 1)  # 线性拉格朗日元
    """

    def __init__(self, mesh: Mesh, family: str = "CG", degree: int = 1,
                 vector: bool = False, dim: int = None):
        _check_fenics()
        self._mesh = mesh

        if vector:
            if dim is None:
                dim = mesh.dim
            self._space = fe.VectorFunctionSpace(mesh._mesh, family, degree, dim=dim)
        else:
            self._space = fe.FunctionSpace(mesh._mesh, family, degree)

        self.family = family
        self.degree = degree

    @classmethod
    def vector(cls, mesh: Mesh, family: str = "CG", degree: int = 1,
               dim: int = None) -> 'FunctionSpace':
        """创建向量函数空间"""
        return cls(mesh, family, degree, vector=True, dim=dim)

    @property
    def dim(self) -> int:
        """自由度数量"""
        return self._space.dim()

    def __repr__(self):
        return f"FunctionSpace({self.family}, degree={self.degree}, dim={self.dim})"


class Function:
    """
    有限元函数类

    参数
    ----
    V : FunctionSpace
        函数空间
    name : str, optional
        函数名称

    示例
    ----
    >>> V = FunctionSpace(mesh, "CG", 1)
    >>> u = Function(V, name="displacement")
    """

    def __init__(self, V: FunctionSpace, name: str = None):
        _check_fenics()
        if name:
            self._func = fe.Function(V._space, name=name)
        else:
            self._func = fe.Function(V._space)
        self._space = V

    @property
    def vector(self) -> np.ndarray:
        """获取自由度向量"""
        return self._func.vector().get_local()

    @vector.setter
    def vector(self, values: np.ndarray):
        """设置自由度向量"""
        self._func.vector().set_local(values)

    def __call__(self, *args):
        """在点处求值"""
        return self._func(*args)

    def __repr__(self):
        name = self._func.name() or "unnamed"
        return f"Function({name}, dim={len(self.vector)})"


def TrialFunction(V: FunctionSpace):
    """
    创建试探函数

    参数
    ----
    V : FunctionSpace
        函数空间

    返回
    ----
    fenics.TrialFunction
    """
    _check_fenics()
    return fe.TrialFunction(V._space)


def TestFunction(V: FunctionSpace):
    """
    创建测试函数

    参数
    ----
    V : FunctionSpace
        函数空间

    返回
    ----
    fenics.TestFunction
    """
    _check_fenics()
    return fe.TestFunction(V._space)


class DirichletBC:
    """
    Dirichlet 边界条件

    参数
    ----
    V : FunctionSpace
        函数空间
    value : Expression, Function, or Constant
        边界值
    boundary : callable or SubDomain
        边界标记函数

    示例
    ----
    >>> bc = DirichletBC(V, 0.0, "on_boundary")
    >>> bc = DirichletBC(V, Expression("sin(x[0])"), lambda x, on_bnd: on_bnd)
    """

    def __init__(self, V: FunctionSpace, value, boundary):
        _check_fenics()

        # 处理边界值
        if isinstance(value, (int, float)):
            value = fe.Constant(value)
        elif isinstance(value, Expression):
            value = value._expr

        # 处理边界标记
        if boundary == "on_boundary":
            self._bc = fe.DirichletBC(V._space, value, "on_boundary")
        elif callable(boundary):
            self._bc = fe.DirichletBC(V._space, value, boundary)
        else:
            self._bc = fe.DirichletBC(V._space, value, boundary)

    def apply(self, A, b=None):
        """应用边界条件到矩阵和向量"""
        if b is not None:
            self._bc.apply(A, b)
        else:
            self._bc.apply(A)


class Expression:
    """
    表达式类

    用于定义空间变化的函数。

    参数
    ----
    expr : str
        表达式字符串，使用 x[0], x[1], x[2] 表示坐标
    degree : int
        插值次数
    **kwargs
        表达式中的参数

    示例
    ----
    >>> f = Expression("sin(pi*x[0])*sin(pi*x[1])", degree=2)
    >>> g = Expression("A*exp(-((x[0]-x0)**2 + (x[1]-y0)**2)/sigma)",
    ...                degree=2, A=1.0, x0=0.5, y0=0.5, sigma=0.1)
    """

    def __init__(self, expr: str, degree: int = 1, **kwargs):
        _check_fenics()
        self._expr = fe.Expression(expr, degree=degree, **kwargs)
        self._expr_str = expr

    def __repr__(self):
        return f"Expression({self._expr_str})"


class Constant:
    """
    常数类

    参数
    ----
    value : float or tuple
        常数值
    """

    def __init__(self, value):
        _check_fenics()
        self._const = fe.Constant(value)

    @property
    def value(self):
        return float(self._const)

    @value.setter
    def value(self, v):
        self._const.assign(v)
