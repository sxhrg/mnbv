"""
HaLa 有限元求解器

提供线性和非线性 PDE 求解功能。
"""

import numpy as np
from typing import Union, List, Optional, Any

try:
    import fenics as fe
    HAS_FENICS = True
except ImportError:
    try:
        import dolfin as fe
        HAS_FENICS = True
    except ImportError:
        HAS_FENICS = False

from hala.fem.core import Function, FunctionSpace, DirichletBC, _check_fenics


def solve_pde(a, L, u: Function, bcs: Union[DirichletBC, List[DirichletBC]] = None,
              solver_parameters: dict = None):
    """
    求解线性变分问题

    求解 a(u, v) = L(v) 对所有 v

    参数
    ----
    a : Form
        双线性形式
    L : Form
        线性形式
    u : Function
        解函数
    bcs : DirichletBC or list
        边界条件
    solver_parameters : dict, optional
        求解器参数

    示例
    ----
    >>> # 泊松方程 -Δu = f
    >>> a = inner(grad(u), grad(v)) * dx
    >>> L = f * v * dx
    >>> u = Function(V)
    >>> solve_pde(a, L, u, bc)
    """
    _check_fenics()

    # 处理边界条件
    if bcs is None:
        bcs_list = []
    elif isinstance(bcs, DirichletBC):
        bcs_list = [bcs._bc]
    else:
        bcs_list = [bc._bc for bc in bcs]

    # 求解
    if solver_parameters:
        fe.solve(a == L, u._func, bcs_list, solver_parameters=solver_parameters)
    else:
        fe.solve(a == L, u._func, bcs_list)

    return u


def solve_linear(A, b, u: Function, bcs: Union[DirichletBC, List[DirichletBC]] = None,
                 method: str = "lu"):
    """
    求解线性系统 Au = b

    参数
    ----
    A : Matrix
        系统矩阵
    b : Vector
        右端向量
    u : Function
        解函数
    bcs : DirichletBC or list
        边界条件
    method : str
        求解方法 ("lu", "cg", "gmres", etc.)
    """
    _check_fenics()

    # 应用边界条件
    if bcs is not None:
        if isinstance(bcs, DirichletBC):
            bcs = [bcs]
        for bc in bcs:
            bc._bc.apply(A, b)

    # 求解
    fe.solve(A, u._func.vector(), b, method)

    return u


def solve_nonlinear(F, u: Function, bcs: Union[DirichletBC, List[DirichletBC]] = None,
                    J=None, solver_parameters: dict = None):
    """
    求解非线性变分问题

    求解 F(u; v) = 0 对所有 v

    参数
    ----
    F : Form
        非线性形式（残差）
    u : Function
        解函数（也是初始猜测）
    bcs : DirichletBC or list
        边界条件
    J : Form, optional
        Jacobian（如果为 None，自动计算）
    solver_parameters : dict, optional
        求解器参数

    示例
    ----
    >>> # 非线性泊松方程 -Δu + u^3 = f
    >>> F = inner(grad(u), grad(v)) * dx + u**3 * v * dx - f * v * dx
    >>> solve_nonlinear(F, u, bc)
    """
    _check_fenics()

    # 处理边界条件
    if bcs is None:
        bcs_list = []
    elif isinstance(bcs, DirichletBC):
        bcs_list = [bcs._bc]
    else:
        bcs_list = [bc._bc for bc in bcs]

    # 计算 Jacobian
    if J is None:
        J = fe.derivative(F, u._func)

    # 求解
    problem = fe.NonlinearVariationalProblem(F, u._func, bcs_list, J)
    solver = fe.NonlinearVariationalSolver(problem)

    if solver_parameters:
        for key, value in solver_parameters.items():
            solver.parameters[key] = value

    solver.solve()

    return u


class LinearVariationalProblem:
    """
    线性变分问题

    参数
    ----
    a : Form
        双线性形式
    L : Form
        线性形式
    u : Function
        解函数
    bcs : list
        边界条件列表
    """

    def __init__(self, a, L, u: Function,
                 bcs: List[DirichletBC] = None):
        _check_fenics()

        bcs_list = []
        if bcs:
            bcs_list = [bc._bc for bc in bcs]

        self._problem = fe.LinearVariationalProblem(a, L, u._func, bcs_list)
        self._u = u


class LinearVariationalSolver:
    """
    线性变分问题求解器

    参数
    ----
    problem : LinearVariationalProblem
        变分问题
    """

    def __init__(self, problem: LinearVariationalProblem):
        _check_fenics()
        self._solver = fe.LinearVariationalSolver(problem._problem)
        self._problem = problem

    def solve(self):
        """求解问题"""
        self._solver.solve()
        return self._problem._u

    @property
    def parameters(self):
        """求解器参数"""
        return self._solver.parameters


class NonlinearVariationalProblem:
    """
    非线性变分问题

    参数
    ----
    F : Form
        残差形式
    u : Function
        解函数
    bcs : list
        边界条件列表
    J : Form, optional
        Jacobian
    """

    def __init__(self, F, u: Function,
                 bcs: List[DirichletBC] = None, J=None):
        _check_fenics()

        bcs_list = []
        if bcs:
            bcs_list = [bc._bc for bc in bcs]

        if J is None:
            J = fe.derivative(F, u._func)

        self._problem = fe.NonlinearVariationalProblem(F, u._func, bcs_list, J)
        self._u = u


class NonlinearVariationalSolver:
    """
    非线性变分问题求解器

    参数
    ----
    problem : NonlinearVariationalProblem
        变分问题
    """

    def __init__(self, problem: NonlinearVariationalProblem):
        _check_fenics()
        self._solver = fe.NonlinearVariationalSolver(problem._problem)
        self._problem = problem

    def solve(self):
        """求解问题"""
        self._solver.solve()
        return self._problem._u

    @property
    def parameters(self):
        """求解器参数"""
        return self._solver.parameters


def assemble(form):
    """
    组装有限元形式

    参数
    ----
    form : Form
        变分形式

    返回
    ----
    Matrix or Vector
        组装后的矩阵或向量
    """
    _check_fenics()
    return fe.assemble(form)


def assemble_system(a, L, bcs: List[DirichletBC] = None):
    """
    组装线性系统

    参数
    ----
    a : Form
        双线性形式
    L : Form
        线性形式
    bcs : list
        边界条件

    返回
    ----
    A : Matrix
        系统矩阵
    b : Vector
        右端向量
    """
    _check_fenics()

    bcs_list = []
    if bcs:
        bcs_list = [bc._bc for bc in bcs]

    return fe.assemble_system(a, L, bcs_list)
