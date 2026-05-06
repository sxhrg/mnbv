"""
HaLa 深度学习 - 损失函数

提供各种神经网络损失函数。
"""

from typing import Union, Optional
import numpy as np

ArrayLike = Union[np.ndarray, list]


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


def _wrap_value(reference: ArrayLike, value):
    tensor_cls = _tensor_type()
    if tensor_cls is not None and _is_tensor(reference):
        return tensor_cls(value, requires_grad=getattr(reference, "requires_grad", False))
    return value


def _ensure_probabilities(logits_or_probs: np.ndarray) -> np.ndarray:
    array = np.asarray(logits_or_probs, dtype=np.float64)
    if array.ndim == 0:
        return array
    if (
        np.any(array < 0.0)
        or np.any(array > 1.0)
        or (array.ndim > 1 and not np.allclose(np.sum(array, axis=-1), 1.0, atol=1e-6))
    ):
        shifted = array - np.max(array, axis=-1, keepdims=True)
        exp_array = np.exp(shifted)
        return exp_array / np.sum(exp_array, axis=-1, keepdims=True)
    return array


def mse_loss(y_pred: ArrayLike, y_true: ArrayLike, reduction: str = 'mean') -> float:
    """
    均方误差损失 (Mean Squared Error)

    Args:
        y_pred: 预测值
        y_true: 真实值
        reduction: 'mean', 'sum', 'none'

    Returns:
        损失值
    """
    reference = y_pred if _is_tensor(y_pred) else y_true
    y_pred = _as_array(y_pred)
    y_true = _as_array(y_true)
    loss = (y_pred - y_true) ** 2

    if reduction == 'mean':
        return _wrap_value(reference, np.mean(loss))
    elif reduction == 'sum':
        return _wrap_value(reference, np.sum(loss))
    return loss


def mae_loss(y_pred: ArrayLike, y_true: ArrayLike, reduction: str = 'mean') -> float:
    """
    平均绝对误差损失 (Mean Absolute Error)
    """
    reference = y_pred if _is_tensor(y_pred) else y_true
    y_pred = _as_array(y_pred)
    y_true = _as_array(y_true)
    loss = np.abs(y_pred - y_true)

    if reduction == 'mean':
        return _wrap_value(reference, np.mean(loss))
    elif reduction == 'sum':
        return _wrap_value(reference, np.sum(loss))
    return loss


def cross_entropy(y_pred: ArrayLike, y_true: ArrayLike,
                  reduction: str = 'mean', eps: float = 1e-15) -> float:
    """
    交叉熵损失（多分类）

    Args:
        y_pred: 预测概率 (softmax 输出)
        y_true: 真实标签 (one-hot 或类别索引)
        reduction: 'mean', 'sum', 'none'
        eps: 数值稳定性
    """
    reference = y_pred if _is_tensor(y_pred) else y_true
    y_pred = _ensure_probabilities(_as_array(y_pred))
    y_true = _as_array(y_true)

    # 裁剪防止 log(0)
    y_pred = np.clip(y_pred, eps, 1 - eps)

    # 如果 y_true 是类别索引
    if y_true.ndim == 1 or (y_true.ndim == 2 and y_true.shape[1] == 1):
        y_true = y_true.flatten().astype(int)
        n_samples = len(y_true)
        loss = -np.log(y_pred[np.arange(n_samples), y_true])
    else:
        # one-hot 编码
        loss = -np.sum(y_true * np.log(y_pred), axis=-1)

    if reduction == 'mean':
        return _wrap_value(reference, np.mean(loss))
    elif reduction == 'sum':
        return _wrap_value(reference, np.sum(loss))
    return loss


def binary_cross_entropy(y_pred: ArrayLike, y_true: ArrayLike,
                         reduction: str = 'mean', eps: float = 1e-15) -> float:
    """
    二元交叉熵损失

    Args:
        y_pred: 预测概率 (sigmoid 输出)
        y_true: 真实标签 (0 或 1)
    """
    reference = y_pred if _is_tensor(y_pred) else y_true
    y_pred = _as_array(y_pred)
    y_true = _as_array(y_true)

    y_pred = np.clip(y_pred, eps, 1 - eps)
    loss = -(y_true * np.log(y_pred) + (1 - y_true) * np.log(1 - y_pred))

    if reduction == 'mean':
        return _wrap_value(reference, np.mean(loss))
    elif reduction == 'sum':
        return _wrap_value(reference, np.sum(loss))
    return loss


