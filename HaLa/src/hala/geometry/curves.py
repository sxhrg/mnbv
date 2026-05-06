"""
HaLa Computational Geometry - Parametric Curves and Surfaces

提供参数曲线与曲面的完整实现，包括:
- BezierCurve: Bezier曲线 (De Casteljau算法, 升阶, 分割, 曲率)
- BSplineCurve: B样条曲线 (Cox-de Boor递推, Boehm节点插入)
- NURBSCurve: NURBS曲线 (有理求值, 圆弧构造)
- HermiteCurve: Hermite三次曲线
- CatmullRomSpline: Catmull-Rom样条 (向心参数化)
- BezierSurface: Bezier张量积曲面
- 工具函数: 拟合, 插值, 偏移, 求交, 弧长参数化

All from scratch using only numpy.
"""

from typing import List, Optional, Tuple, Union
import numpy as np

from hala.geometry.primitives import Point2D, Point3D


# ===================================================================
# 辅助: 点与ndarray之间的转换
# ===================================================================

def _to_array(p) -> np.ndarray:
    """将 Point2D / Point3D / ndarray 统一转为 ndarray."""
    if isinstance(p, Point2D):
        return np.array([p.x, p.y], dtype=float)
    elif isinstance(p, Point3D):
        return np.array([p.x, p.y, p.z], dtype=float)
    else:
        return np.asarray(p, dtype=float)


def _from_array(a: np.ndarray, dim: int = 2):
    """将 ndarray 转回 Point2D 或 Point3D."""
    if dim == 2:
        return Point2D(float(a[0]), float(a[1]))
    else:
        return Point3D(float(a[0]), float(a[1]), float(a[2]))


# ===================================================================
# BezierCurve  (De Casteljau 算法)
# ===================================================================

class BezierCurve:
    """
    Bezier 曲线 -- 基于 De Casteljau 算法的完整实现.

    Parameters
    ----------
    control_points : list
        控制点列表, 可以是 Point2D / Point3D / ndarray.
    """

    def __init__(self, control_points):
        if len(control_points) < 2:
            raise ValueError("Bezier曲线至少需要2个控制点")
        self._pts = np.array([_to_array(p) for p in control_points], dtype=float)
        self._dim = self._pts.shape[1]

    def __repr__(self) -> str:
        return f"BezierCurve(degree={self.degree}, dim={self._dim})"

    @property
    def degree(self) -> int:
        """曲线阶数 (控制点数 - 1)."""
        return len(self._pts) - 1

    @property
    def control_points(self) -> np.ndarray:
        """返回控制点数组 (n+1, dim)."""
        return self._pts.copy()

    # -- De Casteljau 求值 --

    def _de_casteljau(self, t: float) -> np.ndarray:
        """De Casteljau 递推, 返回最终点."""
        pts = self._pts.copy()
        n = len(pts)
        for r in range(1, n):
            for i in range(n - r):
                pts[i] = (1.0 - t) * pts[i] + t * pts[i + 1]
        return pts[0]

    def _de_casteljau_full(self, t: float) -> list:
        """
        返回 De Casteljau 三角表的所有层, 用于曲线分割.

        Returns
        -------
        list of ndarray
            levels[r] 包含第 r 层的所有中间点.
        """
        pts = self._pts.copy()
        n = len(pts)
        levels = [pts.copy()]
        for r in range(1, n):
            new_pts = np.empty((n - r, self._dim), dtype=float)
            for i in range(n - r):
                new_pts[i] = (1.0 - t) * levels[-1][i] + t * levels[-1][i + 1]
            levels.append(new_pts.copy())
        return levels

    def evaluate(self, t: float) -> np.ndarray:
        """
        在参数 t 处求值 (De Casteljau 算法).

        Parameters
        ----------
        t : float
            参数值, 通常在 [0, 1] 范围内.

        Returns
        -------
        np.ndarray
            曲线上的点坐标.
        """
        return self._de_casteljau(t)

    def evaluate_array(self, ts: np.ndarray) -> np.ndarray:
        """对参数数组批量求值, 返回 (len(ts), dim) 数组."""
        return np.array([self.evaluate(t) for t in ts])

    # -- 导数 / 切向量 --

    def derivative(self, t: float) -> np.ndarray:
        """
        在参数 t 处的一阶导数 (切向量).

        利用 Bezier 导数公式: C'(t) = n * sum B_{i,n-1}(t) * (P_{i+1} - P_i)
        """
        n = self.degree
        if n == 0:
            return np.zeros(self._dim)
        dpts = np.array([n * (self._pts[i + 1] - self._pts[i]) for i in range(n)])
        deriv_curve = BezierCurve(dpts)
        return deriv_curve.evaluate(t)

    def second_derivative(self, t: float) -> np.ndarray:
        """在参数 t 处的二阶导数."""
        n = self.degree
        if n <= 1:
            return np.zeros(self._dim)
        dpts = np.array([n * (self._pts[i + 1] - self._pts[i]) for i in range(n)])
        ddpts = np.array([(n - 1) * (dpts[i + 1] - dpts[i]) for i in range(n - 1)])
        dd_curve = BezierCurve(ddpts)
        return dd_curve.evaluate(t)

    # -- 分割 --

    def split(self, t: float) -> Tuple['BezierCurve', 'BezierCurve']:
        """
        在参数 t 处将曲线分割为两段.

        使用 De Casteljau 三角表的左侧和右侧边界.

        Returns
        -------
        (BezierCurve, BezierCurve)
            分割后的左段和右段.
        """
        levels = self._de_casteljau_full(t)
        n = len(self._pts)
        left_pts = np.array([levels[r][0] for r in range(n)])
        right_pts = np.array([levels[n - 1 - r][-1] for r in range(n)])
        return BezierCurve(left_pts), BezierCurve(right_pts)

    # -- 升阶 --

    def elevate(self) -> 'BezierCurve':
        """
        阶数提升: 将 n 阶 Bezier 曲线提升为 n+1 阶.

        新控制点 Q_i = i/(n+1) * P_{i-1} + (1 - i/(n+1)) * P_i

        Returns
        -------
        BezierCurve
            升阶后的曲线 (阶数 +1, 形状不变).
        """
        n = self.degree
        new_n = n + 1
        new_pts = np.empty((new_n + 1, self._dim), dtype=float)
        new_pts[0] = self._pts[0]
        new_pts[new_n] = self._pts[n]
        for i in range(1, new_n):
            alpha = i / new_n
            new_pts[i] = alpha * self._pts[i - 1] + (1.0 - alpha) * self._pts[i]
        return BezierCurve(new_pts)

    # -- 弧长 --

    def length(self, n_samples: int = 100) -> float:
        """
        弧长近似 (通过离散化求和).

        Parameters
        ----------
        n_samples : int
            采样点数, 越大越精确.

        Returns
        -------
        float
            近似弧长.
        """
        ts = np.linspace(0.0, 1.0, n_samples)
        pts = self.evaluate_array(ts)
        diffs = np.diff(pts, axis=0)
        return float(np.sum(np.sqrt(np.sum(diffs ** 2, axis=1))))

    # -- 曲率 --

    def curvature(self, t: float) -> float:
        """
        在参数 t 处的曲率 kappa.

        对于2D: kappa = |x'y'' - y'x''| / (x'^2 + y'^2)^(3/2)
        对于3D: kappa = |C' x C''| / |C'|^3
        """
        d1 = self.derivative(t)
        d2 = self.second_derivative(t)
        if self._dim == 2:
            cross_val = d1[0] * d2[1] - d1[1] * d2[0]
            speed = np.sqrt(d1[0] ** 2 + d1[1] ** 2)
            if speed < 1e-15:
                return 0.0
            return float(abs(cross_val) / speed ** 3)
        else:
            cross_vec = np.cross(d1, d2)
            cross_norm = np.linalg.norm(cross_vec)
            speed = np.linalg.norm(d1)
            if speed < 1e-15:
                return 0.0
            return float(cross_norm / speed ** 3)

    # -- 离散化 --

    def to_polyline(self, n_points: int = 50) -> np.ndarray:
        """
        将曲线离散化为折线.

        Parameters
        ----------
        n_points : int
            输出点数.

        Returns
        -------
        np.ndarray
            形状 (n_points, dim) 的点数组.
        """
        ts = np.linspace(0.0, 1.0, n_points)
        return self.evaluate_array(ts)

    def bounding_box(self) -> Tuple[np.ndarray, np.ndarray]:
        """返回控制点的轴对齐包围盒 (min_corner, max_corner)."""
        return self._pts.min(axis=0), self._pts.max(axis=0)

