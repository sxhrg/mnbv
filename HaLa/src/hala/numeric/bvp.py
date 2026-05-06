"""
HaLa 边值问题 (BVP) 求解模块

提供常微分方程边值问题的数值求解，支持打靶法、有限差分法和配置法。

标准形式: y' = f(x, y),  a <= x <= b
边界条件: bc(y(a), y(b)) = 0
"""

from typing import Union, Callable, Tuple, Optional, List, Any
import numpy as np
from hala.numeric.matrix import Matrix, ArrayLike


class BVPResult:
    """BVP 求解结果"""

    def __init__(self, x, y, success=True, message="", n_iter=0):
        self.x = np.asarray(x)
        self.y = np.asarray(y)
        self.success = success
        self.message = message
        self.n_iter = n_iter

    def __repr__(self):
        status = "成功" if self.success else "失败"
        return f"BVPResult({status}, n_points={len(self.x)}, iter={self.n_iter})"

    def __call__(self, x_eval):
        """在给定点插值求解"""
        x_eval = np.asarray(x_eval)
        result = np.zeros((self.y.shape[0], len(x_eval)) if x_eval.ndim > 0
                          else (self.y.shape[0],))
        for i in range(self.y.shape[0]):
            result[i] = np.interp(x_eval, self.x, self.y[i])
        return result


def solve_bvp(
    fun: Callable,
    bc: Callable,
    x: ArrayLike,
    y: ArrayLike,
    tol: float = 1e-6,
    max_nodes: int = 1000,
    method: str = "collocation",
) -> BVPResult:
    """
    求解常微分方程边值问题

    Args:
        fun: ODE 右端函数 f(x, y)，y 为向量
        bc: 边界条件函数 bc(ya, yb) -> residual
        x: 初始网格点
        y: 初始猜测，形状 (n, len(x))
        tol: 误差容限
        max_nodes: 最大网格节点数
        method: 'collocation' (配置法), 'shooting' (打靶法),
                'finite_difference' (有限差分法)

    Returns:
        BVPResult 对象

    Examples:
        >>> # y'' + y = 0, y(0)=0, y(pi)=0
        >>> def fun(x, y): return [y[1], -y[0]]
        >>> def bc(ya, yb): return [ya[0], yb[0]]
        >>> x = np.linspace(0, np.pi, 20)
        >>> y = np.zeros((2, len(x)))
        >>> y[0] = np.sin(x)  # 初始猜测
        >>> result = solve_bvp(fun, bc, x, y)
    """
    x = np.asarray(x, dtype=float)
    y = np.asarray(y, dtype=float)

    if method == "collocation":
        return _solve_bvp_collocation(fun, bc, x, y, tol, max_nodes)
    elif method == "shooting":
        return _solve_bvp_shooting(fun, bc, x, y, tol)
    elif method == "finite_difference":
        return _solve_bvp_fd(fun, bc, x, y, tol, max_nodes)
    else:
        raise ValueError(f"未知方法: {method}")


# ============================================================
# 配置法 (Collocation)
# ============================================================

def _solve_bvp_collocation(fun, bc, x, y, tol, max_nodes):
    """三阶 Lobatto IIIA 配置法"""
    n = y.shape[0]  # 系统维度

    for mesh_iter in range(10):
        N = len(x)

        # Newton 迭代
        converged = False
        for newton_iter in range(50):
            # 构建残差
            residual = _collocation_residual(fun, bc, x, y)
            res_norm = np.linalg.norm(residual)

            if res_norm < tol:
                converged = True
                break

            # 构建雅可比矩阵
            J = _collocation_jacobian(fun, bc, x, y)

            try:
                dy = np.linalg.solve(J, -residual)
            except np.linalg.LinAlgError:
                return BVPResult(x, y, False, "雅可比矩阵奇异", newton_iter)

            # 更新解
            y_flat = y.ravel() + dy[:n * N]
            y = y_flat.reshape(n, N)

        if not converged:
            return BVPResult(x, y, False, "Newton 迭代不收敛", newton_iter)

        # 误差估计和网格自适应
        errors = _estimate_collocation_error(fun, x, y)
        max_err = np.max(errors)

        if max_err < tol:
            return BVPResult(x, y, True, "", newton_iter)

        if len(x) >= max_nodes:
            return BVPResult(x, y, True, f"达到最大节点数 {max_nodes}", newton_iter)

        # 在误差大的区间加密
        x, y = _refine_mesh(x, y, errors, tol)

    return BVPResult(x, y, True, "", 0)