def huber_loss(y_pred: ArrayLike, y_true: ArrayLike,
               delta: float = 1.0, reduction: str = 'mean') -> float:
    """
    Huber 损失（平滑 L1 损失）

    对异常值更鲁棒
    """
    reference = y_pred if _is_tensor(y_pred) else y_true
    y_pred = _as_array(y_pred)
    y_true = _as_array(y_true)

    diff = np.abs(y_pred - y_true)
    loss = np.where(diff < delta,
                    0.5 * diff**2,
                    delta * (diff - 0.5 * delta))

    if reduction == 'mean':
        return _wrap_value(reference, np.mean(loss))
    elif reduction == 'sum':
        return _wrap_value(reference, np.sum(loss))
    return loss


def hinge_loss(y_pred: ArrayLike, y_true: ArrayLike,
               reduction: str = 'mean') -> float:
    """
    Hinge 损失（用于 SVM）

    y_true 应为 -1 或 1
    """
    reference = y_pred if _is_tensor(y_pred) else y_true
    y_pred = _as_array(y_pred)
    y_true = _as_array(y_true)

    loss = np.maximum(0, 1 - y_true * y_pred)

    if reduction == 'mean':
        return _wrap_value(reference, np.mean(loss))
    elif reduction == 'sum':
        return _wrap_value(reference, np.sum(loss))
    return loss


def kl_divergence(p: ArrayLike, q: ArrayLike,
                  reduction: str = 'mean', eps: float = 1e-15) -> float:
    """
    KL 散度 D_KL(P || Q)

    Args:
        p: 真实分布
        q: 近似分布
    """
    reference = p if _is_tensor(p) else q
    p = _as_array(p)
    q = _as_array(q)

    p = np.clip(p, eps, 1)
    q = np.clip(q, eps, 1)

    loss = p * (np.log(p) - np.log(q))

    if reduction == 'mean':
        return _wrap_value(reference, np.mean(np.sum(loss, axis=-1)))
    elif reduction == 'sum':
        return _wrap_value(reference, np.sum(loss))
    return np.sum(loss, axis=-1)


# ============ 损失函数类 ============

class Loss:
    """损失函数基类"""

    def __call__(self, y_pred: ArrayLike, y_true: ArrayLike) -> float:
        raise NotImplementedError

    def gradient(self, y_pred: ArrayLike, y_true: ArrayLike) -> np.ndarray:
        """计算损失对预测值的梯度"""
        raise NotImplementedError


class MSELoss(Loss):
    """均方误差损失"""

    def __init__(self, reduction: str = 'mean'):
        self.reduction = reduction

    def __call__(self, y_pred: ArrayLike, y_true: ArrayLike) -> float:
        return mse_loss(y_pred, y_true, self.reduction)

    def gradient(self, y_pred: ArrayLike, y_true: ArrayLike) -> np.ndarray:
        y_pred = _as_array(y_pred)
        y_true = _as_array(y_true)
        grad = 2 * (y_pred - y_true)
        if self.reduction == 'mean':
            grad /= y_pred.size
        return grad


class CrossEntropyLoss(Loss):
    """交叉熵损失"""

    def __init__(self, reduction: str = 'mean'):
        self.reduction = reduction

    def __call__(self, y_pred: ArrayLike, y_true: ArrayLike) -> float:
        return cross_entropy(y_pred, y_true, self.reduction)

    def gradient(self, y_pred: ArrayLike, y_true: ArrayLike) -> np.ndarray:
        y_pred = _ensure_probabilities(_as_array(y_pred))
        y_true = _as_array(y_true)

        # 对于 softmax + cross_entropy，梯度简化为 y_pred - y_true
        if y_true.ndim == 1:
            n_samples = len(y_true)
            grad = y_pred.copy()
            grad[np.arange(n_samples), y_true.astype(int)] -= 1
        else:
            grad = y_pred - y_true

        if self.reduction == 'mean':
            grad /= y_pred.shape[0]
        return grad


class BCELoss(Loss):
    """二元交叉熵损失"""

    def __init__(self, reduction: str = 'mean'):
        self.reduction = reduction

    def __call__(self, y_pred: ArrayLike, y_true: ArrayLike) -> float:
        return binary_cross_entropy(y_pred, y_true, self.reduction)

    def gradient(self, y_pred: ArrayLike, y_true: ArrayLike) -> np.ndarray:
        y_pred = _as_array(y_pred)
        y_true = _as_array(y_true)
        eps = 1e-15
        y_pred = np.clip(y_pred, eps, 1 - eps)

        grad = -(y_true / y_pred - (1 - y_true) / (1 - y_pred))

        if self.reduction == 'mean':
            grad /= y_pred.size
        return grad