# ===================================================================
# BSplineCurve  (Cox-de Boor 递推)
# ===================================================================

class BSplineCurve:
    """
    B样条曲线 -- 基于 Cox-de Boor 递推公式.

    Parameters
    ----------
    control_points : list
        控制点列表.
    degree : int
        曲线阶数 p.
    knots : list or None
        节点向量. 若为 None 则自动生成均匀 clamped 节点向量.
    """

    def __init__(self, control_points, degree: int, knots=None):
        self._pts = np.array([_to_array(p) for p in control_points], dtype=float)
        self._dim = self._pts.shape[1]
        self._n = len(self._pts)  # 控制点数
        self._p = degree

        if knots is None:
            # 均匀 clamped 节点向量
            m = self._n + self._p + 1
            self._knots = np.zeros(m, dtype=float)
            for i in range(m):
                if i <= self._p:
                    self._knots[i] = 0.0
                elif i >= m - self._p - 1:
                    self._knots[i] = 1.0
                else:
                    self._knots[i] = (i - self._p) / (self._n - self._p)
        else:
            self._knots = np.asarray(knots, dtype=float)

        # 验证: m = n + p + 1
        expected_m = self._n + self._p + 1
        if len(self._knots) != expected_m:
            raise ValueError(
                f"节点向量长度应为 {expected_m} (n+p+1), 实际为 {len(self._knots)}"
            )

    def __repr__(self) -> str:
        return f"BSplineCurve(n={self._n}, degree={self._p}, dim={self._dim})"

    @property
    def degree(self) -> int:
        return self._p

    @property
    def knots(self) -> np.ndarray:
        return self._knots.copy()

    @property
    def control_points(self) -> np.ndarray:
        return self._pts.copy()

    # -- Cox-de Boor 基函数 --

    def _basis(self, i: int, p: int, t: float) -> float:
        """
        Cox-de Boor 递推计算第 i 个 p 阶基函数在 t 处的值.

        N_{i,0}(t) = 1 if knots[i] <= t < knots[i+1], else 0
        N_{i,p}(t) = f1 * N_{i,p-1}(t) + f2 * N_{i+1,p-1}(t)
        """
        U = self._knots
        if p == 0:
            if i == self._n + self._p - 1 and np.isclose(t, U[-1]):
                return 1.0
            return 1.0 if U[i] <= t < U[i + 1] else 0.0

        left = U[i + p] - U[i]
        right = U[i + p + 1] - U[i + 1]

        c1 = 0.0
        if abs(left) > 1e-15:
            c1 = (t - U[i]) / left * self._basis(i, p - 1, t)

        c2 = 0.0
        if abs(right) > 1e-15:
            c2 = (U[i + p + 1] - t) / right * self._basis(i + 1, p - 1, t)

        return c1 + c2

    def _basis_funs(self, span: int, t: float) -> np.ndarray:
        """
        高效计算所有非零基函数值 (自底向上, 避免递归).

        Parameters
        ----------
        span : int
            t 所在的节点区间索引.
        t : float
            参数值.

        Returns
        -------
        np.ndarray
            长度 p+1 的数组, N[span-p]..N[span] 的值.
        """
        U = self._knots
        p = self._p
        N = np.zeros(p + 1)
        N[0] = 1.0
        left = np.zeros(p + 1)
        right = np.zeros(p + 1)

        for j in range(1, p + 1):
            left[j] = t - U[span + 1 - j]
            right[j] = U[span + j] - t
            saved = 0.0
            for r in range(j):
                denom = right[r + 1] + left[j - r]
                if abs(denom) < 1e-15:
                    temp = 0.0
                else:
                    temp = N[r] / denom
                N[r] = saved + right[r + 1] * temp
                saved = left[j - r] * temp
            N[j] = saved
        return N

    def _find_span(self, t: float) -> int:
        """找到参数 t 所在的节点区间索引."""
        U = self._knots
        n = self._n - 1
        p = self._p

        if t >= U[n + 1]:
            return n
        if t <= U[p]:
            return p

        # 二分查找
        lo, hi = p, n + 1
        mid = (lo + hi) // 2
        while t < U[mid] or t >= U[mid + 1]:
            if t < U[mid]:
                hi = mid
            else:
                lo = mid
            mid = (lo + hi) // 2
        return mid

    # -- 求值 --

    def evaluate(self, t: float) -> np.ndarray:
        """
        在参数 t 处求值.

        Parameters
        ----------
        t : float
            参数值.

        Returns
        -------
        np.ndarray
            曲线上的点.
        """
        span = self._find_span(t)
        N = self._basis_funs(span, t)
        p = self._p
        result = np.zeros(self._dim)
        for i in range(p + 1):
            idx = span - p + i
            if 0 <= idx < self._n:
                result += N[i] * self._pts[idx]
        return result

    def evaluate_array(self, ts: np.ndarray) -> np.ndarray:
        """对参数数组批量求值."""
        return np.array([self.evaluate(t) for t in ts])

    # -- 导数 --

    def derivative(self, t: float) -> np.ndarray:
        """
        在参数 t 处的一阶导数.

        使用 B样条导数公式: 降阶 + 新控制点.
        """
        p = self._p
        if p == 0:
            return np.zeros(self._dim)

        U = self._knots
        n_new = self._n - 1
        q_pts = np.empty((n_new, self._dim), dtype=float)
        for i in range(n_new):
            denom = U[i + p + 1] - U[i + 1]
            if abs(denom) < 1e-15:
                q_pts[i] = np.zeros(self._dim)
            else:
                q_pts[i] = p / denom * (self._pts[i + 1] - self._pts[i])

        new_knots = U[1:-1].copy()
        deriv_curve = BSplineCurve(q_pts, p - 1, new_knots)
        return deriv_curve.evaluate(t)

    # -- Boehm 节点插入 --

    def insert_knot(self, t: float) -> 'BSplineCurve':
        """
        Boehm 节点插入算法: 在参数 t 处插入一个节点.

        不改变曲线形状, 但增加一个控制点和一个节点.

        Parameters
        ----------
        t : float
            要插入的节点值.

        Returns
        -------
        BSplineCurve
            插入节点后的新曲线.
        """
        U = self._knots
        P = self._pts
        p = self._p
        n = self._n

        k = self._find_span(t)

        # 新节点向量
        new_U = np.empty(len(U) + 1, dtype=float)
        new_U[:k + 1] = U[:k + 1]
        new_U[k + 1] = t
        new_U[k + 2:] = U[k + 1:]

        # 新控制点
        new_P = np.empty((n + 1, self._dim), dtype=float)
        for i in range(n + 1):
            if i <= k - p:
                new_P[i] = P[i]
            elif i >= k + 1:
                new_P[i] = P[i - 1]
            else:
                denom = U[i + p] - U[i]
                if abs(denom) < 1e-15:
                    alpha = 0.0
                else:
                    alpha = (t - U[i]) / denom
                new_P[i] = (1.0 - alpha) * P[i - 1] + alpha * P[i]

        return BSplineCurve(new_P, p, new_U)

    # -- 分解为 Bezier 段 --

    def to_bezier_segments(self) -> List[BezierCurve]:
        """
        将 B样条曲线分解为多段 Bezier 曲线.

        通过反复节点插入使每个内部节点的重复度达到 p.

        Returns
        -------
        list[BezierCurve]
            Bezier 曲线段列表.
        """
        U = self._knots
        p = self._p

        unique_knots = []
        multiplicities = []
        i = p + 1
        while i < len(U) - p - 1:
            u = U[i]
            mult = 0
            while i < len(U) - p - 1 and np.isclose(U[i], u):
                mult += 1
                i += 1
            unique_knots.append(u)
            multiplicities.append(mult)

        curve = BSplineCurve(self._pts.copy(), p, U.copy())
        for uk, mk in zip(unique_knots, multiplicities):
            for _ in range(p - mk):
                curve = curve.insert_knot(uk)

        pts = curve.control_points
        segments = []
        n_segs = (len(pts) - 1) // p
        for s in range(n_segs):
            seg_pts = pts[s * p: s * p + p + 1]
            if len(seg_pts) == p + 1:
                segments.append(BezierCurve(seg_pts))
        return segments

    # -- 弧长 / 曲率 --

    def length(self, n_samples: int = 100) -> float:
        """弧长近似."""
        t_min = self._knots[self._p]
        t_max = self._knots[self._n]
        ts = np.linspace(t_min, t_max, n_samples)
        pts = self.evaluate_array(ts)
        diffs = np.diff(pts, axis=0)
        return float(np.sum(np.sqrt(np.sum(diffs ** 2, axis=1))))

    def curvature(self, t: float) -> float:
        """在参数 t 处的曲率."""
        d1 = self.derivative(t)
        p = self._p
        if p <= 1:
            return 0.0
        U = self._knots
        n_new = self._n - 1
        q_pts = np.empty((n_new, self._dim), dtype=float)
        for i in range(n_new):
            denom = U[i + p + 1] - U[i + 1]
            if abs(denom) < 1e-15:
                q_pts[i] = np.zeros(self._dim)
            else:
                q_pts[i] = p / denom * (self._pts[i + 1] - self._pts[i])
        new_knots = U[1:-1].copy()
        deriv1 = BSplineCurve(q_pts, p - 1, new_knots)
        d2 = deriv1.derivative(t)

        if self._dim == 2:
            cross_val = d1[0] * d2[1] - d1[1] * d2[0]
            speed = np.sqrt(d1[0] ** 2 + d1[1] ** 2)
            if speed < 1e-15:
                return 0.0
            return float(abs(cross_val) / speed ** 3)
        else:
            cross_vec = np.cross(d1, d2)
            cross_norm = np.linalg.norm(cross_vec)
            speed = np.linalg.norm(d1)
            if speed < 1e-15:
                return 0.0
            return float(cross_norm / speed ** 3)

    def to_polyline(self, n_points: int = 50) -> np.ndarray:
        """将曲线离散化为折线."""
        t_min = self._knots[self._p]
        t_max = self._knots[self._n]
        ts = np.linspace(t_min, t_max, n_points)
        return self.evaluate_array(ts)