def _collocation_residual(fun, bc, x, y):
    """计算配置法残差"""
    n, N = y.shape
    residual = np.zeros(n * N)

    # 内部配置条件：中点处的残差
    for i in range(N - 1):
        h = x[i + 1] - x[i]
        xm = (x[i] + x[i + 1]) / 2
        ym = (y[:, i] + y[:, i + 1]) / 2

        f_i = np.asarray(fun(x[i], y[:, i]))
        f_ip1 = np.asarray(fun(x[i + 1], y[:, i + 1]))
        f_m = np.asarray(fun(xm, ym))

        # Simpson 型配置条件
        col_res = y[:, i + 1] - y[:, i] - h / 6 * (f_i + 4 * f_m + f_ip1)
        residual[i * n:(i + 1) * n] = col_res

    # 边界条件
    bc_res = np.asarray(bc(y[:, 0], y[:, -1]))
    residual[(N - 1) * n:] = bc_res

    return residual


def _collocation_jacobian(fun, bc, x, y):
    """数值计算配置法雅可比矩阵"""
    n, N = y.shape
    total = n * N
    J = np.zeros((total, total))
    eps = 1e-8

    res0 = _collocation_residual(fun, bc, x, y)

    for j in range(N):
        for k in range(n):
            y_pert = y.copy()
            delta = eps * (1 + abs(y[k, j]))
            y_pert[k, j] += delta
            res_pert = _collocation_residual(fun, bc, x, y_pert)
            col = j * n + k
            J[:, col] = (res_pert - res0) / delta

    return J


def _estimate_collocation_error(fun, x, y):
    """估计各区间的配置误差"""
    n, N = y.shape
    errors = np.zeros(N - 1)

    for i in range(N - 1):
        h = x[i + 1] - x[i]
        xm = (x[i] + x[i + 1]) / 2
        ym = (y[:, i] + y[:, i + 1]) / 2

        f_i = np.asarray(fun(x[i], y[:, i]))
        f_ip1 = np.asarray(fun(x[i + 1], y[:, i + 1]))
        f_m = np.asarray(fun(xm, ym))

        # 用 Simpson 和梯形的差作为误差指标
        simpson = y[:, i] + h / 6 * (f_i + 4 * f_m + f_ip1)
        trapez = y[:, i] + h / 2 * (f_i + f_ip1)
        errors[i] = np.linalg.norm(simpson - trapez)

    return errors


def _refine_mesh(x, y, errors, tol):
    """在误差大的区间插入新节点"""
    threshold = 0.5 * np.max(errors)
    new_x = [x[0]]
    new_y = [y[:, 0]]

    for i in range(len(errors)):
        if errors[i] > threshold:
            xm = (x[i] + x[i + 1]) / 2
            ym = (y[:, i] + y[:, i + 1]) / 2
            new_x.append(xm)
            new_y.append(ym)
        new_x.append(x[i + 1])
        new_y.append(y[:, i + 1])

    return np.array(new_x), np.array(new_y).T


# ============================================================
# 打靶法 (Shooting)
# ============================================================

