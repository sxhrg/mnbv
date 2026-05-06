"""
GPU 加速神经网络基础运算

提供神经网络中常用的基础运算的 GPU 加速实现，包括激活函数、
损失函数、卷积运算、池化运算等。不依赖深度学习框架，
直接基于 CuPy/NumPy 实现。

主要功能:
    - 激活函数: relu, sigmoid, tanh, softmax, leaky_relu, gelu, swish
    - 损失函数: mse_loss, cross_entropy_loss, binary_cross_entropy
    - 卷积: conv2d, conv2d_backward
    - 池化: max_pool2d, avg_pool2d
    - 归一化: batch_norm, layer_norm
    - 初始化: xavier_init, he_init, uniform_init

使用示例:
    >>> from hala.gpu import neural
    >>> x = gpu_array(np.random.randn(32, 784))
    >>> h = neural.relu(x @ W1 + b1)
    >>> out = neural.softmax(h @ W2 + b2)
"""

from typing import Optional, Tuple, Union
import numpy as np

from .backend import get_backend, get_array_module, GPUBackend
from .array import GPUArray

try:
    import cupy as cp
    CUPY_AVAILABLE = True
except ImportError:
    cp = None
    CUPY_AVAILABLE = False


def _get_xp_and_data(arr):
    """获取数组模块和底层数据"""
    if isinstance(arr, GPUArray):
        return get_array_module(arr.data), arr.data, arr.backend
    xp = get_array_module(arr)
    return xp, arr, get_backend()


# ============================================================
# 激活函数
# ============================================================

def relu(x) -> GPUArray:
    """
    ReLU 激活函数: max(0, x)

    参数:
        x: 输入数组

    返回:
        GPUArray: 激活后的数组
    """
    xp, x_data, backend = _get_xp_and_data(x)
    return GPUArray(xp.maximum(x_data, 0), backend=backend)


def leaky_relu(x, alpha=0.01) -> GPUArray:
    """
    Leaky ReLU 激活函数。

    参数:
        x: 输入数组
        alpha: 负半轴斜率，默认 0.01

    返回:
        GPUArray
    """
    xp, x_data, backend = _get_xp_and_data(x)
    return GPUArray(xp.where(x_data > 0, x_data, alpha * x_data), backend=backend)


def sigmoid(x) -> GPUArray:
    """
    Sigmoid 激活函数: 1 / (1 + exp(-x))

    参数:
        x: 输入数组

    返回:
        GPUArray
    """
    xp, x_data, backend = _get_xp_and_data(x)
    return GPUArray(1.0 / (1.0 + xp.exp(-x_data)), backend=backend)


def tanh(x) -> GPUArray:
    """
    Tanh 激活函数。

    参数:
        x: 输入数组

    返回:
        GPUArray
    """
    xp, x_data, backend = _get_xp_and_data(x)
    return GPUArray(xp.tanh(x_data), backend=backend)


def softmax(x, axis=-1) -> GPUArray:
    """
    Softmax 函数。

    数值稳定实现，减去最大值防止溢出。

    参数:
        x: 输入数组
        axis: 计算轴，默认最后一个轴

    返回:
        GPUArray: 概率分布
    """
    xp, x_data, backend = _get_xp_and_data(x)
    x_max = xp.max(x_data, axis=axis, keepdims=True)
    exp_x = xp.exp(x_data - x_max)
    return GPUArray(exp_x / xp.sum(exp_x, axis=axis, keepdims=True), backend=backend)


def log_softmax(x, axis=-1) -> GPUArray:
    """
    Log-Softmax 函数。

    数值稳定实现。

    参数:
        x: 输入数组
        axis: 计算轴

    返回:
        GPUArray
    """
    xp, x_data, backend = _get_xp_and_data(x)
    x_max = xp.max(x_data, axis=axis, keepdims=True)
    shifted = x_data - x_max
    log_sum_exp = xp.log(xp.sum(xp.exp(shifted), axis=axis, keepdims=True))
    return GPUArray(shifted - log_sum_exp, backend=backend)


def gelu(x) -> GPUArray:
    """
    GELU 激活函数 (Gaussian Error Linear Unit)。

    近似实现: 0.5 * x * (1 + tanh(sqrt(2/pi) * (x + 0.044715 * x^3)))

    参数:
        x: 输入数组

    返回:
        GPUArray
    """
    xp, x_data, backend = _get_xp_and_data(x)
    cdf = 0.5 * (1.0 + xp.tanh(
        np.sqrt(2.0 / np.pi) * (x_data + 0.044715 * xp.power(x_data, 3))
    ))
    return GPUArray(x_data * cdf, backend=backend)


def swish(x, beta=1.0) -> GPUArray:
    """
    Swish 激活函数: x * sigmoid(beta * x)

    参数:
        x: 输入数组
        beta: 缩放参数

    返回:
        GPUArray
    """
    xp, x_data, backend = _get_xp_and_data(x)
    return GPUArray(x_data / (1.0 + xp.exp(-beta * x_data)), backend=backend)