# ===================================================================
# NURBSCurve  (有理B样条)
# ===================================================================

class NURBSCurve:
    """
    NURBS (Non-Uniform Rational B-Spline) 曲线.

    在 B样条基础上引入权重, 实现有理求值, 可精确表示圆锥曲线.

    Parameters
    ----------
    control_points : list
        控制点列表.
    weights : list[float]
        每个控制点的权重.
    degree : int
        曲线阶数.
    knots : list or None
        节点向量.
    """

    def __init__(self, control_points, weights, degree: int, knots=None):
        self._pts = np.array([_to_array(p) for p in control_points], dtype=float)
        self._dim = self._pts.shape[1]
        self._weights = np.asarray(weights, dtype=float)
        self._n = len(self._pts)
        self._p = degree

        if len(self._weights) != self._n:
            raise ValueError("权重数量必须与控制点数量一致")

        # 构造齐次坐标控制点: (w*x, w*y, [w*z,] w)
        self._pw = np.empty((self._n, self._dim + 1), dtype=float)
        for i in range(self._n):
            self._pw[i, :self._dim] = self._pts[i] * self._weights[i]
            self._pw[i, self._dim] = self._weights[i]

        # 内部使用 BSplineCurve 处理齐次坐标
        self._bspline = BSplineCurve(self._pw, degree, knots)
        self._knots = self._bspline._knots

    def __repr__(self) -> str:
        return f"NURBSCurve(n={self._n}, degree={self._p}, dim={self._dim})"

    @property
    def degree(self) -> int:
        return self._p

    @property
    def knots(self) -> np.ndarray:
        return self._knots.copy()

    @property
    def control_points(self) -> np.ndarray:
        return self._pts.copy()

    @property
    def weights(self) -> np.ndarray:
        return self._weights.copy()

    def evaluate(self, t: float) -> np.ndarray:
        """
        在参数 t 处有理求值.

        先在齐次空间求值, 再除以权重分量得到欧氏坐标.
        """
        pw = self._bspline.evaluate(t)
        w = pw[self._dim]
        if abs(w) < 1e-15:
            return pw[:self._dim]
        return pw[:self._dim] / w

    def evaluate_array(self, ts: np.ndarray) -> np.ndarray:
        """对参数数组批量求值."""
        return np.array([self.evaluate(t) for t in ts])

    def derivative(self, t: float) -> np.ndarray:
        """
        在参数 t 处的一阶导数.

        使用有理导数公式: C'(t) = (A'(t) - w'(t)*C(t)) / w(t)
        其中 A(t) 是齐次坐标的前 dim 个分量.
        """
        pw = self._bspline.evaluate(t)
        dpw = self._bspline.derivative(t)
        w = pw[self._dim]
        dw = dpw[self._dim]
        if abs(w) < 1e-15:
            return dpw[:self._dim]
        c = pw[:self._dim] / w
        return (dpw[:self._dim] - dw * c) / w

    @classmethod
    def circle_arc(cls, center, radius: float,
                   start_angle: float, end_angle: float) -> 'NURBSCurve':
        """
        构造圆弧的 NURBS 表示.

        使用二次有理 Bezier 段拼接, 每段最多覆盖 90 度.

        Parameters
        ----------
        center : Point2D or array-like
            圆心.
        radius : float
            半径.
        start_angle : float
            起始角度 (弧度).
        end_angle : float
            终止角度 (弧度).

        Returns
        -------
        NURBSCurve
            精确表示圆弧的 NURBS 曲线.
        """
        c = _to_array(center)
        # 将角度范围分成不超过 90 度的段
        sweep = end_angle - start_angle
        if sweep < 0:
            sweep += 2.0 * np.pi
        n_arcs = max(1, int(np.ceil(abs(sweep) / (np.pi / 2.0))))
        d_angle = sweep / n_arcs

        all_pts = []
        all_weights = []

        for k in range(n_arcs):
            a0 = start_angle + k * d_angle
            a1 = a0 + d_angle
            amid = (a0 + a1) / 2.0
            w_mid = np.cos(d_angle / 2.0)

            p0 = c + radius * np.array([np.cos(a0), np.sin(a0)])
            p2 = c + radius * np.array([np.cos(a1), np.sin(a1)])
            # 中间控制点: 两端切线的交点
            p1 = c + (radius / w_mid) * np.array([np.cos(amid), np.sin(amid)])

            if k == 0:
                all_pts.append(p0)
                all_weights.append(1.0)
            all_pts.append(p1)
            all_weights.append(w_mid)
            all_pts.append(p2)
            all_weights.append(1.0)

        # 构造节点向量 (clamped, 每段对应一个二次 Bezier)
        n_cp = len(all_pts)
        degree = 2
        n_knots = n_cp + degree + 1
        knots = np.zeros(n_knots, dtype=float)
        # 内部节点
        for i in range(n_arcs - 1):
            val = (i + 1) / n_arcs
            idx = degree + 1 + i * 2
            knots[idx] = val
            knots[idx + 1] = val
        # 末端 clamped
        knots[-degree - 1:] = 1.0

        return cls(all_pts, all_weights, degree, knots)

    def to_polyline(self, n_points: int = 50) -> np.ndarray:
        """将曲线离散化为折线."""
        t_min = self._knots[self._p]
        t_max = self._knots[self._n]
        ts = np.linspace(t_min, t_max, n_points)
        return self.evaluate_array(ts)