def _solve_bvp_shooting(fun, bc, x, y, tol):
    """单次/多次打靶法"""
    from hala.numeric.integrate import solve_ivp

    n = y.shape[0]
    a, b = x[0], x[-1]

    # 初始猜测：用 y 在左端的值
    ya_guess = y[:, 0].copy()

    # Newton 迭代调整初始值
    for iteration in range(50):
        # 用当前初始值积分
        result = solve_ivp(
            lambda t, yv: np.asarray(fun(t, yv)),
            (a, b), ya_guess, t_eval=x, rtol=tol * 0.1
        )

        if not result.success:
            return BVPResult(x, y, False, "IVP 求解失败", iteration)

        yb = result.y[:, -1]
        bc_res = np.asarray(bc(ya_guess, yb))

        if np.linalg.norm(bc_res) < tol:
            return BVPResult(result.t, result.y, True, "", iteration)

        # 数值雅可比 dbc/dya
        J = np.zeros((n, n))
        eps = 1e-7
        for j in range(n):
            ya_pert = ya_guess.copy()
            ya_pert[j] += eps * (1 + abs(ya_guess[j]))
            res_pert = solve_ivp(
                lambda t, yv: np.asarray(fun(t, yv)),
                (a, b), ya_pert, t_eval=[b], rtol=tol * 0.1
            )
            yb_pert = res_pert.y[:, -1]
            bc_pert = np.asarray(bc(ya_pert, yb_pert))
            J[:, j] = (bc_pert - bc_res) / (eps * (1 + abs(ya_guess[j])))

        try:
            dya = np.linalg.solve(J, -bc_res)
        except np.linalg.LinAlgError:
            return BVPResult(x, y, False, "打靶法雅可比奇异", iteration)

        ya_guess += dya

    return BVPResult(x, y, False, "打靶法不收敛", 50)


# ============================================================
# 有限差分法
# ============================================================

def _solve_bvp_fd(fun, bc, x, y, tol, max_nodes):
    """有限差分法求解 BVP"""
    n = y.shape[0]
    N = len(x)

    for mesh_iter in range(10):
        N = len(x)

        # Newton 迭代
        converged = False
        for newton_iter in range(50):
            residual = _fd_residual(fun, bc, x, y)
            res_norm = np.linalg.norm(residual)

            if res_norm < tol:
                converged = True
                break

            J = _fd_jacobian(fun, bc, x, y)

            try:
                dy_flat = np.linalg.solve(J, -residual)
            except np.linalg.LinAlgError:
                return BVPResult(x, y, False, "FD 雅可比奇异", newton_iter)

            y += dy_flat.reshape(n, N)

        if not converged:
            return BVPResult(x, y, False, "FD Newton 不收敛", newton_iter)

        # 误差估计
        errors = _estimate_fd_error(fun, x, y)
        if np.max(errors) < tol or len(x) >= max_nodes:
            return BVPResult(x, y, True, "", newton_iter)

        x, y = _refine_mesh(x, y, errors, tol)

    return BVPResult(x, y, True, "", 0)


def _fd_residual(fun, bc, x, y):
    """有限差分残差"""
    n, N = y.shape
    residual = np.zeros(n * N)

    # 中心差分
    for i in range(1, N - 1):
        h_prev = x[i] - x[i - 1]
        h_next = x[i + 1] - x[i]
        h_avg = (h_prev + h_next) / 2

        yp_approx = (y[:, i + 1] - y[:, i - 1]) / (h_prev + h_next)
        f_val = np.asarray(fun(x[i], y[:, i]))
        residual[i * n:(i + 1) * n] = yp_approx - f_val

    # 前向差分（第一个内部点）
    h0 = x[1] - x[0]
    yp0 = (y[:, 1] - y[:, 0]) / h0
    f0 = np.asarray(fun(x[0], y[:, 0]))
    residual[:n] = yp0 - f0

    # 边界条件
    bc_res = np.asarray(bc(y[:, 0], y[:, -1]))
    residual[(N - 1) * n:] = bc_res

    return residual


def _fd_jacobian(fun, bc, x, y):
    """有限差分法的数值雅可比"""
    n, N = y.shape
    total = n * N
    J = np.zeros((total, total))
    eps = 1e-8

    res0 = _fd_residual(fun, bc, x, y)

    for j in range(N):
        for k in range(n):
            y_pert = y.copy()
            delta = eps * (1 + abs(y[k, j]))
            y_pert[k, j] += delta
            res_pert = _fd_residual(fun, bc, x, y_pert)
            col = j * n + k
            J[:, col] = (res_pert - res0) / delta

    return J


def _estimate_fd_error(fun, x, y):
    """有限差分误差估计"""
    n, N = y.shape
    errors = np.zeros(N - 1)

    for i in range(N - 1):
        h = x[i + 1] - x[i]
        f_i = np.asarray(fun(x[i], y[:, i]))
        f_ip1 = np.asarray(fun(x[i + 1], y[:, i + 1]))

        # 比较一阶和二阶差分
        diff1 = y[:, i + 1] - y[:, i] - h * f_i
        diff2 = y[:, i + 1] - y[:, i] - h / 2 * (f_i + f_ip1)
        errors[i] = np.linalg.norm(diff1 - diff2)

    return errors


