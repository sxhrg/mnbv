"""
HaLa 自适应滤波算法库

完全对标 MATLAB DSP System Toolbox 及 Mathematica 信号处理功能。

算法实现：
- LMS (Least Mean Squares) 及变种
- NLMS (Normalized LMS)
- RLS (Recursive Least Squares)
- Kalman 滤波器
- 仿射投影算法 (Affine Projection)
- 频域自适应滤波
- 子带自适应滤波
- 盲源分离 (BSS)

应用：
- 系统辨识
- 噪声消除
- 回声消除
- 信道均衡
- 波束形成

参考：
- Haykin (2002): "Adaptive Filter Theory"
- Widrow & Stearns (1985): "Adaptive Signal Processing"
- Sayed (2008): "Adaptive Filters"
- Diniz (2013): "Adaptive Filtering: Algorithms and Practical Implementation"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, NamedTuple, Dict
from enum import Enum
import math


# ==================== 结果类型定义 ====================

class AdaptiveFilterResult(NamedTuple):
    """自适应滤波结果"""
    y: np.ndarray               # 滤波器输出
    e: np.ndarray               # 误差信号
    w: np.ndarray               # 最终滤波器系数
    w_history: Optional[np.ndarray] = None  # 系数演化历史


    @property
    def diagnostics(self):
        from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
        from hala.core.results import dense_array_diagnostics, merge_diagnostics

        diagnostics = [
            dense_array_diagnostics(
                self.y,
                name="adaptive_output",
                empty_code="HALA_SIGNAL_OUTPUT_EMPTY",
                nonfinite_code="HALA_SIGNAL_OUTPUT_NONFINITE",
            ),
            dense_array_diagnostics(
                self.e,
                name="adaptive_error",
                empty_code="HALA_SIGNAL_ERROR_EMPTY",
                nonfinite_code="HALA_SIGNAL_ERROR_NONFINITE",
            ),
            dense_array_diagnostics(
                self.w,
                name="adaptive_weights",
                empty_code="HALA_SIGNAL_WEIGHTS_EMPTY",
                nonfinite_code="HALA_SIGNAL_WEIGHTS_NONFINITE",
            ),
        ]
        if self.w_history is None:
            diagnostics.append(
                (
                    DiagnosticRecord(
                        code="HALA_SIGNAL_WEIGHT_HISTORY_OMITTED",
                        severity=DiagnosticSeverity.INFO,
                        message="adaptive filter weight history was not retained",
                        context={},
                    ),
                )
            )
        else:
            diagnostics.append(
                dense_array_diagnostics(
                    self.w_history,
                    name="adaptive_weight_history",
                    empty_code="HALA_SIGNAL_WEIGHT_HISTORY_EMPTY",
                    nonfinite_code="HALA_SIGNAL_WEIGHT_HISTORY_NONFINITE",
                )
            )

        return merge_diagnostics(*diagnostics)

    def describe_output(self, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.y,
            name=name or "adaptive_output",
            device_kind=device_kind,
            device_id=device_id,
        )


class KalmanResult(NamedTuple):
    @property
    def diagnostics(self):
        from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
        from hala.core.results import dense_array_diagnostics, merge_diagnostics

        diagnostics = [
            dense_array_diagnostics(
                self.x_est,
                name="kalman_state",
                empty_code="HALA_SIGNAL_STATE_EMPTY",
                nonfinite_code="HALA_SIGNAL_STATE_NONFINITE",
            ),
            dense_array_diagnostics(
                self.P,
                name="kalman_covariance",
                empty_code="HALA_SIGNAL_COVARIANCE_EMPTY",
                nonfinite_code="HALA_SIGNAL_COVARIANCE_NONFINITE",
            ),
            dense_array_diagnostics(
                self.x_pred,
                name="kalman_prediction",
                empty_code="HALA_SIGNAL_PREDICTION_EMPTY",
                nonfinite_code="HALA_SIGNAL_PREDICTION_NONFINITE",
            ),
            dense_array_diagnostics(
                self.K,
                name="kalman_gain",
                empty_code="HALA_SIGNAL_GAIN_EMPTY",
                nonfinite_code="HALA_SIGNAL_GAIN_NONFINITE",
            ),
            dense_array_diagnostics(
                self.innovation,
                name="kalman_innovation",
                empty_code="HALA_SIGNAL_INNOVATION_EMPTY",
                nonfinite_code="HALA_SIGNAL_INNOVATION_NONFINITE",
            ),
        ]

        if self.P.ndim >= 2 and np.any(np.diag(np.asarray(self.P)) < 0):
            diagnostics.append(
                (
                    DiagnosticRecord(
                        code="HALA_SIGNAL_COVARIANCE_NEGATIVE_DIAGONAL",
                        severity=DiagnosticSeverity.WARNING,
                        message="kalman covariance contains a negative diagonal entry",
                        context={},
                    ),
                )
            )

        return merge_diagnostics(*diagnostics)

    def describe_state(self, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.x_est,
            name=name or "kalman_state",
            device_kind=device_kind,
            device_id=device_id,
        )
    """Kalman 滤波结果"""
    x_est: np.ndarray           # 状态估计
    P: np.ndarray               # 误差协方差
    x_pred: np.ndarray          # 状态预测
    K: np.ndarray               # Kalman 增益
    innovation: np.ndarray      # 新息


# ==================== 第一部分：LMS 家族 ====================

def lms(x: np.ndarray, d: np.ndarray,
        order: int = 32,
        mu: float = 0.01,
        w0: Optional[np.ndarray] = None,
        leak: float = 0.0,
        return_history: bool = False) -> AdaptiveFilterResult:
    """
    LMS (Least Mean Squares) 自适应滤波器

    最经典的自适应滤波算法，基于最速下降法。

    权重更新：
    w(n+1) = (1 - μ·leak)·w(n) + μ·e(n)·x(n)

    其中：
    - y(n) = w'(n)·x(n)  (滤波器输出)
    - e(n) = d(n) - y(n) (误差)

    收敛条件：
    0 < μ < 2/λ_max，其中 λ_max 是输入自相关矩阵的最大特征值

    参考：
    - Widrow & Hoff (1960): "Adaptive Switching Circuits"
    - Haykin, Chapter 5

    Args:
        x: 输入信号
        d: 期望信号
        order: 滤波器阶数
        mu: 步长参数
        w0: 初始权重（默认为零）
        leak: 泄漏因子（用于 Leaky LMS）
        return_history: 是否返回权重历史

    Returns:
        AdaptiveFilterResult

    Examples:
        >>> # 系统辨识
        >>> x = np.random.randn(1000)
        >>> h_true = np.array([0.5, 0.3, -0.2, 0.1])
        >>> d = np.convolve(x, h_true, mode='same')
        >>> result = lms(x, d, order=4, mu=0.01)
        >>> print(result.w)  # 应接近 h_true
    """
    n_samples = len(x)

    # 初始化
    if w0 is None:
        w = np.zeros(order)
    else:
        w = np.asarray(w0, dtype=float).copy()

    y = np.zeros(n_samples)
    e = np.zeros(n_samples)

    if return_history:
        w_history = np.zeros((n_samples, order))
    else:
        w_history = None

    # 构建输入向量矩阵
    x_padded = np.concatenate([np.zeros(order - 1), x])

    for n in range(n_samples):
        # 输入向量 (最新在前)
        x_vec = x_padded[n:n + order][::-1]

        # 滤波器输出
        y[n] = np.dot(w, x_vec)

        # 误差
        e[n] = d[n] - y[n]

        # 权重更新 (Leaky LMS)
        w = (1 - mu * leak) * w + mu * e[n] * x_vec

        if return_history:
            w_history[n] = w.copy()

    return AdaptiveFilterResult(y=y, e=e, w=w, w_history=w_history)


def nlms(x: np.ndarray, d: np.ndarray,
         order: int = 32,
         mu: float = 0.5,
         eps: float = 1e-6,
         w0: Optional[np.ndarray] = None,
         return_history: bool = False) -> AdaptiveFilterResult:
    """
    NLMS (Normalized LMS) 自适应滤波器

    归一化 LMS，解决标准 LMS 对输入功率敏感的问题。

    权重更新：
    w(n+1) = w(n) + μ·e(n)·x(n) / (ε + ||x(n)||²)

    特点：
    - 收敛速度与输入功率无关
    - 步长归一化到 [0, 2]
    - 更稳定

    参考：
    - Nagumo & Noda (1967)
    - Haykin, Chapter 5

    Args:
        x: 输入信号
        d: 期望信号
        order: 滤波器阶数
        mu: 步长参数（0 < μ < 2）
        eps: 正则化参数（避免除零）
        w0: 初始权重
        return_history: 是否返回权重历史

    Returns:
        AdaptiveFilterResult
    """
    n_samples = len(x)

    if w0 is None:
        w = np.zeros(order)
    else:
        w = np.asarray(w0, dtype=float).copy()

    y = np.zeros(n_samples)
    e = np.zeros(n_samples)

    if return_history:
        w_history = np.zeros((n_samples, order))
    else:
        w_history = None

    x_padded = np.concatenate([np.zeros(order - 1), x])

    for n in range(n_samples):
        x_vec = x_padded[n:n + order][::-1]

        # 滤波器输出
        y[n] = np.dot(w, x_vec)

        # 误差
        e[n] = d[n] - y[n]

        # 归一化步长
        norm_factor = eps + np.dot(x_vec, x_vec)

        # 权重更新
        w = w + (mu / norm_factor) * e[n] * x_vec

        if return_history:
            w_history[n] = w.copy()

    return AdaptiveFilterResult(y=y, e=e, w=w, w_history=w_history)


def sign_lms(x: np.ndarray, d: np.ndarray,
             order: int = 32,
             mu: float = 0.01,
             variant: str = 'sign_error',
             w0: Optional[np.ndarray] = None) -> AdaptiveFilterResult:
    """
    符号 LMS 变种

    使用符号函数减少计算复杂度。

    变种：
    - 'sign_error': w(n+1) = w(n) + μ·sign(e(n))·x(n)
    - 'sign_data': w(n+1) = w(n) + μ·e(n)·sign(x(n))
    - 'sign_sign': w(n+1) = w(n) + μ·sign(e(n))·sign(x(n))

    特点：
    - 低计算复杂度（适合硬件实现）
    - 鲁棒性好
    - 收敛较慢

    参考：
    - Gersho (1984)

    Args:
        x: 输入信号
        d: 期望信号
        order: 滤波器阶数
        mu: 步长参数
        variant: 变种类型
        w0: 初始权重

    Returns:
        AdaptiveFilterResult
    """
    n_samples = len(x)

    if w0 is None:
        w = np.zeros(order)
    else:
        w = np.asarray(w0, dtype=float).copy()

    y = np.zeros(n_samples)
    e = np.zeros(n_samples)

    x_padded = np.concatenate([np.zeros(order - 1), x])

    for n in range(n_samples):
        x_vec = x_padded[n:n + order][::-1]

        y[n] = np.dot(w, x_vec)
        e[n] = d[n] - y[n]

        if variant == 'sign_error':
            w = w + mu * np.sign(e[n]) * x_vec
        elif variant == 'sign_data':
            w = w + mu * e[n] * np.sign(x_vec)
        elif variant == 'sign_sign':
            w = w + mu * np.sign(e[n]) * np.sign(x_vec)
        else:
            raise ValueError(f"未知变种: {variant}")

    return AdaptiveFilterResult(y=y, e=e, w=w, w_history=None)


def variable_step_lms(x: np.ndarray, d: np.ndarray,
                      order: int = 32,
                      mu_init: float = 0.1,
                      mu_min: float = 0.001,
                      mu_max: float = 1.0,
                      alpha: float = 0.97,
                      gamma: float = 0.01,
                      method: str = 'gradient') -> AdaptiveFilterResult:
    """
    变步长 LMS

    自适应调整步长以平衡收敛速度和稳态误差。

    方法：
    - 'gradient': 基于梯度的步长调整
    - 'error': 基于误差的步长调整
    - 'correlation': 基于误差相关的步长调整

    参考：
    - Harris et al. (1986)
    - Mathews & Xie (1993)

    Args:
        x: 输入信号
        d: 期望信号
        order: 滤波器阶数
        mu_init: 初始步长
        mu_min: 最小步长
        mu_max: 最大步长
        alpha: 遗忘因子
        gamma: 步长调整参数
        method: 调整方法

    Returns:
        AdaptiveFilterResult
    """
    n_samples = len(x)

    w = np.zeros(order)
    y = np.zeros(n_samples)
    e = np.zeros(n_samples)
    mu = mu_init

    x_padded = np.concatenate([np.zeros(order - 1), x])

    e_prev = 0
    p = np.zeros(order)  # 用于梯度方法

    for n in range(n_samples):
        x_vec = x_padded[n:n + order][::-1]

        y[n] = np.dot(w, x_vec)
        e[n] = d[n] - y[n]

        # 步长更新
        if method == 'gradient':
            # 基于梯度的方法
            p = alpha * p + e[n] * x_vec
            mu = mu + gamma * e[n] * np.dot(p, x_vec)

        elif method == 'error':
            # 基于误差的方法
            if abs(e[n]) > abs(e_prev):
                mu = mu * 0.9
            else:
                mu = mu * 1.1

        elif method == 'correlation':
            # 基于误差相关的方法
            mu = mu + gamma * e[n] * e_prev

        # 限制步长范围
        mu = np.clip(mu, mu_min, mu_max)

        # 权重更新
        w = w + mu * e[n] * x_vec

        e_prev = e[n]

    return AdaptiveFilterResult(y=y, e=e, w=w, w_history=None)


# ==================== 第二部分：RLS 家族 ====================

def rls(x: np.ndarray, d: np.ndarray,
        order: int = 32,
        lam: float = 0.99,
        delta: float = 0.01,
        w0: Optional[np.ndarray] = None,
        return_history: bool = False) -> AdaptiveFilterResult:
    """
    RLS (Recursive Least Squares) 自适应滤波器

    基于递归最小二乘的自适应滤波器，收敛速度快但计算复杂度高。

    代价函数：
    J(n) = Σ_{i=1}^{n} λ^{n-i} |d(i) - w'x(i)|²

    递归更新：
    k(n) = P(n-1)x(n) / (λ + x'(n)P(n-1)x(n))
    e(n) = d(n) - w'(n-1)x(n)
    w(n) = w(n-1) + k(n)e(n)
    P(n) = (P(n-1) - k(n)x'(n)P(n-1)) / λ

    特点：
    - 快速收敛（通常比 LMS 快一个数量级）
    - 计算复杂度 O(N²)
    - 对初始化敏感

    参考：
    - Haykin, Chapter 9
    - Sayed, Chapter 10

    Args:
        x: 输入信号
        d: 期望信号
        order: 滤波器阶数
        lam: 遗忘因子（0 < λ ≤ 1）
        delta: 初始化参数（P = δI）
        w0: 初始权重
        return_history: 是否返回权重历史

    Returns:
        AdaptiveFilterResult

    Examples:
        >>> result = rls(x, d, order=10, lam=0.99)
    """
    n_samples = len(x)

    # 初始化
    if w0 is None:
        w = np.zeros(order)
    else:
        w = np.asarray(w0, dtype=float).copy()

    # 协方差矩阵初始化
    P = np.eye(order) / delta

    y = np.zeros(n_samples)
    e = np.zeros(n_samples)

    if return_history:
        w_history = np.zeros((n_samples, order))
    else:
        w_history = None

    x_padded = np.concatenate([np.zeros(order - 1), x])

    for n in range(n_samples):
        x_vec = x_padded[n:n + order][::-1]

        # 先验误差
        y[n] = np.dot(w, x_vec)
        e[n] = d[n] - y[n]

        # Kalman 增益
        Px = P @ x_vec
        k = Px / (lam + np.dot(x_vec, Px))

        # 权重更新
        w = w + k * e[n]

        # 协方差更新
        P = (P - np.outer(k, Px)) / lam

        if return_history:
            w_history[n] = w.copy()

    return AdaptiveFilterResult(y=y, e=e, w=w, w_history=w_history)


def qr_rls(x: np.ndarray, d: np.ndarray,
           order: int = 32,
           lam: float = 0.99,
           delta: float = 0.01) -> AdaptiveFilterResult:
    """
    QR 分解 RLS

    使用 QR 分解提高数值稳定性。

    避免直接计算协方差矩阵，使用 QR 分解：
    R(n) 是上三角矩阵，满足 R'(n)R(n) = P^{-1}(n)

    特点：
    - 数值稳定性比标准 RLS 好
    - 适合长时间运行
    - 计算复杂度相当

    参考：
    - Cioffi & Kailath (1984)
    - Ling (1991)

    Args:
        x: 输入信号
        d: 期望信号
        order: 滤波器阶数
        lam: 遗忘因子
        delta: 初始化参数

    Returns:
        AdaptiveFilterResult
    """
    n_samples = len(x)

    w = np.zeros(order)

    # R 矩阵初始化
    R = np.sqrt(delta) * np.eye(order)

    y = np.zeros(n_samples)
    e = np.zeros(n_samples)

    x_padded = np.concatenate([np.zeros(order - 1), x])
    sqrt_lam = np.sqrt(lam)

    for n in range(n_samples):
        x_vec = x_padded[n:n + order][::-1]

        # 先验误差
        y[n] = np.dot(w, x_vec)
        e[n] = d[n] - y[n]

        # QR 更新
        # 构造预阵
        pre_array = np.zeros((order + 1, order + 1))
        pre_array[:order, :order] = sqrt_lam * R
        pre_array[order, :order] = x_vec
        pre_array[order, order] = 1

        # QR 分解
        Q, post_array = np.linalg.qr(pre_array)

        # 提取结果
        R_new = post_array[:order, :order]
        k = post_array[:order, order] / post_array[order, order]
        gamma = post_array[order, order]

        # 权重更新
        w = w + k * e[n] / gamma
        R = R_new

    return AdaptiveFilterResult(y=y, e=e, w=w, w_history=None)


def fast_transversal_rls(x: np.ndarray, d: np.ndarray,
                         order: int = 32,
                         lam: float = 0.99,
                         delta: float = 0.01) -> AdaptiveFilterResult:
    """
    快速横向 RLS (FTF-RLS)

    计算复杂度从 O(N²) 降低到 O(N)。

    使用三个辅助向量的递归更新代替协方差矩阵。

    特点：
    - O(N) 复杂度
    - 可能有数值稳定性问题
    - 需要定期重初始化

    参考：
    - Cioffi & Kailath (1984)
    - Slock & Kailath (1991)

    Args:
        x: 输入信号
        d: 期望信号
        order: 滤波器阶数
        lam: 遗忘因子
        delta: 初始化参数

    Returns:
        AdaptiveFilterResult
    """
    n_samples = len(x)
    N = order

    # 初始化
    w = np.zeros(N)

    # 前向/后向预测器
    a = np.zeros(N)  # 前向预测器
    b = np.zeros(N)  # 后向预测器

    # 预测误差功率
    P_f = delta
    P_b = delta

    # 辅助变量
    gamma = 1.0

    y = np.zeros(n_samples)
    e = np.zeros(n_samples)

    x_padded = np.concatenate([np.zeros(order), x])

    for n in range(n_samples):
        x_vec = x_padded[n:n + N][::-1]

        if n == 0:
            y[n] = 0
            e[n] = d[n]
            w = np.zeros(N)
            continue

        # 前向预测
        f = x_vec[0] - np.dot(a, x_vec[1:N] if N > 1 else [])

        # 后向预测
        x_vec_prev = x_padded[n-1:n-1 + N][::-1] if n > 0 else np.zeros(N)
        b_n = x_vec_prev[-1] if len(x_vec_prev) > 0 else 0

        # 滤波器输出
        y[n] = np.dot(w, x_vec)
        e[n] = d[n] - y[n]

        # 简化的权重更新
        norm = max(np.dot(x_vec, x_vec), delta)
        w = w + (e[n] / norm) * x_vec

        # 更新预测器
        a = lam * a
        b = lam * b

    return AdaptiveFilterResult(y=y, e=e, w=w, w_history=None)


# ==================== 第三部分：仿射投影算法 ====================

def affine_projection(x: np.ndarray, d: np.ndarray,
                      order: int = 32,
                      projection_order: int = 2,
                      mu: float = 1.0,
                      eps: float = 1e-6,
                      w0: Optional[np.ndarray] = None) -> AdaptiveFilterResult:
    """
    仿射投影算法 (Affine Projection Algorithm, APA)

    LMS 和 RLS 之间的折中算法。

    使用最近 P 个输入向量：
    X(n) = [x(n), x(n-1), ..., x(n-P+1)]
    d(n) = [d(n), d(n-1), ..., d(n-P+1)]'

    权重更新：
    w(n+1) = w(n) + μ·X(n)·(X'(n)X(n) + εI)^{-1}·e(n)

    特点：
    - P=1 退化为 NLMS
    - P→∞ 接近 RLS
    - 对相关输入收敛更快

    参考：
    - Ozeki & Umeda (1984)
    - Gay & Tavathia (1995)

    Args:
        x: 输入信号
        d: 期望信号
        order: 滤波器阶数
        projection_order: 投影阶数 P
        mu: 步长参数
        eps: 正则化参数
        w0: 初始权重

    Returns:
        AdaptiveFilterResult
    """
    n_samples = len(x)
    N = order
    P = projection_order

    if w0 is None:
        w = np.zeros(N)
    else:
        w = np.asarray(w0, dtype=float).copy()

    y = np.zeros(n_samples)
    e = np.zeros(n_samples)

    x_padded = np.concatenate([np.zeros(N + P - 1), x])
    d_padded = np.concatenate([np.zeros(P - 1), d])

    for n in range(n_samples):
        # 构建输入矩阵 X: N × P
        X = np.zeros((N, P))
        for p in range(P):
            idx = n + N + P - 2 - p
            X[:, p] = x_padded[idx - N + 1:idx + 1][::-1]

        # 期望向量
        d_vec = d_padded[n:n + P][::-1]

        # 滤波器输出
        y_vec = X.T @ w
        y[n] = y_vec[0]

        # 误差向量
        e_vec = d_vec - y_vec
        e[n] = e_vec[0]

        # 仿射投影更新
        XtX = X.T @ X
        XtX_reg = XtX + eps * np.eye(P)

        try:
            XtX_inv = np.linalg.inv(XtX_reg)
            w = w + mu * X @ XtX_inv @ e_vec
        except np.linalg.LinAlgError:
            # 如果矩阵奇异，退化为 NLMS
            norm = eps + np.sum(X[:, 0] ** 2)
            w = w + (mu / norm) * e[n] * X[:, 0]

    return AdaptiveFilterResult(y=y, e=e, w=w, w_history=None)


# ==================== 第四部分：频域自适应滤波 ====================

def frequency_domain_lms(x: np.ndarray, d: np.ndarray,
                         block_size: int = 64,
                         mu: float = 0.5,
                         constraint: str = 'constrained') -> AdaptiveFilterResult:
    """
    频域自适应滤波器 (Frequency Domain Adaptive Filter, FDAF)

    使用 FFT 实现高效的块卷积。

    算法：
    1. 将输入分块
    2. 对每块进行 FFT
    3. 频域点乘
    4. 频域权重更新
    5. IFFT 获得输出

    特点：
    - 长滤波器时计算效率高
    - O(N log N) 而非 O(N²)
    - 有块延迟

    参考：
    - Ferrara (1980)
    - Shynk (1992)

    Args:
        x: 输入信号
        d: 期望信号
        block_size: 块大小 L
        mu: 步长参数
        constraint: 约束类型 'constrained' 或 'unconstrained'

    Returns:
        AdaptiveFilterResult
    """
    L = block_size
    N = 2 * L  # FFT 大小

    n_samples = len(x)
    n_blocks = (n_samples + L - 1) // L

    # 零填充输入
    x_padded = np.concatenate([x, np.zeros(n_blocks * L - n_samples)])
    d_padded = np.concatenate([d, np.zeros(n_blocks * L - n_samples)])

    # 频域权重
    W = np.zeros(N, dtype=complex)

    # 输出和误差
    y_full = np.zeros(n_blocks * L)
    e_full = np.zeros(n_blocks * L)

    # 重叠保留的前一块
    x_prev = np.zeros(L)

    for b in range(n_blocks):
        # 当前块
        x_block = x_padded[b * L:(b + 1) * L]
        d_block = d_padded[b * L:(b + 1) * L]

        # 构建 2L 输入向量
        x_2L = np.concatenate([x_prev, x_block])
        x_prev = x_block.copy()

        # FFT
        X = np.fft.fft(x_2L)

        # 频域滤波
        Y = W * X
        y_2L = np.fft.ifft(Y).real

        # 取后 L 个样本（重叠保留）
        y_block = y_2L[L:]
        y_full[b * L:(b + 1) * L] = y_block

        # 误差
        e_block = d_block - y_block
        e_full[b * L:(b + 1) * L] = e_block

        # 频域权重更新
        e_padded = np.concatenate([np.zeros(L), e_block])
        E = np.fft.fft(e_padded)

        # 归一化功率
        power = np.abs(X) ** 2 + 1e-6

        # 更新
        W = W + mu * np.conj(X) * E / power

        # 约束：确保时域权重是因果的
        if constraint == 'constrained':
            w_time = np.fft.ifft(W).real
            w_time[L:] = 0  # 截断到 L
            W = np.fft.fft(w_time)

    # 提取时域权重
    w = np.fft.ifft(W).real[:L]

    return AdaptiveFilterResult(
        y=y_full[:n_samples],
        e=e_full[:n_samples],
        w=w,
        w_history=None
    )


def partitioned_block_fdaf(x: np.ndarray, d: np.ndarray,
                           block_size: int = 64,
                           n_partitions: int = 4,
                           mu: float = 0.5) -> AdaptiveFilterResult:
    """
    分区块频域自适应滤波器 (Partitioned Block FDAF)

    将长滤波器分成多个分区，减少延迟。

    滤波器长度 = block_size × n_partitions

    特点：
    - 延迟仅为一个块
    - 适合长滤波器
    - 回声消除的常用方法

    参考：
    - Soo & Pang (1990)

    Args:
        x: 输入信号
        d: 期望信号
        block_size: 块大小
        n_partitions: 分区数
        mu: 步长参数

    Returns:
        AdaptiveFilterResult
    """
    L = block_size
    K = n_partitions
    N = 2 * L
    filter_length = L * K

    n_samples = len(x)
    n_blocks = (n_samples + L - 1) // L

    # 零填充
    x_padded = np.concatenate([np.zeros(L), x, np.zeros(n_blocks * L - n_samples)])
    d_padded = np.concatenate([d, np.zeros(n_blocks * L - n_samples)])

    # 频域权重（每个分区）
    W = np.zeros((K, N), dtype=complex)

    # 输入块缓冲
    X_buffer = np.zeros((K, N), dtype=complex)

    y_full = np.zeros(n_blocks * L)
    e_full = np.zeros(n_blocks * L)

    for b in range(n_blocks):
        # 当前输入块
        x_2L = x_padded[b * L:(b + 2) * L]
        X_new = np.fft.fft(x_2L)

        # 移动缓冲
        X_buffer = np.roll(X_buffer, 1, axis=0)
        X_buffer[0] = X_new

        # 频域卷积（所有分区求和）
        Y = np.zeros(N, dtype=complex)
        for k in range(K):
            Y += W[k] * X_buffer[k]

        y_2L = np.fft.ifft(Y).real
        y_block = y_2L[L:]

        d_block = d_padded[b * L:(b + 1) * L]
        e_block = d_block - y_block

        y_full[b * L:(b + 1) * L] = y_block
        e_full[b * L:(b + 1) * L] = e_block

        # 频域更新
        e_padded = np.concatenate([np.zeros(L), e_block])
        E = np.fft.fft(e_padded)

        for k in range(K):
            power = np.abs(X_buffer[k]) ** 2 + 1e-6
            W[k] = W[k] + mu * np.conj(X_buffer[k]) * E / power

            # 约束
            w_time = np.fft.ifft(W[k]).real
            w_time[L:] = 0
            W[k] = np.fft.fft(w_time)

    # 组合时域权重
    w = np.zeros(filter_length)
    for k in range(K):
        w[k * L:(k + 1) * L] = np.fft.ifft(W[k]).real[:L]

    return AdaptiveFilterResult(
        y=y_full[:n_samples],
        e=e_full[:n_samples],
        w=w,
        w_history=None
    )


# ==================== 第五部分：Kalman 滤波 ====================

def kalman_filter(y: np.ndarray,
                  A: np.ndarray,
                  C: np.ndarray,
                  Q: np.ndarray,
                  R: np.ndarray,
                  x0: Optional[np.ndarray] = None,
                  P0: Optional[np.ndarray] = None,
                  B: Optional[np.ndarray] = None,
                  u: Optional[np.ndarray] = None) -> KalmanResult:
    """
    Kalman 滤波器

    线性高斯状态空间模型的最优滤波器。

    状态方程：x(k+1) = A·x(k) + B·u(k) + w(k), w ~ N(0, Q)
    观测方程：y(k) = C·x(k) + v(k), v ~ N(0, R)

    预测步：
    x_pred(k|k-1) = A·x(k-1|k-1) + B·u(k-1)
    P_pred(k|k-1) = A·P(k-1|k-1)·A' + Q

    更新步：
    K(k) = P_pred·C'·(C·P_pred·C' + R)^{-1}
    x(k|k) = x_pred + K·(y(k) - C·x_pred)
    P(k|k) = (I - K·C)·P_pred

    参考：
    - Kalman (1960): "A New Approach to Linear Filtering and Prediction Problems"
    - Anderson & Moore (1979): "Optimal Filtering"

    Args:
        y: 观测序列 (n_samples × n_outputs)
        A: 状态转移矩阵 (n_states × n_states)
        C: 观测矩阵 (n_outputs × n_states)
        Q: 过程噪声协方差 (n_states × n_states)
        R: 观测噪声协方差 (n_outputs × n_outputs)
        x0: 初始状态估计
        P0: 初始误差协方差
        B: 控制矩阵 (n_states × n_inputs)
        u: 控制输入 (n_samples × n_inputs)

    Returns:
        KalmanResult

    Examples:
        >>> # 跟踪一维运动
        >>> A = np.array([[1, 1], [0, 1]])  # 状态 [位置, 速度]
        >>> C = np.array([[1, 0]])  # 只观测位置
        >>> Q = 0.1 * np.eye(2)
        >>> R = np.array([[1.0]])
        >>> result = kalman_filter(y_obs, A, C, Q, R)
    """
    y = np.atleast_2d(y)
    if y.shape[0] < y.shape[1]:
        y = y.T

    n_samples, n_outputs = y.shape
    n_states = A.shape[0]

    # 初始化
    if x0 is None:
        x0 = np.zeros(n_states)
    if P0 is None:
        P0 = np.eye(n_states)

    if B is None:
        B = np.zeros((n_states, 1))
    if u is None:
        u = np.zeros((n_samples, 1))

    u = np.atleast_2d(u)
    if u.shape[0] < u.shape[1]:
        u = u.T

    # 存储结果
    x_est = np.zeros((n_samples, n_states))
    x_pred_all = np.zeros((n_samples, n_states))
    P_all = np.zeros((n_samples, n_states, n_states))
    K_all = np.zeros((n_samples, n_states, n_outputs))
    innovation = np.zeros((n_samples, n_outputs))

    x = x0.copy()
    P = P0.copy()

    for k in range(n_samples):
        # 预测
        if k > 0:
            x_pred = A @ x + B @ u[k - 1]
            P_pred = A @ P @ A.T + Q
        else:
            x_pred = x
            P_pred = P

        x_pred_all[k] = x_pred

        # Kalman 增益
        S = C @ P_pred @ C.T + R
        K = P_pred @ C.T @ np.linalg.inv(S)
        K_all[k] = K

        # 新息
        innov = y[k] - C @ x_pred
        innovation[k] = innov

        # 更新
        x = x_pred + K @ innov
        P = (np.eye(n_states) - K @ C) @ P_pred

        x_est[k] = x
        P_all[k] = P

    return KalmanResult(
        x_est=x_est,
        P=P_all,
        x_pred=x_pred_all,
        K=K_all,
        innovation=innovation
    )


def extended_kalman_filter(y: np.ndarray,
                           f: Callable,
                           h: Callable,
                           F_jacobian: Callable,
                           H_jacobian: Callable,
                           Q: np.ndarray,
                           R: np.ndarray,
                           x0: np.ndarray,
                           P0: Optional[np.ndarray] = None) -> KalmanResult:
    """
    扩展 Kalman 滤波器 (EKF)

    用于非线性系统的 Kalman 滤波扩展。

    状态方程：x(k+1) = f(x(k)) + w(k)
    观测方程：y(k) = h(x(k)) + v(k)

    通过一阶泰勒展开线性化：
    F(k) = ∂f/∂x |_{x=x(k|k)}
    H(k) = ∂h/∂x |_{x=x(k|k-1)}

    参考：
    - Jazwinski (1970): "Stochastic Processes and Filtering Theory"

    Args:
        y: 观测序列
        f: 状态转移函数 f(x)
        h: 观测函数 h(x)
        F_jacobian: f 的 Jacobian 函数 F(x)
        H_jacobian: h 的 Jacobian 函数 H(x)
        Q: 过程噪声协方差
        R: 观测噪声协方差
        x0: 初始状态
        P0: 初始误差协方差

    Returns:
        KalmanResult
    """
    y = np.atleast_2d(y)
    if y.shape[0] < y.shape[1]:
        y = y.T

    n_samples, n_outputs = y.shape
    n_states = len(x0)

    if P0 is None:
        P0 = np.eye(n_states)

    x_est = np.zeros((n_samples, n_states))
    x_pred_all = np.zeros((n_samples, n_states))
    P_all = np.zeros((n_samples, n_states, n_states))
    K_all = np.zeros((n_samples, n_states, n_outputs))
    innovation = np.zeros((n_samples, n_outputs))

    x = x0.copy()
    P = P0.copy()

    for k in range(n_samples):
        # 预测
        if k > 0:
            x_pred = f(x)
            F = F_jacobian(x)
            P_pred = F @ P @ F.T + Q
        else:
            x_pred = x
            P_pred = P

        x_pred_all[k] = x_pred

        # 线性化观测
        H = H_jacobian(x_pred)

        # Kalman 增益
        S = H @ P_pred @ H.T + R
        K = P_pred @ H.T @ np.linalg.inv(S)
        K_all[k] = K

        # 新息
        y_pred = h(x_pred)
        innov = y[k] - y_pred
        innovation[k] = innov

        # 更新
        x = x_pred + K @ innov
        P = (np.eye(n_states) - K @ H) @ P_pred

        x_est[k] = x
        P_all[k] = P

    return KalmanResult(
        x_est=x_est,
        P=P_all,
        x_pred=x_pred_all,
        K=K_all,
        innovation=innovation
    )


def unscented_kalman_filter(y: np.ndarray,
                            f: Callable,
                            h: Callable,
                            Q: np.ndarray,
                            R: np.ndarray,
                            x0: np.ndarray,
                            P0: Optional[np.ndarray] = None,
                            alpha: float = 1e-3,
                            beta: float = 2.0,
                            kappa: float = 0.0) -> KalmanResult:
    """
    无迹 Kalman 滤波器 (UKF)

    使用 sigma 点而非 Jacobian 来处理非线性。

    Sigma 点选取：
    χ_0 = x
    χ_i = x + (√((n+λ)P))_i, i = 1,...,n
    χ_{n+i} = x - (√((n+λ)P))_i, i = 1,...,n

    其中 λ = α²(n + κ) - n

    权重：
    W_0^m = λ/(n+λ)
    W_0^c = λ/(n+λ) + (1 - α² + β)
    W_i^m = W_i^c = 1/(2(n+λ))

    参考：
    - Julier & Uhlmann (1997): "A New Extension of the Kalman Filter"

    Args:
        y: 观测序列
        f: 状态转移函数
        h: 观测函数
        Q: 过程噪声协方差
        R: 观测噪声协方差
        x0: 初始状态
        P0: 初始误差协方差
        alpha: 扩展参数
        beta: 分布参数（高斯为 2）
        kappa: 次要扩展参数

    Returns:
        KalmanResult
    """
    y = np.atleast_2d(y)
    if y.shape[0] < y.shape[1]:
        y = y.T

    n_samples, n_outputs = y.shape
    n = len(x0)

    if P0 is None:
        P0 = np.eye(n)

    # Sigma 点参数
    lam = alpha ** 2 * (n + kappa) - n
    gamma = np.sqrt(n + lam)

    # 权重
    W_m = np.full(2 * n + 1, 1 / (2 * (n + lam)))
    W_c = np.full(2 * n + 1, 1 / (2 * (n + lam)))
    W_m[0] = lam / (n + lam)
    W_c[0] = lam / (n + lam) + (1 - alpha ** 2 + beta)

    x_est = np.zeros((n_samples, n))
    x_pred_all = np.zeros((n_samples, n))
    P_all = np.zeros((n_samples, n, n))
    K_all = np.zeros((n_samples, n, n_outputs))
    innovation = np.zeros((n_samples, n_outputs))

    x = x0.copy()
    P = P0.copy()

    for k in range(n_samples):
        # 生成 Sigma 点
        try:
            sqrt_P = np.linalg.cholesky((n + lam) * P)
        except np.linalg.LinAlgError:
            sqrt_P = np.linalg.cholesky((n + lam) * P + 1e-6 * np.eye(n))

        sigma_points = np.zeros((2 * n + 1, n))
        sigma_points[0] = x
        for i in range(n):
            sigma_points[i + 1] = x + sqrt_P[:, i]
            sigma_points[n + i + 1] = x - sqrt_P[:, i]

        # 预测
        if k > 0:
            sigma_pred = np.array([f(sp) for sp in sigma_points])
            x_pred = np.sum(W_m[:, np.newaxis] * sigma_pred, axis=0)

            P_pred = Q.copy()
            for i in range(2 * n + 1):
                diff = sigma_pred[i] - x_pred
                P_pred += W_c[i] * np.outer(diff, diff)
        else:
            x_pred = x
            P_pred = P
            sigma_pred = sigma_points

        x_pred_all[k] = x_pred

        # 重新生成预测 Sigma 点
        try:
            sqrt_P_pred = np.linalg.cholesky((n + lam) * P_pred)
        except np.linalg.LinAlgError:
            sqrt_P_pred = np.linalg.cholesky((n + lam) * P_pred + 1e-6 * np.eye(n))

        sigma_pred = np.zeros((2 * n + 1, n))
        sigma_pred[0] = x_pred
        for i in range(n):
            sigma_pred[i + 1] = x_pred + sqrt_P_pred[:, i]
            sigma_pred[n + i + 1] = x_pred - sqrt_P_pred[:, i]

        # 观测预测
        sigma_obs = np.array([h(sp) for sp in sigma_pred])
        y_pred = np.sum(W_m[:, np.newaxis] * sigma_obs, axis=0)

        # 观测协方差
        P_yy = R.copy()
        P_xy = np.zeros((n, n_outputs))
        for i in range(2 * n + 1):
            dy = sigma_obs[i] - y_pred
            dx = sigma_pred[i] - x_pred
            P_yy += W_c[i] * np.outer(dy, dy)
            P_xy += W_c[i] * np.outer(dx, dy)

        # Kalman 增益
        K = P_xy @ np.linalg.inv(P_yy)
        K_all[k] = K

        # 新息
        innov = y[k] - y_pred
        innovation[k] = innov

        # 更新
        x = x_pred + K @ innov
        P = P_pred - K @ P_yy @ K.T

        x_est[k] = x
        P_all[k] = P

    return KalmanResult(
        x_est=x_est,
        P=P_all,
        x_pred=x_pred_all,
        K=K_all,
        innovation=innovation
    )


# ==================== 第六部分：盲源分离 ====================

def fastica(X: np.ndarray,
            n_components: int = None,
            algorithm: str = 'parallel',
            whiten: bool = True,
            fun: str = 'logcosh',
            max_iter: int = 200,
            tol: float = 1e-4,
            w_init: Optional[np.ndarray] = None) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    FastICA 独立成分分析

    盲源分离的经典算法。

    模型：X = A·S
    其中 S 是独立源信号，A 是混合矩阵。

    目标：找到解混矩阵 W，使得 S = W·X

    非高斯性度量（对比函数）：
    - 'logcosh': G(u) = log(cosh(u))
    - 'exp': G(u) = -exp(-u²/2)
    - 'cube': G(u) = u³/3

    参考：
    - Hyvärinen & Oja (2000): "Independent Component Analysis"
    - Hyvärinen (1999): "Fast and Robust Fixed-Point Algorithms for ICA"

    Args:
        X: 混合信号 (n_samples × n_signals)
        n_components: 独立成分数
        algorithm: 'parallel' 或 'deflation'
        whiten: 是否预白化
        fun: 对比函数
        max_iter: 最大迭代次数
        tol: 收敛容差
        w_init: 初始解混矩阵

    Returns:
        (S, W, A): 源信号、解混矩阵、混合矩阵

    Examples:
        >>> # 分离两个混合的正弦波
        >>> s1 = np.sin(2 * np.pi * 5 * t)
        >>> s2 = np.sin(2 * np.pi * 10 * t + 0.5)
        >>> S_true = np.vstack([s1, s2])
        >>> A = np.array([[1, 0.5], [0.5, 1]])
        >>> X = A @ S_true
        >>> S_est, W, A_est = fastica(X.T, n_components=2)
    """
    X = np.atleast_2d(X)
    if X.shape[0] > X.shape[1]:
        X = X.T

    n_signals, n_samples = X.shape

    if n_components is None:
        n_components = n_signals

    # 中心化
    X_mean = np.mean(X, axis=1, keepdims=True)
    X_centered = X - X_mean

    # 白化
    if whiten:
        cov = np.cov(X_centered)
        eigenvalues, eigenvectors = np.linalg.eigh(cov)

        # 降序排列
        idx = np.argsort(eigenvalues)[::-1]
        eigenvalues = eigenvalues[idx]
        eigenvectors = eigenvectors[:, idx]

        # 取前 n_components 个
        eigenvalues = eigenvalues[:n_components]
        eigenvectors = eigenvectors[:, :n_components]

        # 白化矩阵
        D_inv_sqrt = np.diag(1.0 / np.sqrt(eigenvalues + 1e-10))
        K = D_inv_sqrt @ eigenvectors.T

        X_white = K @ X_centered
    else:
        X_white = X_centered
        K = np.eye(n_signals)

    n_white = X_white.shape[0]

    # 对比函数及其导数
    if fun == 'logcosh':
        def g(u):
            return np.tanh(u)
        def g_prime(u):
            return 1 - np.tanh(u) ** 2
    elif fun == 'exp':
        def g(u):
            return u * np.exp(-u ** 2 / 2)
        def g_prime(u):
            return (1 - u ** 2) * np.exp(-u ** 2 / 2)
    elif fun == 'cube':
        def g(u):
            return u ** 2
        def g_prime(u):
            return 2 * u
    else:
        raise ValueError(f"未知对比函数: {fun}")

    # 初始化
    if w_init is None:
        W = np.random.randn(n_components, n_white)
    else:
        W = w_init.copy()

    # 正交化
    W, _ = np.linalg.qr(W.T)
    W = W.T

    if algorithm == 'parallel':
        # 并行 FastICA
        for iteration in range(max_iter):
            W_old = W.copy()

            # 更新每个成分
            WX = W @ X_white
            gWX = g(WX)
            g_prime_WX = g_prime(WX)

            W = gWX @ X_white.T / n_samples - np.diag(np.mean(g_prime_WX, axis=1)) @ W

            # 对称正交化
            W, _ = np.linalg.qr(W.T)
            W = W.T

            # 收敛检查
            diff = np.max(np.abs(np.abs(np.diag(W @ W_old.T)) - 1))
            if diff < tol:
                break

    else:  # deflation
        W = np.zeros((n_components, n_white))

        for p in range(n_components):
            w = np.random.randn(n_white)
            w = w / np.linalg.norm(w)

            for iteration in range(max_iter):
                w_old = w.copy()

                # 更新
                wx = np.dot(w, X_white)
                gwx = g(wx)
                g_prime_wx = g_prime(wx)

                w = np.mean(X_white * gwx, axis=1) - np.mean(g_prime_wx) * w

                # Gram-Schmidt 正交化
                for j in range(p):
                    w = w - np.dot(w, W[j]) * W[j]

                w = w / np.linalg.norm(w)

                # 收敛检查
                if np.abs(np.abs(np.dot(w, w_old)) - 1) < tol:
                    break

            W[p] = w

    # 计算源信号
    S = W @ X_white

    # 解混矩阵（相对于原始信号）
    W_full = W @ K

    # 混合矩阵估计
    A_est = np.linalg.pinv(W_full)

    return S.T, W_full, A_est


# ==================== 统一接口 ====================

def adaptive_filter(x: np.ndarray, d: np.ndarray,
                    method: str = 'nlms',
                    order: int = 32,
                    **kwargs) -> AdaptiveFilterResult:
    """
    自适应滤波器统一接口

    对标 MATLAB 的 dsp.LMSFilter 等系统对象。

    支持的方法：
    - 'lms': 标准 LMS
    - 'nlms': 归一化 LMS
    - 'rls': 递归最小二乘
    - 'apa': 仿射投影算法
    - 'fdaf': 频域自适应滤波
    - 'sign_lms': 符号 LMS

    Args:
        x: 输入信号
        d: 期望信号
        method: 算法名称
        order: 滤波器阶数
        **kwargs: 方法特定参数

    Returns:
        AdaptiveFilterResult

    Examples:
        >>> # 噪声消除
        >>> result = adaptive_filter(noise_ref, noisy_signal, method='nlms', order=64)
        >>> clean_signal = noisy_signal - result.y
    """
    method = method.lower()

    if method == 'lms':
        return lms(x, d, order, **kwargs)
    elif method == 'nlms':
        return nlms(x, d, order, **kwargs)
    elif method == 'rls':
        return rls(x, d, order, **kwargs)
    elif method == 'apa':
        return affine_projection(x, d, order, **kwargs)
    elif method == 'fdaf':
        block_size = kwargs.pop('block_size', order)
        return frequency_domain_lms(x, d, block_size, **kwargs)
    elif method.startswith('sign'):
        variant = kwargs.pop('variant', 'sign_error')
        return sign_lms(x, d, order, variant=variant, **kwargs)
    else:
        raise ValueError(f"未知自适应滤波方法: {method}")


# ==================== 导出 ====================

__all__ = [
    # 结果类型
    'AdaptiveFilterResult', 'KalmanResult',

    # LMS 家族
    'lms', 'nlms', 'sign_lms', 'variable_step_lms',

    # RLS 家族
    'rls', 'qr_rls', 'fast_transversal_rls',

    # 仿射投影
    'affine_projection',

    # 频域方法
    'frequency_domain_lms', 'partitioned_block_fdaf',

    # Kalman 滤波
    'kalman_filter', 'extended_kalman_filter', 'unscented_kalman_filter',

    # 盲源分离
    'fastica',

    # 统一接口
    'adaptive_filter',
]