# ===================================================================
# HermiteCurve  (三次 Hermite 插值)
# ===================================================================

class HermiteCurve:
    """
    三次 Hermite 曲线 -- 由两个端点及其切向量定义.

    使用 Hermite 基函数:
        h00(t) = 2t^3 - 3t^2 + 1
        h10(t) = t^3 - 2t^2 + t
        h01(t) = -2t^3 + 3t^2
        h11(t) = t^3 - t^2

    Parameters
    ----------
    p0 : Point2D / Point3D / ndarray
        起点.
    p1 : Point2D / Point3D / ndarray
        终点.
    t0 : Point2D / Point3D / ndarray
        起点处的切向量.
    t1 : Point2D / Point3D / ndarray
        终点处的切向量.
    """

    def __init__(self, p0, p1, t0, t1):
        self._p0 = _to_array(p0)
        self._p1 = _to_array(p1)
        self._t0 = _to_array(t0)
        self._t1 = _to_array(t1)
        self._dim = len(self._p0)

    def __repr__(self) -> str:
        return f"HermiteCurve(dim={self._dim})"

    def evaluate(self, t: float) -> np.ndarray:
        """
        在参数 t 处求值 (t in [0, 1]).

        使用三次 Hermite 基函数进行插值.
        """
        t2 = t * t
        t3 = t2 * t
        h00 = 2.0 * t3 - 3.0 * t2 + 1.0
        h10 = t3 - 2.0 * t2 + t
        h01 = -2.0 * t3 + 3.0 * t2
        h11 = t3 - t2
        return h00 * self._p0 + h10 * self._t0 + h01 * self._p1 + h11 * self._t1

    def evaluate_array(self, ts: np.ndarray) -> np.ndarray:
        """对参数数组批量求值."""
        return np.array([self.evaluate(t) for t in ts])

    def derivative(self, t: float) -> np.ndarray:
        """
        在参数 t 处的一阶导数.

        对 Hermite 基函数求导:
        h00' = 6t^2 - 6t,  h10' = 3t^2 - 4t + 1
        h01' = -6t^2 + 6t, h11' = 3t^2 - 2t
        """
        t2 = t * t
        dh00 = 6.0 * t2 - 6.0 * t
        dh10 = 3.0 * t2 - 4.0 * t + 1.0
        dh01 = -6.0 * t2 + 6.0 * t
        dh11 = 3.0 * t2 - 2.0 * t
        return dh00 * self._p0 + dh10 * self._t0 + dh01 * self._p1 + dh11 * self._t1

    def to_bezier(self) -> BezierCurve:
        """
        转换为等价的三次 Bezier 曲线.

        Hermite -> Bezier 控制点映射:
        B0 = P0, B1 = P0 + T0/3, B2 = P1 - T1/3, B3 = P1
        """
        b0 = self._p0
        b1 = self._p0 + self._t0 / 3.0
        b2 = self._p1 - self._t1 / 3.0
        b3 = self._p1
        return BezierCurve([b0, b1, b2, b3])

    def to_polyline(self, n_points: int = 50) -> np.ndarray:
        """将曲线离散化为折线."""
        ts = np.linspace(0.0, 1.0, n_points)
        return self.evaluate_array(ts)


