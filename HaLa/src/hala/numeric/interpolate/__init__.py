"""Public interpolation facade for ``hala.numeric``."""

from __future__ import annotations

from dataclasses import dataclass
from typing import Any, Callable, Optional, Tuple

import numpy as np

from hala.numeric.matrix import ArrayLike, Matrix

from .interpolate import (
    AkimaSpline,
    CubicSpline,
    LinearSpline,
    PCHIP,
    QuadraticSpline,
    RBFInterpolator,
    interp2d_bicubic,
    interp2d_bilinear,
    lagrange_interpolate,
    newton_interpolate,
)


def _to_numpy(value: ArrayLike) -> np.ndarray:
    if isinstance(value, Matrix):
        return np.asarray(value.data, dtype=np.float64)
    return np.asarray(value, dtype=np.float64)


@dataclass
class _Interp1dFunc:
    x: np.ndarray
    y: np.ndarray
    kind: str = "linear"
    fill_value: Any = np.nan
    bounds_error: bool = False

    def __post_init__(self) -> None:
        self.kind = str(self.kind).strip().lower()
        if self.kind == "slinear":
            self.kind = "linear"
        if self.kind not in {"linear", "nearest", "zero", "quadratic", "cubic"}:
            raise ValueError(f"unsupported interp1d kind: {self.kind}")
        if self.x.ndim != 1 or self.y.ndim != 1:
            raise ValueError("interp1d expects 1D x and y arrays")
        if self.x.shape != self.y.shape:
            raise ValueError("x and y must have the same length")
        if self.x.size < 2:
            raise ValueError("interp1d requires at least two samples")

        order = np.argsort(self.x)
        self.x = np.asarray(self.x[order], dtype=np.float64)
        self.y = np.asarray(self.y[order], dtype=np.float64)
        if np.any(np.diff(self.x) <= 0):
            raise ValueError("x must be strictly increasing")

        if self.kind == "quadratic":
            self._spline = QuadraticSpline(self.x, self.y, bc_type="not-a-knot")
        elif self.kind == "cubic":
            self._spline = CubicSpline(self.x, self.y, bc_type="natural")
        else:
            self._spline = None

    def __call__(self, x_new: ArrayLike) -> Any:
        x_eval = np.atleast_1d(np.asarray(x_new, dtype=np.float64))
        result = np.empty_like(x_eval)

        for idx, xi in enumerate(x_eval):
            if self.bounds_error and (xi < self.x[0] or xi > self.x[-1]):
                raise ValueError(f"value {xi} is outside [{self.x[0]}, {self.x[-1]}]")

            if xi < self.x[0] or xi > self.x[-1]:
                result[idx] = self.fill_value
                continue

            if self.kind == "nearest":
                result[idx] = self.y[np.argmin(np.abs(self.x - xi))]
                continue

            if self._spline is not None:
                result[idx] = self._spline(xi)
                continue

            left = max(0, min(np.searchsorted(self.x, xi) - 1, len(self.x) - 2))
            x0, x1 = self.x[left], self.x[left + 1]
            y0, y1 = self.y[left], self.y[left + 1]
            if self.kind == "zero":
                result[idx] = y0
            else:
                t = (xi - x0) / (x1 - x0)
                result[idx] = y0 + t * (y1 - y0)

        return float(result[0]) if np.isscalar(x_new) else result


@dataclass
class _Interp2dFunc:
    x: np.ndarray
    y: np.ndarray
    z: np.ndarray
    kind: str = "linear"

    def __call__(self, xi: ArrayLike, yi: ArrayLike) -> Any:
        xs = np.atleast_1d(np.asarray(xi, dtype=np.float64))
        ys = np.atleast_1d(np.asarray(yi, dtype=np.float64))
        kernel = interp2d_bicubic if self.kind == "cubic" else interp2d_bilinear

        if xs.size == 1 and ys.size == 1:
            return float(kernel(self.x, self.y, self.z, float(xs[0]), float(ys[0])))

        values = np.zeros((len(xs), len(ys)), dtype=np.float64)
        for i, xv in enumerate(xs):
            for j, yv in enumerate(ys):
                values[i, j] = kernel(self.x, self.y, self.z, float(xv), float(yv))
        return values


def interp1d(
    x: ArrayLike,
    y: ArrayLike,
    kind: str = "linear",
    fill_value: Any = np.nan,
    bounds_error: bool = False,
    **_: Any,
) -> Callable[[ArrayLike], Any]:
    return _Interp1dFunc(_to_numpy(x), _to_numpy(y), kind=kind, fill_value=fill_value, bounds_error=bounds_error)


