"""
HaLa 深度学习 - 激活函数

提供各种神经网络激活函数，包含前向计算和导数。
"""

from typing import Union, Optional
import numpy as np

ArrayLike = Union[np.ndarray, list, float]


def _tensor_type():
    try:
        from hala.dl.autograd import Tensor
    except Exception:
        return None
    return Tensor


def _is_tensor(value) -> bool:
    tensor_cls = _tensor_type()
    return tensor_cls is not None and isinstance(value, tensor_cls)


def _as_array(value: ArrayLike) -> np.ndarray:
    if _is_tensor(value):
        return value.data
    return np.asarray(value)


# ==================== 基础激活函数 ====================

def relu(x: ArrayLike, inplace: bool = False) -> np.ndarray:
    """
    ReLU 激活函数: max(0, x)

    Args:
        x: 输入
        inplace: 是否原地操作

    Returns:
        激活后的值
    """
    if _is_tensor(x):
        return x.relu()
    x = np.asarray(x, dtype=np.float64)
    if inplace:
        x[x < 0] = 0
        return x
    return np.maximum(0, x)


def relu_derivative(x: ArrayLike) -> np.ndarray:
    """ReLU 导数"""
    return (_as_array(x) > 0).astype(np.float64)


def leaky_relu(x: ArrayLike, alpha: float = 0.01) -> np.ndarray:
    """
    Leaky ReLU: max(alpha*x, x)

    Args:
        x: 输入
        alpha: 负值斜率
    """
    if _is_tensor(x):
        return x.relu() - (-alpha * x).relu()
    x = np.asarray(x, dtype=np.float64)
    return np.where(x > 0, x, alpha * x)


def leaky_relu_derivative(x: ArrayLike, alpha: float = 0.01) -> np.ndarray:
    """Leaky ReLU 导数"""
    x = np.asarray(x)
    return np.where(x > 0, 1.0, alpha)


def prelu(x: ArrayLike, alpha: ArrayLike = 0.25) -> np.ndarray:
    """
    PReLU (Parametric ReLU)

    f(x) = x if x > 0 else alpha * x
    alpha 是可学习参数（每通道或标量）。

    Args:
        x: 输入
        alpha: 可学习负值斜率
    """
    x = np.asarray(x, dtype=np.float64)
    alpha = np.asarray(alpha, dtype=np.float64)
    return np.where(x > 0, x, alpha * x)


def prelu_derivative(x: ArrayLike, alpha: ArrayLike = 0.25):
    """
    PReLU 导数

    Returns:
        (dx, dalpha): 对输入和对 alpha 的梯度
    """
    x = np.asarray(x, dtype=np.float64)
    alpha = np.asarray(alpha, dtype=np.float64)
    dx = np.where(x > 0, 1.0, alpha)
    dalpha = np.where(x > 0, 0.0, x)
    return dx, dalpha


def elu(x: ArrayLike, alpha: float = 1.0) -> np.ndarray:
    """
    ELU 激活函数

    f(x) = x if x > 0 else alpha * (exp(x) - 1)
    """
    x = np.asarray(x, dtype=np.float64)
    return np.where(x > 0, x, alpha * (np.exp(x) - 1))


def elu_derivative(x: ArrayLike, alpha: float = 1.0) -> np.ndarray:
    """ELU 导数"""
    x = np.asarray(x, dtype=np.float64)
    return np.where(x > 0, 1.0, alpha * np.exp(x))


def selu(x: ArrayLike) -> np.ndarray:
    """
    SELU (Scaled ELU) 激活函数

    自归一化激活函数，保持均值和方差稳定。
    """
    alpha = 1.6732632423543772848170429916717
    scale = 1.0507009873554804934193349852946
    x = np.asarray(x, dtype=np.float64)
    return scale * np.where(x > 0, x, alpha * (np.exp(x) - 1))


def selu_derivative(x: ArrayLike) -> np.ndarray:
    """SELU 导数"""
    alpha = 1.6732632423543772848170429916717
    scale = 1.0507009873554804934193349852946
    x = np.asarray(x, dtype=np.float64)
    return scale * np.where(x > 0, 1.0, alpha * np.exp(x))


# ==================== Sigmoid 族 ====================