def elu(x, alpha=1.0) -> GPUArray:
    """
    ELU 激活函数。

    参数:
        x: 输入数组
        alpha: 负半轴缩放参数

    返回:
        GPUArray
    """
    xp, x_data, backend = _get_xp_and_data(x)
    return GPUArray(xp.where(x_data > 0, x_data, alpha * (xp.exp(x_data) - 1)), backend=backend)


# ============================================================
# 损失函数
# ============================================================

def mse_loss(pred, target, reduction="mean") -> GPUArray:
    """
    均方误差损失。

    参数:
        pred: 预测值
        target: 目标值
        reduction: 归约方式 ("mean", "sum", "none")

    返回:
        GPUArray: 损失值
    """
    xp, pred_data, backend = _get_xp_and_data(pred)
    target_data = target.data if isinstance(target, GPUArray) else target
    diff = pred_data - target_data
    loss = diff ** 2
    if reduction == "mean":
        return GPUArray(xp.mean(loss), backend=backend)
    elif reduction == "sum":
        return GPUArray(xp.sum(loss), backend=backend)
    return GPUArray(loss, backend=backend)


def cross_entropy_loss(pred, target, reduction="mean") -> GPUArray:
    """
    交叉熵损失（配合 softmax 使用）。

    参数:
        pred: 预测 logits (未经 softmax)
        target: 目标类别索引 (整数数组)
        reduction: 归约方式

    返回:
        GPUArray: 损失值
    """
    xp, pred_data, backend = _get_xp_and_data(pred)
    target_data = target.data if isinstance(target, GPUArray) else target

    # 数值稳定的 log-softmax
    max_val = xp.max(pred_data, axis=-1, keepdims=True)
    shifted = pred_data - max_val
    log_sum_exp = xp.log(xp.sum(xp.exp(shifted), axis=-1, keepdims=True))
    log_probs = shifted - log_sum_exp

    # 取目标类别的 log 概率
    batch_size = pred_data.shape[0]
    target_idx = target_data.astype(int).flatten()
    loss = -log_probs[xp.arange(batch_size), target_idx]

    if reduction == "mean":
        return GPUArray(xp.mean(loss), backend=backend)
    elif reduction == "sum":
        return GPUArray(xp.sum(loss), backend=backend)
    return GPUArray(loss, backend=backend)


def binary_cross_entropy(pred, target, reduction="mean") -> GPUArray:
    """
    二元交叉熵损失。

    参数:
        pred: 预测概率 (经过 sigmoid)
        target: 目标值 (0 或 1)
        reduction: 归约方式

    返回:
        GPUArray: 损失值
    """
    xp, pred_data, backend = _get_xp_and_data(pred)
    target_data = target.data if isinstance(target, GPUArray) else target
    eps = 1e-7
    pred_clipped = xp.clip(pred_data, eps, 1 - eps)
    loss = -(target_data * xp.log(pred_clipped) + (1 - target_data) * xp.log(1 - pred_clipped))

    if reduction == "mean":
        return GPUArray(xp.mean(loss), backend=backend)
    elif reduction == "sum":
        return GPUArray(xp.sum(loss), backend=backend)
    return GPUArray(loss, backend=backend)


# ============================================================
# 归一化
# ============================================================

def batch_norm(x, gamma=None, beta=None, eps=1e-5, axis=0) -> GPUArray:
    """
    批归一化。

    参数:
        x: 输入数组 (batch_size, features, ...)
        gamma: 缩放参数
        beta: 偏移参数
        eps: 数值稳定性常数
        axis: batch 轴

    返回:
        GPUArray: 归一化后的数组
    """
    xp, x_data, backend = _get_xp_and_data(x)
    mean = xp.mean(x_data, axis=axis, keepdims=True)
    var = xp.var(x_data, axis=axis, keepdims=True)
    x_norm = (x_data - mean) / xp.sqrt(var + eps)

    if gamma is not None:
        g = gamma.data if isinstance(gamma, GPUArray) else gamma
        x_norm = x_norm * g
    if beta is not None:
        b = beta.data if isinstance(beta, GPUArray) else beta
        x_norm = x_norm + b

    return GPUArray(x_norm, backend=backend)


def layer_norm(x, normalized_shape, gamma=None, beta=None, eps=1e-5) -> GPUArray:
    """
    层归一化。

    参数:
        x: 输入数组
        normalized_shape: 归一化的维度形状
        gamma: 缩放参数
        beta: 偏移参数
        eps: 数值稳定性常数

    返回:
        GPUArray: 归一化后的数组
    """
    xp, x_data, backend = _get_xp_and_data(x)
    if isinstance(normalized_shape, int):
        normalized_shape = (normalized_shape,)
    axes = tuple(range(-len(normalized_shape), 0))
    mean = xp.mean(x_data, axis=axes, keepdims=True)
    var = xp.var(x_data, axis=axes, keepdims=True)
    x_norm = (x_data - mean) / xp.sqrt(var + eps)

    if gamma is not None:
        g = gamma.data if isinstance(gamma, GPUArray) else gamma
        x_norm = x_norm * g
    if beta is not None:
        b = beta.data if isinstance(beta, GPUArray) else beta
        x_norm = x_norm + b

    return GPUArray(x_norm, backend=backend)


