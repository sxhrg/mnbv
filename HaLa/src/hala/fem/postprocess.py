"""
HaLa 有限元后处理

提供可视化、误差计算、插值等后处理功能。
"""

import numpy as np
from typing import Union, List, Optional, Tuple

try:
    import fenics as fe
    HAS_FENICS = True
except ImportError:
    try:
        import dolfin as fe
        HAS_FENICS = True
    except ImportError:
        HAS_FENICS = False

from hala.fem.core import Mesh, Function, FunctionSpace, Expression, _check_fenics


def plot_solution(u: Function, title: str = "Solution",
                  cmap: str = "viridis", **kwargs):
    """
    绘制有限元解

    参数
    ----
    u : Function
        有限元函数
    title : str
        图标题
    cmap : str
        颜色映射
    **kwargs
        传递给 matplotlib 的参数

    返回
    ----
    fig, ax
        matplotlib 图形对象
    """
    _check_fenics()
    import matplotlib.pyplot as plt
    import matplotlib.tri as tri

    # 获取网格数据
    mesh = u._func.function_space().mesh()
    coords = mesh.coordinates()
    cells = mesh.cells()

    # 获取函数值
    values = u._func.compute_vertex_values(mesh)

    # 创建三角剖分
    if mesh.geometry().dim() == 2:
        triangulation = tri.Triangulation(coords[:, 0], coords[:, 1], cells)

        fig, ax = plt.subplots(figsize=(10, 8))
        tcf = ax.tripcolor(triangulation, values, cmap=cmap, **kwargs)
        plt.colorbar(tcf, ax=ax)
        ax.set_title(title)
        ax.set_xlabel('x')
        ax.set_ylabel('y')
        ax.set_aspect('equal')

        return fig, ax
    else:
        raise NotImplementedError("3D 绑图请使用 ParaView 或 PyVista")


def plot_mesh(mesh: Mesh, title: str = "Mesh", **kwargs):
    """
    绘制网格

    参数
    ----
    mesh : Mesh
        网格对象
    title : str
        图标题

    返回
    ----
    fig, ax
        matplotlib 图形对象
    """
    _check_fenics()
    import matplotlib.pyplot as plt
    import matplotlib.tri as tri

    coords = mesh.coordinates
    cells = mesh.cells

    if mesh.dim == 2:
        triangulation = tri.Triangulation(coords[:, 0], coords[:, 1], cells)

        fig, ax = plt.subplots(figsize=(10, 8))
        ax.triplot(triangulation, 'b-', linewidth=0.5, **kwargs)
        ax.set_title(title)
        ax.set_xlabel('x')
        ax.set_ylabel('y')
        ax.set_aspect('equal')

        return fig, ax
    else:
        raise NotImplementedError("3D 网格绘制请使用 ParaView 或 PyVista")


def compute_error(u: Function, u_exact, norm_type: str = "L2") -> float:
    """
    计算误差范数

    参数
    ----
    u : Function
        数值解
    u_exact : Expression or Function
        精确解
    norm_type : str
        范数类型: "L2", "H1", "Linf"

    返回
    ----
    float
        误差值

    示例
    ----
    >>> u_exact = Expression("sin(pi*x[0])*sin(pi*x[1])", degree=4)
    >>> error = compute_error(u, u_exact, "L2")
    """
    _check_fenics()

    # 处理精确解
    if isinstance(u_exact, Expression):
        u_exact = u_exact._expr

    # 计算误差
    if norm_type == "L2":
        error = fe.errornorm(u_exact, u._func, 'L2')
    elif norm_type == "H1":
        error = fe.errornorm(u_exact, u._func, 'H1')
    elif norm_type == "Linf":
        # L∞ 范数需要特殊处理
        V = u._func.function_space()
        u_e = fe.interpolate(u_exact, V)
        error_func = fe.Function(V)
        error_func.vector()[:] = np.abs(u._func.vector()[:] - u_e.vector()[:])
        error = error_func.vector().max()
    else:
        raise ValueError(f"未知的范数类型: {norm_type}")

    return error


def compute_norm(u: Function, norm_type: str = "L2") -> float:
    """
    计算函数范数

    参数
    ----
    u : Function
        有限元函数
    norm_type : str
        范数类型: "L2", "H1", "H10"

    返回
    ----
    float
        范数值
    """
    _check_fenics()

    if norm_type == "L2":
        return fe.norm(u._func, 'L2')
    elif norm_type == "H1":
        return fe.norm(u._func, 'H1')
    elif norm_type == "H10":
        return fe.norm(u._func, 'H10')
    else:
        raise ValueError(f"未知的范数类型: {norm_type}")