def sigmoid(x: ArrayLike) -> np.ndarray:
    """
    Sigmoid 激活函数: 1 / (1 + exp(-x))

    使用数值稳定实现。
    """
    if _is_tensor(x):
        return x.sigmoid()
    x = np.asarray(x, dtype=np.float64)
    return np.where(
        x >= 0,
        1 / (1 + np.exp(-x)),
        np.exp(x) / (1 + np.exp(x))
    )


def sigmoid_derivative(x: ArrayLike) -> np.ndarray:
    """Sigmoid 导数: sigma(x) * (1 - sigma(x))"""
    s = sigmoid(x)
    return s * (1 - s)


def hardsigmoid(x: ArrayLike) -> np.ndarray:
    """
    Hard Sigmoid: 分段线性近似 sigmoid

    f(x) = clip(x/6 + 0.5, 0, 1)
    """
    x = np.asarray(x, dtype=np.float64)
    return np.clip(x / 6.0 + 0.5, 0.0, 1.0)


def hardsigmoid_derivative(x: ArrayLike) -> np.ndarray:
    """Hard Sigmoid 导数"""
    x = np.asarray(x, dtype=np.float64)
    return np.where((x > -3.0) & (x < 3.0), 1.0 / 6.0, 0.0)


def tanh(x: ArrayLike) -> np.ndarray:
    """Tanh 激活函数"""
    if _is_tensor(x):
        return x.tanh()
    return np.tanh(np.asarray(x, dtype=np.float64))


def tanh_derivative(x: ArrayLike) -> np.ndarray:
    """Tanh 导数: 1 - tanh(x)^2"""
    return 1.0 - np.tanh(np.asarray(x, dtype=np.float64)) ** 2


def hardtanh(x: ArrayLike, min_val: float = -1.0, max_val: float = 1.0) -> np.ndarray:
    """
    Hard Tanh: 分段线性近似 tanh

    f(x) = clip(x, min_val, max_val)
    """
    if _is_tensor(x):
        from hala.dl.autograd import clamp

        return clamp(x, min_val=min_val, max_val=max_val)
    x = np.asarray(x, dtype=np.float64)
    return np.clip(x, min_val, max_val)


def hardtanh_derivative(x: ArrayLike, min_val: float = -1.0, max_val: float = 1.0) -> np.ndarray:
    """Hard Tanh 导数"""
    x = np.asarray(x, dtype=np.float64)
    return np.where((x >= min_val) & (x <= max_val), 1.0, 0.0)


# ==================== Softmax 族 ====================

def softmax(x: ArrayLike, axis: int = -1) -> np.ndarray:
    """
    Softmax 激活函数

    Args:
        x: 输入
        axis: 计算轴

    Returns:
        概率分布
    """
    if _is_tensor(x):
        return x.softmax(axis)
    x = np.asarray(x, dtype=np.float64)
    x_max = np.max(x, axis=axis, keepdims=True)
    exp_x = np.exp(x - x_max)
    return exp_x / np.sum(exp_x, axis=axis, keepdims=True)


def softmax_jacobian(s: np.ndarray) -> np.ndarray:
    """
    Softmax 雅可比矩阵（单样本）

    J[i,j] = s[i]*(delta_ij - s[j])

    Args:
        s: softmax 输出向量 (n,)

    Returns:
        雅可比矩阵 (n, n)
    """
    s = np.asarray(s).flatten()
    return np.diag(s) - np.outer(s, s)


def log_softmax(x: ArrayLike, axis: int = -1) -> np.ndarray:
    """
    Log-Softmax: log(softmax(x))

    数值稳定实现，避免先计算 softmax 再取 log。
    """
    if _is_tensor(x):
        return x.log_softmax(axis)
    x = np.asarray(x, dtype=np.float64)
    x_max = np.max(x, axis=axis, keepdims=True)
    log_sum_exp = np.log(np.sum(np.exp(x - x_max), axis=axis, keepdims=True))
    return x - x_max - log_sum_exp


def log_softmax_derivative(x: ArrayLike, axis: int = -1) -> np.ndarray:
    """Log-Softmax 导数: 1 - softmax(x)"""
    return 1.0 - softmax(x, axis)


# ==================== 平滑激活函数 ====================

def softplus(x: ArrayLike, beta: float = 1.0, threshold: float = 20.0) -> np.ndarray:
    """
    Softplus 激活函数: (1/beta) * log(1 + exp(beta * x))

    ReLU 的平滑近似。

    Args:
        x: 输入
        beta: 缩放因子
        threshold: 超过此值时退化为线性（数值稳定）
    """
    x = np.asarray(x, dtype=np.float64)
    bx = beta * x
    return np.where(bx > threshold, x, np.log1p(np.exp(bx)) / beta)