# ===================================================================
# CatmullRomSpline  (向心参数化)
# ===================================================================

class CatmullRomSpline:
    """
    Catmull-Rom 样条 -- 过所有控制点的 C1 连续插值曲线.

    支持均匀 (alpha=0), 向心 (alpha=0.5), 弦长 (alpha=1) 参数化.

    Parameters
    ----------
    points : list
        插值点列表 (至少4个点).
    alpha : float
        参数化指数. 0=均匀, 0.5=向心(默认), 1=弦长.
    """

    def __init__(self, points, alpha: float = 0.5):
        if len(points) < 4:
            raise ValueError("Catmull-Rom样条至少需要4个点")
        self._pts = np.array([_to_array(p) for p in points], dtype=float)
        self._dim = self._pts.shape[1]
        self._alpha = alpha
        self._n = len(self._pts)

        # 计算节点参数 (向心参数化)
        self._t_knots = np.zeros(self._n, dtype=float)
        for i in range(1, self._n):
            d = np.linalg.norm(self._pts[i] - self._pts[i - 1])
            self._t_knots[i] = self._t_knots[i - 1] + d ** alpha

    def __repr__(self) -> str:
        return f"CatmullRomSpline(n={self._n}, alpha={self._alpha})"

    @property
    def n_segments(self) -> int:
        """可用的曲线段数 (n-3)."""
        return self._n - 3

    def _evaluate_segment(self, seg: int, t: float) -> np.ndarray:
        """
        对第 seg 段 (0-indexed) 在局部参数 t in [0,1] 处求值.

        使用四个控制点 P[seg], P[seg+1], P[seg+2], P[seg+3].
        """
        i = seg
        p0, p1, p2, p3 = self._pts[i], self._pts[i+1], self._pts[i+2], self._pts[i+3]
        t0, t1, t2, t3 = (self._t_knots[i], self._t_knots[i+1],
                           self._t_knots[i+2], self._t_knots[i+3])

        # 将局部 t 映射到 [t1, t2]
        tt = t1 + t * (t2 - t1)

        # Barry-Goldman 算法
        def _safe_div(a, b):
            return a / b if abs(b) > 1e-15 else a

        a1 = _safe_div(t1 - tt, t1 - t0) * p0 + _safe_div(tt - t0, t1 - t0) * p1
        a2 = _safe_div(t2 - tt, t2 - t1) * p1 + _safe_div(tt - t1, t2 - t1) * p2
        a3 = _safe_div(t3 - tt, t3 - t2) * p2 + _safe_div(tt - t2, t3 - t2) * p3

        b1 = _safe_div(t2 - tt, t2 - t0) * a1 + _safe_div(tt - t0, t2 - t0) * a2
        b2 = _safe_div(t3 - tt, t3 - t1) * a2 + _safe_div(tt - t1, t3 - t1) * a3

        c = _safe_div(t2 - tt, t2 - t1) * b1 + _safe_div(tt - t1, t2 - t1) * b2
        return c

    def evaluate(self, t: float) -> np.ndarray:
        """
        在全局参数 t 处求值.

        t in [0, n_segments], 整数部分选择段, 小数部分为段内参数.
        """
        n_seg = self.n_segments
        if n_seg <= 0:
            return self._pts[0]

        t = np.clip(t, 0.0, float(n_seg) - 1e-10)
        seg = int(t)
        seg = min(seg, n_seg - 1)
        local_t = t - seg
        return self._evaluate_segment(seg, local_t)

    def evaluate_array(self, ts: np.ndarray) -> np.ndarray:
        """对参数数组批量求值."""
        return np.array([self.evaluate(t) for t in ts])

    def to_polyline(self, n_points: int = 50) -> np.ndarray:
        """
        将整条样条离散化为折线.

        Parameters
        ----------
        n_points : int
            总输出点数.

        Returns
        -------
        np.ndarray
            形状 (n_points, dim) 的点数组.
        """
        n_seg = self.n_segments
        if n_seg <= 0:
            return self._pts[:1]
        ts = np.linspace(0.0, float(n_seg) - 1e-10, n_points)
        return self.evaluate_array(ts)


