"""Minimal ODE model surface for the public simulate API."""

from __future__ import annotations

from collections import OrderedDict
from dataclasses import dataclass
from typing import Dict, List, Optional

import numpy as np


class Expr:
    def eval(self, env: Dict[str, object]) -> float:
        raise NotImplementedError

    def __add__(self, other):
        return BinaryExpr("+", self, ensure_expr(other))

    def __radd__(self, other):
        return BinaryExpr("+", ensure_expr(other), self)

    def __sub__(self, other):
        return BinaryExpr("-", self, ensure_expr(other))

    def __rsub__(self, other):
        return BinaryExpr("-", ensure_expr(other), self)

    def __mul__(self, other):
        return BinaryExpr("*", self, ensure_expr(other))

    def __rmul__(self, other):
        return BinaryExpr("*", ensure_expr(other), self)

    def __truediv__(self, other):
        return BinaryExpr("/", self, ensure_expr(other))

    def __rtruediv__(self, other):
        return BinaryExpr("/", ensure_expr(other), self)

    def __neg__(self):
        return UnaryExpr("-", self)

    def __eq__(self, other):  # type: ignore[override]
        return Equation(self, ensure_expr(other))


@dataclass(eq=False)
class ConstantExpr(Expr):
    value: float

    def eval(self, env: Dict[str, object]) -> float:
        return float(self.value)


@dataclass(eq=False)
class UnaryExpr(Expr):
    op: str
    operand: Expr

    def eval(self, env: Dict[str, object]) -> float:
        value = self.operand.eval(env)
        if self.op == "-":
            return -value
        raise ValueError(f"unsupported unary operator: {self.op}")


@dataclass(eq=False)
class BinaryExpr(Expr):
    op: str
    left: Expr
    right: Expr

    def eval(self, env: Dict[str, object]) -> float:
        left = self.left.eval(env)
        right = self.right.eval(env)
        if self.op == "+":
            return left + right
        if self.op == "-":
            return left - right
        if self.op == "*":
            return left * right
        if self.op == "/":
            return left / right
        raise ValueError(f"unsupported binary operator: {self.op}")


@dataclass(eq=False)
class Variable(Expr):
    name: str
    initial: float = 0.0
    unit: Optional[str] = None

    def eval(self, env: Dict[str, object]) -> float:
        return float(env["states"][self.name])


@dataclass(eq=False)
class Parameter(Expr):
    name: str
    value: float = 0.0
    unit: Optional[str] = None

    def eval(self, env: Dict[str, object]) -> float:
        return float(env["params"][self.name])


@dataclass(eq=False)
class DerivativeRef(Expr):
    variable: Variable

    def eval(self, env: Dict[str, object]) -> float:
        raise RuntimeError("derivative references must be resolved during compilation")


@dataclass
class Equation:
    lhs: Expr
    rhs: Expr


def ensure_expr(value) -> Expr:
    if isinstance(value, Expr):
        return value
    return ConstantExpr(float(value))


def der(variable: Variable) -> DerivativeRef:
    return DerivativeRef(variable)


def _extract_derivative_term(expr: Expr):
    if isinstance(expr, DerivativeRef):
        return expr.variable, ConstantExpr(1.0)
    if isinstance(expr, BinaryExpr) and expr.op == "*":
        if isinstance(expr.left, DerivativeRef):
            return expr.left.variable, expr.right
        if isinstance(expr.right, DerivativeRef):
            return expr.right.variable, expr.left
    return None, None


class Model:
    def __init__(self, name: str):
        self.name = name
        self.variables: "OrderedDict[str, Variable]" = OrderedDict()
        self.parameters: "OrderedDict[str, Parameter]" = OrderedDict()
        self.equations: List[Equation] = []
        self.state_variables: List[Variable] = []
        self.n_states = 0
        self._compiled = False
        self._ode_map: Dict[str, Expr] = {}

    def variable(self, name: str, initial: float = 0.0, unit: Optional[str] = None) -> Variable:
        variable = Variable(name=name, initial=float(initial), unit=unit)
        self.variables[name] = variable
        self._compiled = False
        return variable

    def parameter(self, name: str, value: float = 0.0, unit: Optional[str] = None) -> Parameter:
        parameter = Parameter(name=name, value=float(value), unit=unit)
        self.parameters[name] = parameter
        self._compiled = False
        return parameter

    def equation(self, equation: Equation) -> Equation:
        if not isinstance(equation, Equation):
            raise TypeError("equation() expects an equation built from symbolic expressions")
        self.equations.append(equation)
        self._compiled = False
        return equation

    def get_initial_state(self) -> np.ndarray:
        if not self.state_variables:
            self.state_variables = list(self.variables.values())
            self.n_states = len(self.state_variables)
        return np.array([variable.initial for variable in self.state_variables], dtype=float)

    def compile(self):
        self.state_variables = list(self.variables.values())
        self.n_states = len(self.state_variables)
        self._ode_map = {}

        for equation in self.equations:
            variable, coefficient = _extract_derivative_term(equation.lhs)
            rhs = equation.rhs
            if variable is None:
                variable, coefficient = _extract_derivative_term(equation.rhs)
                if variable is None:
                    raise ValueError("each equation must contain exactly one derivative term")
                rhs = equation.lhs
            self._ode_map[variable.name] = rhs / coefficient

        self._compiled = True
        return self

    def _make_env(self, x: np.ndarray) -> Dict[str, object]:
        return {
            "states": {
                variable.name: float(x[index])
                for index, variable in enumerate(self.state_variables)
            },
            "params": {
                name: float(parameter.value)
                for name, parameter in self.parameters.items()
            },
        }

    def _ode_func(self, t: float, x: np.ndarray) -> np.ndarray:
        if not self._compiled:
            self.compile()
        env = self._make_env(np.asarray(x, dtype=float))
        dxdt = np.zeros(self.n_states, dtype=float)
        for index, variable in enumerate(self.state_variables):
            expr = self._ode_map.get(variable.name)
            if expr is not None:
                dxdt[index] = float(expr.eval(env))
        return dxdt