def softplus_derivative(x: ArrayLike, beta: float = 1.0) -> np.ndarray:
    """Softplus 导数: sigmoid(beta * x)"""
    return sigmoid(beta * np.asarray(x, dtype=np.float64))


def mish(x: ArrayLike) -> np.ndarray:
    """
    Mish 激活函数: x * tanh(softplus(x))

    自正则化非单调激活函数，在多种任务上优于 ReLU 和 Swish。
    """
    x = np.asarray(x, dtype=np.float64)
    sp = softplus(x)
    return x * np.tanh(sp)


def mish_derivative(x: ArrayLike) -> np.ndarray:
    """
    Mish 导数

    d/dx [x * tanh(softplus(x))]
    = tanh(sp) + x * sech^2(sp) * sigmoid(x)
    其中 sp = softplus(x)
    """
    x = np.asarray(x, dtype=np.float64)
    sp = softplus(x)
    tanh_sp = np.tanh(sp)
    sig_x = sigmoid(x)
    sech2_sp = 1.0 - tanh_sp ** 2
    return tanh_sp + x * sech2_sp * sig_x


def swish(x: ArrayLike, beta: float = 1.0) -> np.ndarray:
    """
    Swish (SiLU) 激活函数: x * sigmoid(beta * x)

    当 beta=1 时等价于 SiLU。
    """
    x = np.asarray(x, dtype=np.float64)
    return x * sigmoid(beta * x)


def swish_derivative(x: ArrayLike, beta: float = 1.0) -> np.ndarray:
    """
    Swish 导数

    d/dx [x * sigma(bx)] = sigma(bx) + bx * sigma(bx) * (1 - sigma(bx))
    """
    x = np.asarray(x, dtype=np.float64)
    sig = sigmoid(beta * x)
    return sig + beta * x * sig * (1.0 - sig)


def silu(x: ArrayLike) -> np.ndarray:
    """SiLU (Sigmoid Linear Unit): swish with beta=1"""
    return swish(x, beta=1.0)


def silu_derivative(x: ArrayLike) -> np.ndarray:
    """SiLU 导数"""
    return swish_derivative(x, beta=1.0)


def hardswish(x: ArrayLike) -> np.ndarray:
    """
    Hard Swish: x * hardsigmoid(x)

    Swish 的高效分段线性近似，用于 MobileNetV3。
    """
    x = np.asarray(x, dtype=np.float64)
    return x * hardsigmoid(x)


def hardswish_derivative(x: ArrayLike) -> np.ndarray:
    """
    Hard Swish 导数

    分段:
    - x < -3: 0
    - -3 <= x <= 3: x/3 + 0.5
    - x > 3: 1
    """
    x = np.asarray(x, dtype=np.float64)
    return np.where(
        x <= -3.0, 0.0,
        np.where(x >= 3.0, 1.0, x / 3.0 + 0.5)
    )


# ==================== GELU ====================

def gelu(x: ArrayLike, approximate: str = 'tanh') -> np.ndarray:
    """
    GELU (Gaussian Error Linear Unit) 激活函数

    精确公式: x * Phi(x)，其中 Phi 是标准正态 CDF
    近似公式: 0.5 * x * (1 + tanh(sqrt(2/pi) * (x + 0.044715 * x^3)))

    Args:
        x: 输入
        approximate: 'tanh' 使用 tanh 近似，'none' 使用精确公式
    """
    x = np.asarray(x, dtype=np.float64)
    if approximate == 'tanh':
        return 0.5 * x * (1 + np.tanh(np.sqrt(2 / np.pi) * (x + 0.044715 * x ** 3)))
    else:
        # 使用 math.erf (通过 numpy vectorize)
        from math import erf as _erf
        erf_vec = np.vectorize(_erf)
        return 0.5 * x * (1 + erf_vec(x / np.sqrt(2)))