# ===================================================================
# BezierSurface  (张量积 Bezier 曲面)
# ===================================================================

class BezierSurface:
    """
    Bezier 张量积曲面.

    由 (m+1) x (n+1) 的控制点网格定义, 在 (u, v) 参数域上求值.

    Parameters
    ----------
    control_net : array-like
        形状 (m+1, n+1, 3) 的控制点网格.
    """

    def __init__(self, control_net):
        if isinstance(control_net, np.ndarray):
            self._net = control_net.astype(float)
        else:
            rows = []
            for row in control_net:
                rows.append([_to_array(p) for p in row])
            self._net = np.array(rows, dtype=float)
        self._m = self._net.shape[0] - 1  # u 方向阶数
        self._n = self._net.shape[1] - 1  # v 方向阶数
        self._dim = self._net.shape[2]

    def __repr__(self) -> str:
        return f"BezierSurface(m={self._m}, n={self._n}, dim={self._dim})"

    @property
    def degree_u(self) -> int:
        return self._m

    @property
    def degree_v(self) -> int:
        return self._n

    def evaluate(self, u: float, v: float) -> np.ndarray:
        """
        在参数 (u, v) 处求值 (张量积 De Casteljau).

        先沿 u 方向对每列做 De Casteljau, 再沿 v 方向做一次.
        """
        # 沿 u 方向: 对每个 v-index 列做 De Casteljau
        temp = np.empty((self._n + 1, self._dim), dtype=float)
        for j in range(self._n + 1):
            col = self._net[:, j, :].copy()  # (m+1, dim)
            for r in range(1, self._m + 1):
                for i in range(self._m + 1 - r):
                    col[i] = (1.0 - u) * col[i] + u * col[i + 1]
            temp[j] = col[0]

        # 沿 v 方向
        for r in range(1, self._n + 1):
            for j in range(self._n + 1 - r):
                temp[j] = (1.0 - v) * temp[j] + v * temp[j + 1]
        return temp[0]

    def normal(self, u: float, v: float) -> np.ndarray:
        """
        在参数 (u, v) 处的法向量.

        通过偏导数的叉积计算: n = dS/du x dS/dv
        """
        eps = 1e-6
        # 偏导数 dS/du
        if u + eps <= 1.0:
            du = (self.evaluate(u + eps, v) - self.evaluate(u, v)) / eps
        else:
            du = (self.evaluate(u, v) - self.evaluate(u - eps, v)) / eps
        # 偏导数 dS/dv
        if v + eps <= 1.0:
            dv = (self.evaluate(u, v + eps) - self.evaluate(u, v)) / eps
        else:
            dv = (self.evaluate(u, v) - self.evaluate(u, v - eps)) / eps

        if self._dim == 3:
            n = np.cross(du, dv)
            norm = np.linalg.norm(n)
            if norm < 1e-15:
                return np.array([0.0, 0.0, 1.0])
            return n / norm
        else:
            # 2D 情况: 返回垂直于切线的方向
            return np.array([-du[1], du[0]]) / max(np.linalg.norm(du), 1e-15)

    def to_mesh(self, nu: int = 20, nv: int = 20) -> Tuple[np.ndarray, np.ndarray]:
        """
        将曲面离散化为三角网格.

        Parameters
        ----------
        nu : int
            u 方向采样数.
        nv : int
            v 方向采样数.

        Returns
        -------
        (vertices, triangles)
            vertices: (nu*nv, dim) 顶点数组
            triangles: (N, 3) 三角形索引数组
        """
        us = np.linspace(0.0, 1.0, nu)
        vs = np.linspace(0.0, 1.0, nv)

        vertices = np.empty((nu * nv, self._dim), dtype=float)
        for i, u in enumerate(us):
            for j, v in enumerate(vs):
                vertices[i * nv + j] = self.evaluate(u, v)

        # 构造三角形索引
        triangles = []
        for i in range(nu - 1):
            for j in range(nv - 1):
                idx00 = i * nv + j
                idx10 = (i + 1) * nv + j
                idx01 = i * nv + (j + 1)
                idx11 = (i + 1) * nv + (j + 1)
                triangles.append([idx00, idx10, idx01])
                triangles.append([idx10, idx11, idx01])

        return vertices, np.array(triangles, dtype=int)