def interp2d(
    x: ArrayLike,
    y: ArrayLike,
    z: ArrayLike,
    kind: str = "linear",
    **_: Any,
) -> Callable[[ArrayLike, ArrayLike], Any]:
    return _Interp2dFunc(_to_numpy(x), _to_numpy(y), _to_numpy(z), kind=kind)


def griddata(
    points: ArrayLike,
    values: ArrayLike,
    xi: ArrayLike,
    method: str = "linear",
    fill_value: float = np.nan,
    **_: Any,
) -> Matrix:
    pts = _to_numpy(points)
    vals = _to_numpy(values)
    x_eval = _to_numpy(xi)

    if method == "nearest":
        result = np.empty(x_eval.shape[0], dtype=np.float64)
        for i, point in enumerate(x_eval):
            distances = np.sqrt(np.sum((pts - point) ** 2, axis=1))
            result[i] = vals[np.argmin(distances)]
        return Matrix(result, copy=False)

    kernel = "thin_plate" if method == "cubic" else "gaussian"
    interpolator = RBFInterpolator(pts, vals, kernel=kernel)
    result = interpolator(x_eval)
    result = np.asarray(result, dtype=np.float64)
    if np.any(~np.isfinite(result)):
        result = np.where(np.isfinite(result), result, fill_value)
    return Matrix(result, copy=False)


def spline(
    x: ArrayLike,
    y: ArrayLike,
    k: int = 3,
    s: Optional[float] = None,
    *,
    bc_type: str = "natural",
    bc_values: Optional[Tuple[float, float]] = None,
) -> LinearSpline | QuadraticSpline | CubicSpline:
    _ = s
    if k == 1:
        return LinearSpline(_to_numpy(x), _to_numpy(y))
    if k == 2:
        return QuadraticSpline(_to_numpy(x), _to_numpy(y), bc_type=bc_type, bc_values=bc_values)
    if k == 3:
        return CubicSpline(_to_numpy(x), _to_numpy(y), bc_type=bc_type, bc_values=bc_values)
    raise NotImplementedError("HaLa currently exposes spline orders k=1, k=2, and k=3 only")


def pchip(x: ArrayLike, y: ArrayLike) -> PCHIP:
    return PCHIP(_to_numpy(x), _to_numpy(y))


def akima(x: ArrayLike, y: ArrayLike) -> AkimaSpline:
    return AkimaSpline(_to_numpy(x), _to_numpy(y))


def barycentric(x: ArrayLike, y: ArrayLike) -> Callable[[ArrayLike], Any]:
    x_data = _to_numpy(x)
    y_data = _to_numpy(y)
    return lambda x_new: lagrange_interpolate(x_data, y_data, np.asarray(x_new, dtype=np.float64))


def krogh(x: ArrayLike, y: ArrayLike) -> Callable[[ArrayLike], Any]:
    x_data = _to_numpy(x)
    y_data = _to_numpy(y)
    return lambda x_new: newton_interpolate(x_data, y_data, np.asarray(x_new, dtype=np.float64))


def polyfit(x: ArrayLike, y: ArrayLike, deg: int) -> Matrix:
    return Matrix(np.polyfit(_to_numpy(x), _to_numpy(y), deg), copy=False)


def polyval(p: ArrayLike, x: ArrayLike) -> Matrix:
    coeffs = _to_numpy(p)
    values = np.polyval(coeffs, _to_numpy(x))
    return Matrix(values, copy=False)


def polyder(p: ArrayLike, m: int = 1) -> Matrix:
    return Matrix(np.polyder(_to_numpy(p), m), copy=False)


def polyint(p: ArrayLike, m: int = 1, k: Optional[ArrayLike] = None) -> Matrix:
    constants = None if k is None else _to_numpy(k)
    return Matrix(np.polyint(_to_numpy(p), m=m, k=constants), copy=False)


def roots_poly(p: ArrayLike) -> Matrix:
    return Matrix(np.roots(_to_numpy(p)), copy=False)


__all__ = [
    "AkimaSpline",
    "CubicSpline",
    "LinearSpline",
    "PCHIP",
    "QuadraticSpline",
    "RBFInterpolator",
    "interp1d",
    "interp2d",
    "griddata",
    "spline",
    "pchip",
    "akima",
    "barycentric",
    "krogh",
    "polyfit",
    "polyval",
    "polyder",
    "polyint",
    "roots_poly",
]