def gelu_derivative(x: ArrayLike, approximate: str = 'tanh') -> np.ndarray:
    """
    GELU 导数

    使用 tanh 近似的导数:
    d/dx = 0.5 * (1 + tanh(c*(x + 0.044715*x^3)))
         + 0.5 * x * sech^2(c*(x + 0.044715*x^3)) * c * (1 + 0.134145*x^2)
    """
    x = np.asarray(x, dtype=np.float64)
    c = np.sqrt(2 / np.pi)
    inner = c * (x + 0.044715 * x ** 3)
    tanh_val = np.tanh(inner)
    sech2 = 1.0 - tanh_val ** 2
    cdf_approx = 0.5 * (1 + tanh_val)
    pdf_approx = 0.5 * c * (1 + 3 * 0.044715 * x ** 2) * sech2
    return cdf_approx + x * pdf_approx


# ==================== 激活函数类 ====================

class Activation:
    """激活函数类，用于层中"""

    ACTIVATIONS = {
        'relu': relu,
        'leaky_relu': leaky_relu,
        'prelu': prelu,
        'elu': elu,
        'selu': selu,
        'sigmoid': sigmoid,
        'hardsigmoid': hardsigmoid,
        'tanh': tanh,
        'hardtanh': hardtanh,
        'softmax': softmax,
        'log_softmax': log_softmax,
        'softplus': softplus,
        'swish': swish,
        'silu': silu,
        'hardswish': hardswish,
        'gelu': gelu,
        'mish': mish,
        'linear': lambda x: np.asarray(x, dtype=np.float64),
        None: lambda x: np.asarray(x, dtype=np.float64),
    }

    DERIVATIVES = {
        'relu': relu_derivative,
        'leaky_relu': leaky_relu_derivative,
        'elu': elu_derivative,
        'selu': selu_derivative,
        'sigmoid': sigmoid_derivative,
        'hardsigmoid': hardsigmoid_derivative,
        'tanh': tanh_derivative,
        'hardtanh': hardtanh_derivative,
        'softplus': softplus_derivative,
        'swish': swish_derivative,
        'silu': silu_derivative,
        'hardswish': hardswish_derivative,
        'gelu': gelu_derivative,
        'mish': mish_derivative,
        'linear': lambda x: np.ones_like(np.asarray(x)),
        None: lambda x: np.ones_like(np.asarray(x)),
    }

    def __init__(self, name: str = 'relu'):
        self.name = name
        if name not in self.ACTIVATIONS:
            raise ValueError(f"Unknown activation: {name}. "
                             f"Available: {list(self.ACTIVATIONS.keys())}")
        self._fn = self.ACTIVATIONS[name]

    def __call__(self, x: ArrayLike, training: bool = True) -> np.ndarray:
        del training
        if _is_tensor(x):
            if self.name == 'relu':
                return x.relu()
            if self.name == 'sigmoid':
                return x.sigmoid()
            if self.name == 'tanh':
                return x.tanh()
            if self.name == 'softmax':
                return x.softmax()

            tensor_cls = _tensor_type()
            return tensor_cls(self._fn(x.data), requires_grad=x.requires_grad)
        return self._fn(x)

    def derivative(self, x: ArrayLike) -> np.ndarray:
        """计算激活函数的导数"""
        x = np.asarray(_as_array(x), dtype=np.float64)

        if self.name in self.DERIVATIVES:
            return self.DERIVATIVES[self.name](x)

        # PReLU 特殊处理（返回 dx 部分）
        if self.name == 'prelu':
            dx, _ = prelu_derivative(x)
            return dx

        # softmax / log_softmax 不适合逐元素导数，使用数值微分
        eps = 1e-7
        return (self._fn(x + eps) - self._fn(x - eps)) / (2 * eps)


# ==================== 导出 ====================

__all__ = [
    # 基础激活
    'relu', 'relu_derivative',
    'leaky_relu', 'leaky_relu_derivative',
    'prelu', 'prelu_derivative',
    'elu', 'elu_derivative',
    'selu', 'selu_derivative',

    # Sigmoid 族
    'sigmoid', 'sigmoid_derivative',
    'hardsigmoid', 'hardsigmoid_derivative',
    'tanh', 'tanh_derivative',
    'hardtanh', 'hardtanh_derivative',

    # Softmax 族
    'softmax', 'softmax_jacobian',
    'log_softmax', 'log_softmax_derivative',

    # 平滑激活
    'softplus', 'softplus_derivative',
    'mish', 'mish_derivative',
    'swish', 'swish_derivative',
    'silu', 'silu_derivative',
    'hardswish', 'hardswish_derivative',

    # GELU
    'gelu', 'gelu_derivative',

    # 类
    'Activation',
]