# ===================================================================
# 工具函数: 拟合, 插值, 偏移, 求交, 弧长参数化
# ===================================================================

def bezier_fit(points, degree: int = 3) -> BezierCurve:
    """
    最小二乘 Bezier 曲线拟合.

    给定一组数据点, 求最佳逼近的指定阶数 Bezier 曲线.

    Parameters
    ----------
    points : list or ndarray
        待拟合的数据点.
    degree : int
        Bezier 曲线阶数 (默认 3).

    Returns
    -------
    BezierCurve
        拟合得到的 Bezier 曲线.
    """
    pts = np.array([_to_array(p) for p in points], dtype=float)
    n_pts = len(pts)
    dim = pts.shape[1]
    n_cp = degree + 1

    # 弦长参数化
    dists = np.zeros(n_pts)
    for i in range(1, n_pts):
        dists[i] = dists[i - 1] + np.linalg.norm(pts[i] - pts[i - 1])
    total = dists[-1]
    if total < 1e-15:
        ts = np.linspace(0.0, 1.0, n_pts)
    else:
        ts = dists / total

    # 构造 Bernstein 基函数矩阵
    from math import comb
    B = np.zeros((n_pts, n_cp))
    for k in range(n_pts):
        t = ts[k]
        for i in range(n_cp):
            B[k, i] = comb(degree, i) * (t ** i) * ((1.0 - t) ** (degree - i))

    # 固定首尾控制点
    # 调整右端: 减去首尾贡献
    rhs = pts.copy()
    rhs -= np.outer(B[:, 0], pts[0])
    rhs -= np.outer(B[:, -1], pts[-1])

    if n_cp <= 2:
        return BezierCurve([pts[0], pts[-1]])

    # 求解内部控制点
    B_inner = B[:, 1:-1]
    # 最小二乘: (B^T B) C = B^T rhs
    BtB = B_inner.T @ B_inner
    Btr = B_inner.T @ rhs

    # 添加正则化以避免奇异
    reg = 1e-10 * np.eye(BtB.shape[0])
    inner_pts = np.linalg.solve(BtB + reg, Btr)

    # 组装所有控制点
    cp = np.empty((n_cp, dim), dtype=float)
    cp[0] = pts[0]
    cp[-1] = pts[-1]
    cp[1:-1] = inner_pts

    return BezierCurve(cp)


def interpolate_curve(points, method: str = 'cubic') -> Union[HermiteCurve, BezierCurve, CatmullRomSpline]:
    """
    通过给定点集构造插值曲线.

    Parameters
    ----------
    points : list
        插值点列表.
    method : str
        插值方法:
        - 'cubic': 三次 Bezier 拟合 (默认)
        - 'hermite': Hermite 插值 (仅两个点)
        - 'catmull_rom': Catmull-Rom 样条

    Returns
    -------
    BezierCurve or HermiteCurve or CatmullRomSpline
        插值曲线.
    """
    pts = [_to_array(p) for p in points]
    n = len(pts)

    if method == 'hermite':
        if n < 2:
            raise ValueError("Hermite插值至少需要2个点")
        p0, p1 = pts[0], pts[1]
        # 自动估计切向量
        tangent = p1 - p0
        return HermiteCurve(p0, p1, tangent, tangent)

    elif method == 'catmull_rom':
        if n < 4:
            # 不够4个点时, 在首尾各添加一个虚拟点
            extended = []
            extended.append(2.0 * pts[0] - pts[1])
            extended.extend(pts)
            extended.append(2.0 * pts[-1] - pts[-2])
            return CatmullRomSpline(extended)
        return CatmullRomSpline(pts)

    else:  # cubic
        return bezier_fit(pts, degree=min(3, n - 1))