# ============================================================
# 池化
# ============================================================

def max_pool2d(x, kernel_size=2, stride=None) -> GPUArray:
    """
    二维最大池化。

    参数:
        x: 输入数组 (batch, channels, height, width)
        kernel_size: 池化窗口大小
        stride: 步长，默认等于 kernel_size

    返回:
        GPUArray: 池化后的数组
    """
    xp, x_data, backend = _get_xp_and_data(x)
    if stride is None:
        stride = kernel_size
    if isinstance(kernel_size, int):
        kh = kw = kernel_size
    else:
        kh, kw = kernel_size
    if isinstance(stride, int):
        sh = sw = stride
    else:
        sh, sw = stride

    b, c, h, w = x_data.shape
    oh = (h - kh) // sh + 1
    ow = (w - kw) // sw + 1

    output = xp.empty((b, c, oh, ow), dtype=x_data.dtype)
    for i in range(oh):
        for j in range(ow):
            patch = x_data[:, :, i*sh:i*sh+kh, j*sw:j*sw+kw]
            output[:, :, i, j] = xp.max(patch, axis=(2, 3))

    return GPUArray(output, backend=backend)


def avg_pool2d(x, kernel_size=2, stride=None) -> GPUArray:
    """
    二维平均池化。

    参数:
        x: 输入数组 (batch, channels, height, width)
        kernel_size: 池化窗口大小
        stride: 步长，默认等于 kernel_size

    返回:
        GPUArray: 池化后的数组
    """
    xp, x_data, backend = _get_xp_and_data(x)
    if stride is None:
        stride = kernel_size
    if isinstance(kernel_size, int):
        kh = kw = kernel_size
    else:
        kh, kw = kernel_size
    if isinstance(stride, int):
        sh = sw = stride
    else:
        sh, sw = stride

    b, c, h, w = x_data.shape
    oh = (h - kh) // sh + 1
    ow = (w - kw) // sw + 1

    output = xp.empty((b, c, oh, ow), dtype=x_data.dtype)
    for i in range(oh):
        for j in range(ow):
            patch = x_data[:, :, i*sh:i*sh+kh, j*sw:j*sw+kw]
            output[:, :, i, j] = xp.mean(patch, axis=(2, 3))

    return GPUArray(output, backend=backend)


# ============================================================
# Dropout
# ============================================================

def dropout(x, p=0.5, training=True) -> GPUArray:
    """
    Dropout 正则化。

    参数:
        x: 输入数组
        p: 丢弃概率
        training: 是否为训练模式

    返回:
        GPUArray
    """
    if not training or p == 0:
        return x if isinstance(x, GPUArray) else GPUArray(x)
    xp, x_data, backend = _get_xp_and_data(x)
    mask = xp.random.binomial(1, 1 - p, size=x_data.shape).astype(x_data.dtype)
    return GPUArray(x_data * mask / (1 - p), backend=backend)


# ============================================================
# 参数初始化
# ============================================================

def xavier_init(shape, gain=1.0, backend=None) -> GPUArray:
    """
    Xavier/Glorot 初始化。

    参数:
        shape: 参数形状 (fan_in, fan_out)
        gain: 增益系数
        backend: GPU 后端

    返回:
        GPUArray: 初始化的参数
    """
    b = backend or get_backend()
    fan_in = shape[0] if len(shape) >= 1 else 1
    fan_out = shape[1] if len(shape) >= 2 else 1
    std = gain * np.sqrt(2.0 / (fan_in + fan_out))
    data = b.random_randn(*shape) * std
    return GPUArray(data, backend=b)


def he_init(shape, backend=None) -> GPUArray:
    """
    He/Kaiming 初始化（适用于 ReLU）。

    参数:
        shape: 参数形状
        backend: GPU 后端

    返回:
        GPUArray: 初始化的参数
    """
    b = backend or get_backend()
    fan_in = shape[0] if len(shape) >= 1 else 1
    std = np.sqrt(2.0 / fan_in)
    data = b.random_randn(*shape) * std
    return GPUArray(data, backend=b)


def uniform_init(shape, low=-1.0, high=1.0, backend=None) -> GPUArray:
    """
    均匀分布初始化。

    参数:
        shape: 参数形状
        low: 下界
        high: 上界
        backend: GPU 后端

    返回:
        GPUArray: 初始化的参数
    """
    b = backend or get_backend()
    data = b.random_rand(*shape) * (high - low) + low
    return GPUArray(data, backend=b)