# ============================================================
# 便捷函数
# ============================================================

def solve_bvp_linear(
    p: Callable,
    q: Callable,
    r: Callable,
    x_span: Tuple[float, float],
    bc_a: float,
    bc_b: float,
    n_points: int = 100,
) -> Tuple[np.ndarray, np.ndarray]:
    """
    求解线性二阶 BVP: y'' + p(x)y' + q(x)y = r(x)

    Args:
        p, q, r: 系数函数
        x_span: (a, b) 区间
        bc_a: y(a) 的值
        bc_b: y(b) 的值
        n_points: 网格点数

    Returns:
        (x, y) 网格点和解
    """
    a, b = x_span
    x = np.linspace(a, b, n_points)
    h = x[1] - x[0]
    N = n_points

    # 构建三对角系统
    A = np.zeros((N, N))
    rhs = np.zeros(N)

    # 边界条件
    A[0, 0] = 1.0
    rhs[0] = bc_a
    A[-1, -1] = 1.0
    rhs[-1] = bc_b

    # 内部点：中心差分
    for i in range(1, N - 1):
        pi = p(x[i])
        qi = q(x[i])
        ri = r(x[i])

        A[i, i - 1] = 1 / h ** 2 - pi / (2 * h)
        A[i, i] = -2 / h ** 2 + qi
        A[i, i + 1] = 1 / h ** 2 + pi / (2 * h)
        rhs[i] = ri

    y = np.linalg.solve(A, rhs)
    return x, y


def solve_sturm_liouville(
    p: Callable,
    q: Callable,
    w: Callable,
    x_span: Tuple[float, float],
    n_points: int = 100,
    n_eigenvalues: int = 5,
) -> Tuple[np.ndarray, np.ndarray]:
    """
    求解 Sturm-Liouville 特征值问题:
        -(p(x)y')' + q(x)y = λ w(x) y
        y(a) = y(b) = 0

    Args:
        p, q, w: 系数函数
        x_span: 区间
        n_points: 网格点数
        n_eigenvalues: 返回的特征值数量

    Returns:
        (特征值数组, 特征函数矩阵)
    """
    a, b = x_span
    x = np.linspace(a, b, n_points)
    h = x[1] - x[0]
    N = n_points - 2  # 去掉边界点

    # 构建矩阵
    A = np.zeros((N, N))
    B = np.zeros((N, N))

    for i in range(N):
        xi = x[i + 1]
        pi = p(xi)
        qi = q(xi)
        wi = w(xi)

        # -(p*y')' 的差分近似
        if i > 0:
            p_left = p((x[i] + x[i + 1]) / 2)
            A[i, i - 1] = -p_left / h ** 2
        if i < N - 1:
            p_right = p((x[i + 1] + x[i + 2]) / 2)
            A[i, i + 1] = -p_right / h ** 2

        p_left = p((x[i] + x[i + 1]) / 2) if i > 0 else p(x[i + 1])
        p_right = p((x[i + 1] + x[i + 2]) / 2) if i < N - 1 else p(x[i + 1])
        A[i, i] = (p_left + p_right) / h ** 2 + qi

        B[i, i] = wi

    eigenvalues, eigenvectors = np.linalg.eig(np.linalg.solve(B, A))

    # 排序
    idx = np.argsort(np.real(eigenvalues))
    eigenvalues = np.real(eigenvalues[idx[:n_eigenvalues]])

    # 构建完整特征函数（包含边界零值）
    eigenfunctions = np.zeros((n_eigenvalues, n_points))
    for k in range(n_eigenvalues):
        eigenfunctions[k, 1:-1] = np.real(eigenvectors[:, idx[k]])
        # 归一化
        norm = np.sqrt(np.trapz(eigenfunctions[k] ** 2, x))
        if norm > 1e-15:
            eigenfunctions[k] /= norm

    return eigenvalues, eigenfunctions


__all__ = [
    "BVPResult",
    "solve_bvp",
    "solve_bvp_linear",
    "solve_sturm_liouville",
]
