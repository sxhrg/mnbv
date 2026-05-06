"""
HaLa 自动微分系统

提供类似 PyTorch 的自动微分功能。

核心概念：
- Tensor: 带梯度追踪的张量
- 计算图: 动态构建，自动反向传播
- 梯度累积: 支持多路径梯度

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Set


class Tensor:
    """
    自动微分张量

    支持自动梯度计算的张量类。

    Args:
        data: 数据（numpy数组或标量）
        requires_grad: 是否需要计算梯度
        dtype: 数据类型

    Examples:
        >>> x = Tensor([1., 2., 3.], requires_grad=True)
        >>> y = x * 2
        >>> z = y.sum()
        >>> z.backward()
        >>> print(x.grad)  # [2., 2., 2.]
    """

    def __init__(self, data: Union[np.ndarray, list, float, int],
                 requires_grad: bool = False, dtype=None):
        if isinstance(data, Tensor):
            data = data.data

        if dtype is None:
            dtype = np.float32

        self.data = np.array(data, dtype=dtype)
        self.requires_grad = requires_grad
        self.grad = None
        self._grad_fn = None
        self._prev = set()
        self._backward_hooks = []

    @property
    def shape(self) -> Tuple:
        return self.data.shape

    @property
    def ndim(self) -> int:
        return self.data.ndim

    @property
    def size(self) -> int:
        return self.data.size

    @property
    def dtype(self):
        return self.data.dtype

    @property
    def T(self) -> 'Tensor':
        return self.transpose()

    def __repr__(self) -> str:
        return f"Tensor({self.data}, requires_grad={self.requires_grad})"

    def __len__(self) -> int:
        return len(self.data)

    def __getitem__(self, key) -> 'Tensor':
        out = Tensor(self.data[key], requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                grad = np.zeros_like(self.data)
                grad[key] = out.grad
                self.grad += grad

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def __setitem__(self, key, value):
        if isinstance(value, Tensor):
            value = value.data
        self.data[key] = value

    # ==================== 基本运算 ====================

    def __neg__(self) -> 'Tensor':
        out = Tensor(-self.data, requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                self.grad += -out.grad

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def __add__(self, other: Union['Tensor', float, int]) -> 'Tensor':
        other = other if isinstance(other, Tensor) else Tensor(other)
        out = Tensor(self.data + other.data,
                     requires_grad=self.requires_grad or other.requires_grad)

        if out.requires_grad:
            def _backward():
                if self.requires_grad:
                    if self.grad is None:
                        self.grad = np.zeros_like(self.data)
                    grad = out.grad
                    # 处理广播
                    if grad.shape != self.data.shape:
                        grad = _reduce_grad(grad, self.data.shape)
                    self.grad += grad

                if other.requires_grad:
                    if other.grad is None:
                        other.grad = np.zeros_like(other.data)
                    grad = out.grad
                    if grad.shape != other.data.shape:
                        grad = _reduce_grad(grad, other.data.shape)
                    other.grad += grad

            out._grad_fn = _backward
            out._prev = {self, other}

        return out

    def __radd__(self, other) -> 'Tensor':
        return self.__add__(other)

    def __sub__(self, other: Union['Tensor', float, int]) -> 'Tensor':
        other = other if isinstance(other, Tensor) else Tensor(other)
        out = Tensor(self.data - other.data,
                     requires_grad=self.requires_grad or other.requires_grad)

        if out.requires_grad:
            def _backward():
                if self.requires_grad:
                    if self.grad is None:
                        self.grad = np.zeros_like(self.data)
                    grad = out.grad
                    if grad.shape != self.data.shape:
                        grad = _reduce_grad(grad, self.data.shape)
                    self.grad += grad

                if other.requires_grad:
                    if other.grad is None:
                        other.grad = np.zeros_like(other.data)
                    grad = -out.grad
                    if grad.shape != other.data.shape:
                        grad = _reduce_grad(grad, other.data.shape)
                    other.grad += grad

            out._grad_fn = _backward
            out._prev = {self, other}

        return out

    def __rsub__(self, other) -> 'Tensor':
        return Tensor(other).__sub__(self)

    def __mul__(self, other: Union['Tensor', float, int]) -> 'Tensor':
        other = other if isinstance(other, Tensor) else Tensor(other)
        out = Tensor(self.data * other.data,
                     requires_grad=self.requires_grad or other.requires_grad)

        if out.requires_grad:
            def _backward():
                if self.requires_grad:
                    if self.grad is None:
                        self.grad = np.zeros_like(self.data)
                    grad = out.grad * other.data
                    if grad.shape != self.data.shape:
                        grad = _reduce_grad(grad, self.data.shape)
                    self.grad += grad

                if other.requires_grad:
                    if other.grad is None:
                        other.grad = np.zeros_like(other.data)
                    grad = out.grad * self.data
                    if grad.shape != other.data.shape:
                        grad = _reduce_grad(grad, other.data.shape)
                    other.grad += grad

            out._grad_fn = _backward
            out._prev = {self, other}

        return out

    def __rmul__(self, other) -> 'Tensor':
        return self.__mul__(other)

    def __truediv__(self, other: Union['Tensor', float, int]) -> 'Tensor':
        other = other if isinstance(other, Tensor) else Tensor(other)
        out = Tensor(self.data / other.data,
                     requires_grad=self.requires_grad or other.requires_grad)

        if out.requires_grad:
            def _backward():
                if self.requires_grad:
                    if self.grad is None:
                        self.grad = np.zeros_like(self.data)
                    grad = out.grad / other.data
                    if grad.shape != self.data.shape:
                        grad = _reduce_grad(grad, self.data.shape)
                    self.grad += grad

                if other.requires_grad:
                    if other.grad is None:
                        other.grad = np.zeros_like(other.data)
                    grad = -out.grad * self.data / (other.data ** 2)
                    if grad.shape != other.data.shape:
                        grad = _reduce_grad(grad, other.data.shape)
                    other.grad += grad

            out._grad_fn = _backward
            out._prev = {self, other}

        return out

    def __rtruediv__(self, other) -> 'Tensor':
        return Tensor(other).__truediv__(self)

    def __pow__(self, power: Union['Tensor', float, int]) -> 'Tensor':
        power_val = power.data if isinstance(power, Tensor) else power
        out = Tensor(self.data ** power_val, requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                self.grad += out.grad * power_val * (self.data ** (power_val - 1))

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def __matmul__(self, other: 'Tensor') -> 'Tensor':
        other = other if isinstance(other, Tensor) else Tensor(other)
        out = Tensor(self.data @ other.data,
                     requires_grad=self.requires_grad or other.requires_grad)

        if out.requires_grad:
            def _backward():
                if self.requires_grad:
                    if self.grad is None:
                        self.grad = np.zeros_like(self.data)
                    if out.grad.ndim == 1:
                        self.grad += np.outer(out.grad, other.data)
                    else:
                        self.grad += out.grad @ other.data.T

                if other.requires_grad:
                    if other.grad is None:
                        other.grad = np.zeros_like(other.data)
                    if out.grad.ndim == 1:
                        other.grad += np.outer(self.data, out.grad)
                    else:
                        other.grad += self.data.T @ out.grad

            out._grad_fn = _backward
            out._prev = {self, other}

        return out

    def __rmatmul__(self, other) -> 'Tensor':
        return Tensor(other).__matmul__(self)

    # ==================== 形状操作 ====================

    def reshape(self, *shape) -> 'Tensor':
        """重塑张量"""
        if len(shape) == 1 and isinstance(shape[0], (tuple, list)):
            shape = shape[0]

        out = Tensor(self.data.reshape(shape), requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                self.grad += out.grad.reshape(self.data.shape)

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def transpose(self, *axes) -> 'Tensor':
        """转置张量"""
        if len(axes) == 0:
            axes = None
        elif len(axes) == 1 and isinstance(axes[0], (tuple, list)):
            axes = axes[0]

        out = Tensor(np.transpose(self.data, axes), requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                if axes is None:
                    self.grad += np.transpose(out.grad)
                else:
                    inv_axes = np.argsort(axes)
                    self.grad += np.transpose(out.grad, inv_axes)

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def flatten(self, start_dim: int = 0, end_dim: int = -1) -> 'Tensor':
        """展平张量"""
        shape = list(self.shape)
        if end_dim < 0:
            end_dim = len(shape) + end_dim

        new_shape = shape[:start_dim] + [-1] + shape[end_dim + 1:]
        return self.reshape(new_shape)

    def squeeze(self, dim: int = None) -> 'Tensor':
        """压缩维度"""
        out = Tensor(np.squeeze(self.data, axis=dim), requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                self.grad += out.grad.reshape(self.data.shape)

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def unsqueeze(self, dim: int) -> 'Tensor':
        """扩展维度"""
        out = Tensor(np.expand_dims(self.data, axis=dim), requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                self.grad += np.squeeze(out.grad, axis=dim)

            out._grad_fn = _backward
            out._prev = {self}

        return out

    # ==================== 归约操作 ====================

    def sum(self, dim: int = None, keepdim: bool = False) -> 'Tensor':
        """求和"""
        out = Tensor(np.sum(self.data, axis=dim, keepdims=keepdim),
                     requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                grad = out.grad
                if not keepdim and dim is not None:
                    grad = np.expand_dims(grad, axis=dim)
                self.grad += np.broadcast_to(grad, self.data.shape)

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def mean(self, dim: int = None, keepdim: bool = False) -> 'Tensor':
        """求均值"""
        out = Tensor(np.mean(self.data, axis=dim, keepdims=keepdim),
                     requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                grad = out.grad
                if not keepdim and dim is not None:
                    grad = np.expand_dims(grad, axis=dim)
                n = self.data.size if dim is None else self.data.shape[dim]
                self.grad += np.broadcast_to(grad, self.data.shape) / n

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def var(self, dim: int = None, keepdim: bool = False, unbiased: bool = True) -> 'Tensor':
        """求方差"""
        mean = np.mean(self.data, axis=dim, keepdims=True)
        n = self.data.size if dim is None else self.data.shape[dim]
        divisor = n - 1 if unbiased else n
        var = np.sum((self.data - mean) ** 2, axis=dim, keepdims=keepdim) / divisor

        out = Tensor(var, requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                grad = out.grad
                if not keepdim and dim is not None:
                    grad = np.expand_dims(grad, axis=dim)
                    mean_expanded = np.mean(self.data, axis=dim, keepdims=True)
                else:
                    mean_expanded = mean
                self.grad += 2 * (self.data - mean_expanded) * grad / divisor

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def std(self, dim: int = None, keepdim: bool = False, unbiased: bool = True) -> 'Tensor':
        """求标准差"""
        return self.var(dim, keepdim, unbiased) ** 0.5

    def max(self, dim: int = None, keepdim: bool = False) -> 'Tensor':
        """求最大值"""
        if dim is None:
            out = Tensor(np.max(self.data), requires_grad=self.requires_grad)
            if self.requires_grad:
                def _backward():
                    if self.grad is None:
                        self.grad = np.zeros_like(self.data)
                    mask = (self.data == np.max(self.data)).astype(float)
                    self.grad += out.grad * mask / np.sum(mask)

                out._grad_fn = _backward
                out._prev = {self}
        else:
            out = Tensor(np.max(self.data, axis=dim, keepdims=keepdim),
                         requires_grad=self.requires_grad)
            if self.requires_grad:
                def _backward():
                    if self.grad is None:
                        self.grad = np.zeros_like(self.data)
                    max_vals = np.max(self.data, axis=dim, keepdims=True)
                    mask = (self.data == max_vals).astype(float)
                    mask = mask / np.sum(mask, axis=dim, keepdims=True)
                    grad = out.grad
                    if not keepdim:
                        grad = np.expand_dims(grad, axis=dim)
                    self.grad += grad * mask

                out._grad_fn = _backward
                out._prev = {self}

        return out

    def min(self, dim: int = None, keepdim: bool = False) -> 'Tensor':
        """求最小值"""
        return -(-self).max(dim, keepdim)

    # ==================== 激活函数 ====================

    def relu(self) -> 'Tensor':
        """ReLU激活"""
        out = Tensor(np.maximum(0, self.data), requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                self.grad += out.grad * (self.data > 0).astype(float)

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def sigmoid(self) -> 'Tensor':
        """Sigmoid激活"""
        sig = 1 / (1 + np.exp(-np.clip(self.data, -500, 500)))
        out = Tensor(sig, requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                self.grad += out.grad * out.data * (1 - out.data)

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def tanh(self) -> 'Tensor':
        """Tanh激活"""
        out = Tensor(np.tanh(self.data), requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                self.grad += out.grad * (1 - out.data ** 2)

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def softmax(self, dim: int = -1) -> 'Tensor':
        """Softmax激活"""
        exp_x = np.exp(self.data - np.max(self.data, axis=dim, keepdims=True))
        softmax_out = exp_x / np.sum(exp_x, axis=dim, keepdims=True)
        out = Tensor(softmax_out, requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                s = out.data
                # 雅可比向量积
                self.grad += out.grad * s - s * np.sum(out.grad * s, axis=dim, keepdims=True)

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def log_softmax(self, dim: int = -1) -> 'Tensor':
        """Log-Softmax"""
        max_val = np.max(self.data, axis=dim, keepdims=True)
        log_sum_exp = np.log(np.sum(np.exp(self.data - max_val), axis=dim, keepdims=True))
        log_softmax_out = self.data - max_val - log_sum_exp
        out = Tensor(log_softmax_out, requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                softmax_out = np.exp(out.data)
                self.grad += out.grad - softmax_out * np.sum(out.grad, axis=dim, keepdims=True)

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def gelu(self) -> 'Tensor':
        """GELU激活"""
        cdf = 0.5 * (1 + np.tanh(np.sqrt(2 / np.pi) * (self.data + 0.044715 * self.data ** 3)))
        out = Tensor(self.data * cdf, requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                x = self.data
                c = np.sqrt(2 / np.pi)
                tanh_arg = c * (x + 0.044715 * x ** 3)
                tanh_val = np.tanh(tanh_arg)
                sech2 = 1 - tanh_val ** 2
                grad_cdf = 0.5 * c * (1 + 0.134145 * x ** 2) * sech2
                self.grad += out.grad * (cdf + x * grad_cdf)

            out._grad_fn = _backward
            out._prev = {self}

        return out

    # ==================== 数学函数 ====================

    def exp(self) -> 'Tensor':
        """指数"""
        out = Tensor(np.exp(self.data), requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                self.grad += out.grad * out.data

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def log(self) -> 'Tensor':
        """对数"""
        out = Tensor(np.log(self.data + 1e-10), requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                self.grad += out.grad / (self.data + 1e-10)

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def sqrt(self) -> 'Tensor':
        """平方根"""
        out = Tensor(np.sqrt(self.data), requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                self.grad += out.grad / (2 * out.data + 1e-10)

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def abs(self) -> 'Tensor':
        """绝对值"""
        out = Tensor(np.abs(self.data), requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                self.grad += out.grad * np.sign(self.data)

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def sin(self) -> 'Tensor':
        """正弦"""
        out = Tensor(np.sin(self.data), requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                self.grad += out.grad * np.cos(self.data)

            out._grad_fn = _backward
            out._prev = {self}

        return out

    def cos(self) -> 'Tensor':
        """余弦"""
        out = Tensor(np.cos(self.data), requires_grad=self.requires_grad)

        if self.requires_grad:
            def _backward():
                if self.grad is None:
                    self.grad = np.zeros_like(self.data)
                self.grad += out.grad * (-np.sin(self.data))

            out._grad_fn = _backward
            out._prev = {self}

        return out

    # ==================== 反向传播 ====================

    def backward(self, grad: np.ndarray = None):
        """反向传播"""
        if grad is None:
            if self.data.shape == () or self.data.size == 1:
                grad = np.ones_like(self.data)
            else:
                raise ValueError("grad必须为标量输出指定")

        self.grad = grad

        # 拓扑排序
        topo = []
        visited = set()

        def build_topo(v):
            if v not in visited:
                visited.add(v)
                for prev in v._prev:
                    build_topo(prev)
                topo.append(v)

        build_topo(self)

        # 反向传播
        for v in reversed(topo):
            if v._grad_fn is not None:
                v._grad_fn()

            # 执行钩子
            for hook in v._backward_hooks:
                hook(v.grad)

    def zero_grad(self):
        """清零梯度"""
        self.grad = None

    def detach(self) -> 'Tensor':
        """分离计算图"""
        return Tensor(self.data.copy(), requires_grad=False)

    def clone(self) -> 'Tensor':
        """克隆张量"""
        out = Tensor(self.data.copy(), requires_grad=self.requires_grad)
        return out

    def numpy(self) -> np.ndarray:
        """转换为numpy数组"""
        return self.data.copy()

    def item(self) -> float:
        """获取标量值"""
        return float(self.data)

    def register_hook(self, hook: Callable):
        """注册反向传播钩子"""
        self._backward_hooks.append(hook)


# ==================== 辅助函数 ====================

def _reduce_grad(grad: np.ndarray, target_shape: Tuple) -> np.ndarray:
    """处理广播梯度"""
    # 首先处理维度不匹配
    while grad.ndim > len(target_shape):
        grad = np.sum(grad, axis=0)

    # 处理形状不匹配（广播产生的维度）
    for i, (g, t) in enumerate(zip(grad.shape, target_shape)):
        if t == 1 and g != 1:
            grad = np.sum(grad, axis=i, keepdims=True)

    return grad


def tensor(data, requires_grad: bool = False, dtype=None) -> Tensor:
    """创建张量的便捷函数"""
    return Tensor(data, requires_grad=requires_grad, dtype=dtype)


def zeros(*shape, requires_grad: bool = False, dtype=None) -> Tensor:
    """创建零张量"""
    if len(shape) == 1 and isinstance(shape[0], (tuple, list)):
        shape = shape[0]
    return Tensor(np.zeros(shape), requires_grad=requires_grad, dtype=dtype)


def ones(*shape, requires_grad: bool = False, dtype=None) -> Tensor:
    """创建全1张量"""
    if len(shape) == 1 and isinstance(shape[0], (tuple, list)):
        shape = shape[0]
    return Tensor(np.ones(shape), requires_grad=requires_grad, dtype=dtype)


def randn(*shape, requires_grad: bool = False, dtype=None) -> Tensor:
    """创建标准正态分布张量"""
    if len(shape) == 1 and isinstance(shape[0], (tuple, list)):
        shape = shape[0]
    return Tensor(np.random.randn(*shape), requires_grad=requires_grad, dtype=dtype)


def rand(*shape, requires_grad: bool = False, dtype=None) -> Tensor:
    """创建均匀分布张量"""
    if len(shape) == 1 and isinstance(shape[0], (tuple, list)):
        shape = shape[0]
    return Tensor(np.random.rand(*shape), requires_grad=requires_grad, dtype=dtype)


def arange(start, stop=None, step=1, requires_grad: bool = False, dtype=None) -> Tensor:
    """创建等差序列张量"""
    if stop is None:
        start, stop = 0, start
    return Tensor(np.arange(start, stop, step), requires_grad=requires_grad, dtype=dtype)


def linspace(start, stop, num=50, requires_grad: bool = False, dtype=None) -> Tensor:
    """创建等间隔张量"""
    return Tensor(np.linspace(start, stop, num), requires_grad=requires_grad, dtype=dtype)


def eye(n: int, requires_grad: bool = False, dtype=None) -> Tensor:
    """创建单位矩阵"""
    return Tensor(np.eye(n), requires_grad=requires_grad, dtype=dtype)


# ==================== 张量操作 ====================

def cat(tensors: List[Tensor], dim: int = 0) -> Tensor:
    """拼接张量"""
    data = np.concatenate([t.data for t in tensors], axis=dim)
    requires_grad = any(t.requires_grad for t in tensors)
    out = Tensor(data, requires_grad=requires_grad)

    if requires_grad:
        def _backward():
            splits = np.cumsum([t.shape[dim] for t in tensors[:-1]])
            grads = np.split(out.grad, splits, axis=dim)

            for t, g in zip(tensors, grads):
                if t.requires_grad:
                    if t.grad is None:
                        t.grad = np.zeros_like(t.data)
                    t.grad += g

        out._grad_fn = _backward
        out._prev = set(tensors)

    return out


def stack(tensors: List[Tensor], dim: int = 0) -> Tensor:
    """堆叠张量"""
    data = np.stack([t.data for t in tensors], axis=dim)
    requires_grad = any(t.requires_grad for t in tensors)
    out = Tensor(data, requires_grad=requires_grad)

    if requires_grad:
        def _backward():
            for i, t in enumerate(tensors):
                if t.requires_grad:
                    if t.grad is None:
                        t.grad = np.zeros_like(t.data)
                    t.grad += np.take(out.grad, i, axis=dim)

        out._grad_fn = _backward
        out._prev = set(tensors)

    return out


def split(tensor: Tensor, split_size: int, dim: int = 0) -> List[Tensor]:
    """分割张量"""
    n_splits = tensor.shape[dim] // split_size
    indices = [split_size * i for i in range(1, n_splits)]
    splits = np.split(tensor.data, indices, axis=dim)

    outs = [Tensor(s, requires_grad=tensor.requires_grad) for s in splits]

    if tensor.requires_grad:
        for i, out in enumerate(outs):
            def make_backward(idx):
                def _backward():
                    if tensor.grad is None:
                        tensor.grad = np.zeros_like(tensor.data)
                    slices = [slice(None)] * tensor.ndim
                    slices[dim] = slice(idx * split_size, (idx + 1) * split_size)
                    tensor.grad[tuple(slices)] += out.grad
                return _backward
            out._grad_fn = make_backward(i)
            out._prev = {tensor}

    return outs


def where(condition, x: Tensor, y: Tensor) -> Tensor:
    """条件选择"""
    if isinstance(condition, Tensor):
        condition = condition.data
    x = x if isinstance(x, Tensor) else Tensor(x)
    y = y if isinstance(y, Tensor) else Tensor(y)

    out = Tensor(np.where(condition, x.data, y.data),
                 requires_grad=x.requires_grad or y.requires_grad)

    if out.requires_grad:
        def _backward():
            if x.requires_grad:
                if x.grad is None:
                    x.grad = np.zeros_like(x.data)
                x.grad += np.where(condition, out.grad, 0)

            if y.requires_grad:
                if y.grad is None:
                    y.grad = np.zeros_like(y.data)
                y.grad += np.where(condition, 0, out.grad)

        out._grad_fn = _backward
        out._prev = {x, y}

    return out


def clamp(x: Tensor, min_val: float = None, max_val: float = None) -> Tensor:
    """裁剪张量"""
    out = Tensor(np.clip(x.data, min_val, max_val), requires_grad=x.requires_grad)

    if x.requires_grad:
        def _backward():
            if x.grad is None:
                x.grad = np.zeros_like(x.data)
            mask = np.ones_like(x.data)
            if min_val is not None:
                mask *= (x.data >= min_val)
            if max_val is not None:
                mask *= (x.data <= max_val)
            x.grad += out.grad * mask

        out._grad_fn = _backward
        out._prev = {x}

    return out


# ==================== 参数管理 ====================

class Parameter(Tensor):
    """模型参数（需要梯度的张量）"""

    def __init__(self, data: Union[np.ndarray, list, float, int], dtype=None):
        super().__init__(data, requires_grad=True, dtype=dtype)

    def __repr__(self) -> str:
        return f"Parameter({self.data.shape})"


class ParameterList:
    """参数列表"""

    def __init__(self, parameters: List[Parameter] = None):
        self.params = list(parameters) if parameters else []

    def append(self, param: Parameter):
        self.params.append(param)

    def __iter__(self):
        return iter(self.params)

    def __len__(self):
        return len(self.params)

    def __getitem__(self, idx):
        return self.params[idx]


class ParameterDict:
    """参数字典"""

    def __init__(self, parameters: dict = None):
        self.params = dict(parameters) if parameters else {}

    def __setitem__(self, key: str, param: Parameter):
        self.params[key] = param

    def __getitem__(self, key: str) -> Parameter:
        return self.params[key]

    def __iter__(self):
        return iter(self.params)

    def keys(self):
        return self.params.keys()

    def values(self):
        return self.params.values()

    def items(self):
        return self.params.items()


# ==================== 无梯度上下文 ====================

class no_grad:
    """无梯度上下文管理器"""

    def __enter__(self):
        self._prev_grad_enabled = _grad_enabled[0]
        _grad_enabled[0] = False
        return self

    def __exit__(self, *args):
        _grad_enabled[0] = self._prev_grad_enabled


class enable_grad:
    """启用梯度上下文管理器"""

    def __enter__(self):
        self._prev_grad_enabled = _grad_enabled[0]
        _grad_enabled[0] = True
        return self

    def __exit__(self, *args):
        _grad_enabled[0] = self._prev_grad_enabled


_grad_enabled = [True]


def is_grad_enabled() -> bool:
    """检查是否启用梯度"""
    return _grad_enabled[0]


# ==================== 导出 ====================

__all__ = [
    # 核心类
    'Tensor', 'Parameter', 'ParameterList', 'ParameterDict',

    # 创建函数
    'tensor', 'zeros', 'ones', 'randn', 'rand',
    'arange', 'linspace', 'eye',

    # 操作函数
    'cat', 'stack', 'split', 'where', 'clamp',

    # 上下文管理
    'no_grad', 'enable_grad', 'is_grad_enabled',
]