def interpolate(expr, V: FunctionSpace) -> Function:
    """
    将表达式插值到函数空间

    参数
    ----
    expr : Expression or Function
        要插值的表达式
    V : FunctionSpace
        目标函数空间

    返回
    ----
    Function
        插值后的函数

    示例
    ----
    >>> f = Expression("sin(pi*x[0])", degree=2)
    >>> f_h = interpolate(f, V)
    """
    _check_fenics()

    if isinstance(expr, Expression):
        expr = expr._expr
    elif isinstance(expr, Function):
        expr = expr._func

    u = Function(V)
    u._func = fe.interpolate(expr, V._space)
    return u


def project(expr, V: FunctionSpace, bcs: List = None) -> Function:
    """
    将表达式投影到函数空间

    参数
    ----
    expr : Expression, Function, or UFL expression
        要投影的表达式
    V : FunctionSpace
        目标函数空间
    bcs : list, optional
        边界条件

    返回
    ----
    Function
        投影后的函数

    示例
    ----
    >>> # 投影梯度
    >>> grad_u = project(grad(u), V_vec)
    """
    _check_fenics()

    if isinstance(expr, Expression):
        expr = expr._expr
    elif isinstance(expr, Function):
        expr = expr._func

    bcs_list = None
    if bcs:
        bcs_list = [bc._bc for bc in bcs]

    u = Function(V)
    u._func = fe.project(expr, V._space, bcs=bcs_list)
    return u


def save_solution(u: Function, filename: str, name: str = "u"):
    """
    保存解到文件

    支持格式: PVD, XDMF, HDF5

    参数
    ----
    u : Function
        有限元函数
    filename : str
        文件路径
    name : str
        变量名称
    """
    _check_fenics()

    if filename.endswith('.pvd'):
        file = fe.File(filename)
        u._func.rename(name, name)
        file << u._func
    elif filename.endswith('.xdmf'):
        with fe.XDMFFile(filename) as f:
            u._func.rename(name, name)
            f.write(u._func)
    elif filename.endswith('.h5') or filename.endswith('.hdf5'):
        mesh = u._func.function_space().mesh()
        hdf = fe.HDF5File(mesh.mpi_comm(), filename, "w")
        hdf.write(u._func, f"/{name}")
        hdf.close()
    else:
        raise ValueError(f"不支持的文件格式: {filename}")


def load_solution(filename: str, V: FunctionSpace, name: str = "u") -> Function:
    """
    从文件加载解

    参数
    ----
    filename : str
        文件路径
    V : FunctionSpace
        函数空间
    name : str
        变量名称

    返回
    ----
    Function
        加载的函数
    """
    _check_fenics()

    u = Function(V)

    if filename.endswith('.xdmf'):
        with fe.XDMFFile(filename) as f:
            f.read(u._func, name)
    elif filename.endswith('.h5') or filename.endswith('.hdf5'):
        mesh = V._space.mesh()
        hdf = fe.HDF5File(mesh.mpi_comm(), filename, "r")
        hdf.read(u._func, f"/{name}")
        hdf.close()
    else:
        raise ValueError(f"不支持的文件格式: {filename}")

    return u


def point_evaluation(u: Function, points: np.ndarray) -> np.ndarray:
    """
    在指定点处求值

    参数
    ----
    u : Function
        有限元函数
    points : ndarray
        点坐标数组 (n x dim)

    返回
    ----
    ndarray
        函数值数组
    """
    _check_fenics()

    points = np.atleast_2d(points)
    values = np.zeros(len(points))

    for i, point in enumerate(points):
        try:
            values[i] = u._func(point)
        except RuntimeError:
            values[i] = np.nan

    return values


def line_integral(u: Function, p0: Tuple, p1: Tuple, n_points: int = 100) -> float:
    """
    计算线积分

    参数
    ----
    u : Function
        有限元函数
    p0 : tuple
        起点
    p1 : tuple
        终点
    n_points : int
        采样点数

    返回
    ----
    float
        积分值
    """
    _check_fenics()

    p0 = np.array(p0)
    p1 = np.array(p1)
    length = np.linalg.norm(p1 - p0)

    # 采样点
    t = np.linspace(0, 1, n_points)
    points = np.outer(1 - t, p0) + np.outer(t, p1)

    # 求值
    values = point_evaluation(u, points)

    # 梯形积分
    integral = np.trapz(values, dx=length / (n_points - 1))

    return integral