def offset_curve(curve, distance: float, n_samples: int = 100) -> np.ndarray:
    """
    曲线偏移近似.

    沿法线方向偏移指定距离, 返回离散化的偏移曲线点.
    仅支持 2D 曲线.

    Parameters
    ----------
    curve : BezierCurve or BSplineCurve or NURBSCurve or HermiteCurve
        原始曲线 (必须是 2D).
    distance : float
        偏移距离 (正值向左偏移, 负值向右).
    n_samples : int
        采样点数.

    Returns
    -------
    np.ndarray
        偏移曲线的离散点, 形状 (n_samples, 2).
    """
    ts = np.linspace(0.0, 1.0, n_samples)
    offset_pts = np.empty((n_samples, 2), dtype=float)

    for k, t in enumerate(ts):
        pt = curve.evaluate(t)
        d = curve.derivative(t)
        speed = np.sqrt(d[0] ** 2 + d[1] ** 2)
        if speed < 1e-15:
            offset_pts[k] = pt[:2]
            continue
        # 法线方向 (左手法则: 逆时针旋转90度)
        nx = -d[1] / speed
        ny = d[0] / speed
        offset_pts[k, 0] = pt[0] + distance * nx
        offset_pts[k, 1] = pt[1] + distance * ny

    return offset_pts


def curve_intersection(curve1, curve2, tol: float = 1e-6,
                       max_depth: int = 30) -> List[Tuple[float, float]]:
    """
    曲线求交 -- 基于递归细分法.

    通过包围盒检测和递归细分找到两条曲线的交点.

    Parameters
    ----------
    curve1 : BezierCurve
        第一条曲线.
    curve2 : BezierCurve
        第二条曲线.
    tol : float
        收敛容差.
    max_depth : int
        最大递归深度.

    Returns
    -------
    list of (t1, t2)
        交点对应的参数值对.
    """
    results = []

    def _bbox_overlap(bb1_min, bb1_max, bb2_min, bb2_max) -> bool:
        """检测两个包围盒是否重叠."""
        for d in range(len(bb1_min)):
            if bb1_max[d] < bb2_min[d] - tol or bb2_max[d] < bb1_min[d] - tol:
                return False
        return True

    def _bbox_size(bb_min, bb_max) -> float:
        return float(np.max(bb_max - bb_min))

    def _subdivide(c1, t1_lo, t1_hi, c2, t2_lo, t2_hi, depth):
        bb1_min, bb1_max = c1.bounding_box()
        bb2_min, bb2_max = c2.bounding_box()

        if not _bbox_overlap(bb1_min, bb1_max, bb2_min, bb2_max):
            return

        size1 = _bbox_size(bb1_min, bb1_max)
        size2 = _bbox_size(bb2_min, bb2_max)

        if size1 < tol and size2 < tol:
            t1_mid = (t1_lo + t1_hi) / 2.0
            t2_mid = (t2_lo + t2_hi) / 2.0
            # 检查是否与已有交点重复
            for rt1, rt2 in results:
                if abs(rt1 - t1_mid) < tol * 10 and abs(rt2 - t2_mid) < tol * 10:
                    return
            results.append((t1_mid, t2_mid))
            return

        if depth >= max_depth:
            t1_mid = (t1_lo + t1_hi) / 2.0
            t2_mid = (t2_lo + t2_hi) / 2.0
            results.append((t1_mid, t2_mid))
            return

        # 分割较大的曲线
        if size1 >= size2:
            c1a, c1b = c1.split(0.5)
            t1_mid = (t1_lo + t1_hi) / 2.0
            _subdivide(c1a, t1_lo, t1_mid, c2, t2_lo, t2_hi, depth + 1)
            _subdivide(c1b, t1_mid, t1_hi, c2, t2_lo, t2_hi, depth + 1)
        else:
            c2a, c2b = c2.split(0.5)
            t2_mid = (t2_lo + t2_hi) / 2.0
            _subdivide(c1, t1_lo, t1_hi, c2a, t2_lo, t2_mid, depth + 1)
            _subdivide(c1, t1_lo, t1_hi, c2b, t2_mid, t2_hi, depth + 1)

    _subdivide(curve1, 0.0, 1.0, curve2, 0.0, 1.0, 0)
    return results


def arc_length_parameterize(curve, n_samples: int = 200) -> callable:
    """
    弧长重参数化.

    构造一个映射函数 s -> t, 使得 s 为弧长参数 (归一化到 [0, 1]).
    内部通过预计算弧长表 + 线性插值实现.

    Parameters
    ----------
    curve : BezierCurve or BSplineCurve or HermiteCurve
        原始曲线.
    n_samples : int
        预计算采样数.

    Returns
    -------
    callable
        映射函数 f(s) -> t, 其中 s in [0, 1] 为归一化弧长.
    """
    ts = np.linspace(0.0, 1.0, n_samples)
    pts = np.array([curve.evaluate(t) for t in ts])

    # 累积弧长
    arc = np.zeros(n_samples)
    for i in range(1, n_samples):
        arc[i] = arc[i - 1] + np.linalg.norm(pts[i] - pts[i - 1])

    total_length = arc[-1]
    if total_length < 1e-15:
        def _identity(s):
            return float(s)
        return _identity

    # 归一化弧长
    arc_norm = arc / total_length

    def _arc_to_param(s: float) -> float:
        """将归一化弧长 s 映射回原始参数 t."""
        s = np.clip(s, 0.0, 1.0)
        # 二分查找 + 线性插值
        idx = np.searchsorted(arc_norm, s)
        if idx == 0:
            return 0.0
        if idx >= n_samples:
            return 1.0
        # 线性插值
        s0, s1 = arc_norm[idx - 1], arc_norm[idx]
        t0, t1 = ts[idx - 1], ts[idx]
        if abs(s1 - s0) < 1e-15:
            return float(t0)
        alpha = (s - s0) / (s1 - s0)
        return float(t0 + alpha * (t1 - t0))

    return _arc_to_param


# ===================================================================
# 模块导出
# ===================================================================

__all__ = [
    "BezierCurve",
    "BSplineCurve",
    "NURBSCurve",
    "HermiteCurve",
    "CatmullRomSpline",
    "BezierSurface",
    "bezier_fit",
    "interpolate_curve",
    "offset_curve",
    "curve_intersection",
    "arc_length_parameterize",
]