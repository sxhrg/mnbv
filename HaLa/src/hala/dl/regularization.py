"""
HaLa 深度学习 - 正则化技术

提供各种正则化方法，用于防止模型过拟合、稳定训练过程。
所有实现基于纯 numpy，不依赖外部深度学习框架。

包含:
- Dropout / Dropout2D（随机失活）
- L1 / L2 / 弹性网络正则化
- 批归一化 / 层归一化 / 组归一化 / 实例归一化
- 谱归一化
- 标签平滑
- 权重衰减
- 梯度裁剪
- 早停机制
"""

import numpy as np
from typing import Optional, List, Union, Tuple


# ============================================================
#  Dropout
# ============================================================

def dropout(x: np.ndarray, p: float = 0.5,
            training: bool = True) -> np.ndarray:
    """
    Dropout 正则化。

    训练时以概率 p 随机将元素置零，并对保留元素进行缩放（inverted dropout），
    使得推理时无需额外缩放。

    Args:
        x: 输入数组
        p: 丢弃概率，默认 0.5
        training: 是否处于训练模式，推理时直接返回原始输入

    Returns:
        应用 dropout 后的数组

    Examples:
        >>> x = np.ones((3, 4))
        >>> out = dropout(x, p=0.5, training=True)
        >>> # out 中约一半元素为 0，其余被缩放为 2.0
    """
    if not training or p == 0.0:
        return x

    if p == 1.0:
        return np.zeros_like(x)

    # 生成伯努利掩码：以概率 (1-p) 保留
    mask = (np.random.random(x.shape) > p).astype(x.dtype)
    # inverted dropout：缩放保留的元素
    return x * mask / (1.0 - p)


def dropout2d(x: np.ndarray, p: float = 0.5,
              training: bool = True) -> np.ndarray:
    """
    2D Dropout（通道级 Dropout / Spatial Dropout）。

    整个通道要么全部保留，要么全部丢弃，
    适用于卷积特征图，保持空间结构的一致性。

    Args:
        x: 输入张量，形状 (N, C, H, W)
        p: 丢弃概率，默认 0.5
        training: 是否处于训练模式

    Returns:
        应用通道级 dropout 后的张量
    """
    if not training or p == 0.0:
        return x

    if p == 1.0:
        return np.zeros_like(x)

    N, C = x.shape[0], x.shape[1]
    # 通道级掩码：形状 (N, C, 1, 1)，广播到空间维度
    mask = (np.random.random((N, C, 1, 1)) > p).astype(x.dtype)
    return x * mask / (1.0 - p)


# ============================================================
#  参数正则化
# ============================================================

def l1_regularization(params: List[np.ndarray],
                      lambda_: float) -> float:
    """
    L1 正则化损失（Lasso）。

    鼓励参数稀疏化，使部分权重精确为零。

    Args:
        params: 模型参数列表
        lambda_: 正则化强度系数

    Returns:
        L1 正则化损失值
    """
    total = 0.0
    for p in params:
        total += np.sum(np.abs(p))
    return lambda_ * total


def l2_regularization(params: List[np.ndarray],
                      lambda_: float) -> float:
    """
    L2 正则化损失（Ridge / 权重衰减）。

    惩罚大权重，使权重分布更均匀。

    Args:
        params: 模型参数列表
        lambda_: 正则化强度系数

    Returns:
        L2 正则化损失值
    """
    total = 0.0
    for p in params:
        total += np.sum(p ** 2)
    return lambda_ * total


def elastic_net(params: List[np.ndarray], lambda_: float,
                alpha: float = 0.5) -> float:
    """
    弹性网络正则化（L1 + L2 的组合）。

    结合 L1 的稀疏性和 L2 的平滑性。

    Args:
        params: 模型参数列表
        lambda_: 正则化强度系数
        alpha: L1 与 L2 的混合比例，alpha=1 为纯 L1，alpha=0 为纯 L2

    Returns:
        弹性网络正则化损失值
    """
    l1_term = 0.0
    l2_term = 0.0
    for p in params:
        l1_term += np.sum(np.abs(p))
        l2_term += np.sum(p ** 2)
    return lambda_ * (alpha * l1_term + 0.5 * (1 - alpha) * l2_term)


# ============================================================
#  归一化层
# ============================================================

def batch_norm(x: np.ndarray, gamma: np.ndarray, beta: np.ndarray,
               running_mean: Optional[np.ndarray] = None,
               running_var: Optional[np.ndarray] = None,
               training: bool = True, momentum: float = 0.1,
               eps: float = 1e-5):
    """
    批归一化 (Batch Normalization)。

    训练时使用当前 batch 的统计量并更新运行统计量；
    推理时使用运行统计量。

    Args:
        x: 输入张量。
            - 2D 输入: (N, D)
            - 4D 输入: (N, C, H, W)
        gamma: 缩放参数，形状 (D,) 或 (C,)
        beta: 偏移参数，形状 (D,) 或 (C,)
        running_mean: 运行均值（会被原地更新）
        running_var: 运行方差（会被原地更新）
        training: 是否处于训练模式
        momentum: 运行统计量的更新动量，默认 0.1
        eps: 数值稳定性常数

    Returns:
        (out, running_mean, running_var) 归一化后的张量和更新后的运行统计量
    """
    x = np.asarray(x, dtype=np.float64)
    gamma = np.asarray(gamma, dtype=np.float64)
    beta = np.asarray(beta, dtype=np.float64)

    return_stats = running_mean is not None or running_var is not None
    if running_mean is None:
        running_mean = np.zeros_like(gamma, dtype=np.float64)
    else:
        running_mean = np.asarray(running_mean, dtype=np.float64)
    if running_var is None:
        running_var = np.ones_like(gamma, dtype=np.float64)
    else:
        running_var = np.asarray(running_var, dtype=np.float64)

    is_conv = (x.ndim == 4)

    if training:
        if is_conv:
            # 对 (N, H, W) 维度求统计量，保留通道维度
            mean = x.mean(axis=(0, 2, 3))
            var = x.var(axis=(0, 2, 3))
        else:
            # 对 batch 维度求统计量
            mean = x.mean(axis=0)
            var = x.var(axis=0)

        # 更新运行统计量（指数移动平均）
        running_mean[:] = (1 - momentum) * running_mean + momentum * mean
        running_var[:] = (1 - momentum) * running_var + momentum * var
    else:
        mean = running_mean
        var = running_var

    # 归一化
    if is_conv:
        # 将统计量扩展为 (1, C, 1, 1) 以便广播
        mean = mean.reshape(1, -1, 1, 1)
        var = var.reshape(1, -1, 1, 1)
        gamma = gamma.reshape(1, -1, 1, 1)
        beta = beta.reshape(1, -1, 1, 1)

    x_norm = (x - mean) / np.sqrt(var + eps)
    out = gamma * x_norm + beta

    if return_stats:
        return out, running_mean, running_var
    return out


def layer_norm(x: np.ndarray, gamma: np.ndarray,
               beta: np.ndarray, eps: float = 1e-5) -> np.ndarray:
    """
    层归一化 (Layer Normalization)。

    对每个样本的所有特征进行归一化，不依赖 batch 大小。
    常用于 Transformer 和 RNN。

    Args:
        x: 输入张量，形状 (N, ..., D)
        gamma: 缩放参数，形状与归一化维度一致
        beta: 偏移参数，形状与归一化维度一致
        eps: 数值稳定性常数

    Returns:
        归一化后的张量
    """
    # 对最后一个维度（特征维度）进行归一化
    mean = x.mean(axis=-1, keepdims=True)
    var = x.var(axis=-1, keepdims=True)
    x_norm = (x - mean) / np.sqrt(var + eps)
    return gamma * x_norm + beta


def group_norm(x: np.ndarray, num_groups: int,
               gamma: np.ndarray, beta: np.ndarray,
               eps: float = 1e-5) -> np.ndarray:
    """
    组归一化 (Group Normalization)。

    将通道分成若干组，在每组内进行归一化。
    是 BN 和 LN 的折中方案，不依赖 batch 大小。

    Args:
        x: 输入张量，形状 (N, C, H, W)
        num_groups: 分组数量，C 必须能被 num_groups 整除
        gamma: 缩放参数，形状 (C,)
        beta: 偏移参数，形状 (C,)
        eps: 数值稳定性常数

    Returns:
        归一化后的张量
    """
    N, C, H, W = x.shape
    assert C % num_groups == 0, \
        f"通道数 {C} 必须能被组数 {num_groups} 整除"

    channels_per_group = C // num_groups

    # 重塑为 (N, num_groups, channels_per_group, H, W)
    x_grouped = x.reshape(N, num_groups, channels_per_group, H, W)

    # 在每组内计算统计量
    mean = x_grouped.mean(axis=(2, 3, 4), keepdims=True)
    var = x_grouped.var(axis=(2, 3, 4), keepdims=True)

    # 归一化
    x_norm = (x_grouped - mean) / np.sqrt(var + eps)
    x_norm = x_norm.reshape(N, C, H, W)

    # 仿射变换
    gamma = gamma.reshape(1, C, 1, 1)
    beta = beta.reshape(1, C, 1, 1)
    return gamma * x_norm + beta


def instance_norm(x: np.ndarray, gamma: np.ndarray,
                  beta: np.ndarray, eps: float = 1e-5) -> np.ndarray:
    """
    实例归一化 (Instance Normalization)。

    对每个样本的每个通道独立归一化。
    常用于风格迁移等任务。

    Args:
        x: 输入张量，形状 (N, C, H, W)
        gamma: 缩放参数，形状 (C,)
        beta: 偏移参数，形状 (C,)
        eps: 数值稳定性常数

    Returns:
        归一化后的张量
    """
    # 对每个 (N, C) 的空间维度 (H, W) 求统计量
    mean = x.mean(axis=(2, 3), keepdims=True)
    var = x.var(axis=(2, 3), keepdims=True)

    x_norm = (x - mean) / np.sqrt(var + eps)

    gamma = gamma.reshape(1, -1, 1, 1)
    beta = beta.reshape(1, -1, 1, 1)
    return gamma * x_norm + beta


def spectral_norm(W: np.ndarray,
                  n_power_iterations: int = 1) -> np.ndarray:
    """
    谱归一化 (Spectral Normalization)。

    将权重矩阵除以其最大奇异值（谱范数），
    约束判别器的 Lipschitz 常数，常用于 GAN 训练。

    使用幂迭代法近似计算最大奇异值。

    Args:
        W: 权重矩阵，形状 (out_features, in_features) 或更高维
        n_power_iterations: 幂迭代次数，默认 1

    Returns:
        谱归一化后的权重矩阵
    """
    # 将高维权重展平为 2D
    shape = W.shape
    W_mat = W.reshape(shape[0], -1)

    # 初始化随机向量
    u = np.random.randn(shape[0])
    u = u / (np.linalg.norm(u) + 1e-12)

    # 幂迭代法估计最大奇异值
    for _ in range(n_power_iterations):
        # v = W^T u / ||W^T u||
        v = W_mat.T @ u
        v = v / (np.linalg.norm(v) + 1e-12)
        # u = W v / ||W v||
        u = W_mat @ v
        u = u / (np.linalg.norm(u) + 1e-12)

    # 最大奇异值 sigma = u^T W v
    sigma = u @ W_mat @ v

    # 归一化
    return W / (sigma + 1e-12)


# ============================================================
#  标签平滑
# ============================================================

def label_smoothing(targets: np.ndarray, n_classes: int,
                    smoothing: Optional[float] = None,
                    epsilon: Optional[float] = None) -> np.ndarray:
    """
    标签平滑 (Label Smoothing)。

    将硬标签（one-hot）转换为软标签，降低模型过度自信。
    目标类别的概率从 1.0 降低为 (1 - smoothing)，
    其余类别均分 smoothing 的概率。

    Args:
        targets: 目标类别索引，形状 (N,)
        n_classes: 类别总数
        smoothing: 平滑系数，默认 0.1

    Returns:
        软标签数组，形状 (N, n_classes)

    Examples:
        >>> label_smoothing(np.array([0, 2]), n_classes=3, smoothing=0.1)
        array([[0.933, 0.033, 0.033],
               [0.033, 0.033, 0.933]])
    """
    if smoothing is None:
        smoothing = 0.1 if epsilon is None else epsilon
    elif epsilon is not None:
        smoothing = epsilon

    N = targets.shape[0]
    targets = targets.astype(int)

    # 初始化为均匀分布的平滑值
    smooth_labels = np.full((N, n_classes),
                            smoothing / n_classes, dtype=np.float32)

    # 目标类别加上 (1 - smoothing) 的概率
    smooth_labels[np.arange(N), targets] += (1.0 - smoothing)

    return smooth_labels


# ============================================================
#  权重衰减
# ============================================================

def weight_decay(params: List[np.ndarray],
                 decay_rate: float) -> List[np.ndarray]:
    """
    权重衰减（直接对参数进行缩减）。

    在每次参数更新后，将参数乘以 (1 - decay_rate)，
    等价于在损失函数中添加 L2 正则化项。

    Args:
        params: 模型参数列表
        decay_rate: 衰减率，通常为很小的正数（如 1e-4）

    Returns:
        衰减后的参数列表
    """
    decayed = []
    for p in params:
        decayed.append(p * (1.0 - decay_rate))
    return decayed


# ============================================================
#  梯度裁剪
# ============================================================

def gradient_clipping(grads: List[np.ndarray],
                      max_norm: float) -> List[np.ndarray]:
    """
    梯度裁剪（按全局范数裁剪）。

    计算所有梯度的全局 L2 范数，若超过 max_norm 则等比缩放，
    防止梯度爆炸。

    Args:
        grads: 梯度列表
        max_norm: 最大允许范数

    Returns:
        裁剪后的梯度列表

    Examples:
        >>> g1 = np.array([3.0, 4.0])  # 范数 = 5
        >>> clipped = gradient_clipping([g1], max_norm=2.5)
        >>> # 全局范数 5 > 2.5，所以缩放为 2.5/5 = 0.5 倍
    """
    # 计算全局 L2 范数
    total_norm_sq = 0.0
    for g in grads:
        total_norm_sq += np.sum(g ** 2)
    total_norm = np.sqrt(total_norm_sq)

    # 如果超过阈值则等比缩放
    if total_norm > max_norm:
        clip_coef = max_norm / (total_norm + 1e-6)
        return [g * clip_coef for g in grads]

    return [g.copy() for g in grads]


def gradient_clipping_value(grads: List[np.ndarray],
                            clip_value: float) -> List[np.ndarray]:
    """
    梯度裁剪（按值裁剪）。

    将每个梯度元素裁剪到 [-clip_value, clip_value] 范围内。

    Args:
        grads: 梯度列表
        clip_value: 裁剪阈值

    Returns:
        裁剪后的梯度列表
    """
    return [np.clip(g, -clip_value, clip_value) for g in grads]


# ============================================================
#  早停机制
# ============================================================

class EarlyStopping:
    """
    早停机制 (Early Stopping)。

    监控验证集损失，当连续 patience 个 epoch 没有显著改善时停止训练，
    防止过拟合。

    Args:
        patience: 耐心值，允许连续多少个 epoch 无改善
        min_delta: 最小改善量，低于此值不算改善

    Attributes:
        best_loss: 历史最佳验证损失
        counter: 无改善计数器
        should_stop: 是否应该停止训练

    Examples:
        >>> es = EarlyStopping(patience=5, min_delta=0.001)
        >>> for epoch in range(100):
        ...     val_loss = train_one_epoch()
        ...     if es.step(val_loss):
        ...         print(f"早停于 epoch {epoch}")
        ...         break
    """

    def __init__(self, patience: int = 10,
                 min_delta: float = 0.0):
        """
        初始化早停机制。

        Args:
            patience: 耐心值，默认 10
            min_delta: 最小改善量，默认 0.0
        """
        self.patience = patience
        self.min_delta = min_delta
        self.best_loss = np.inf
        self.counter = 0
        self.should_stop = False
        self._best_epoch = -1
        self._best_params = None

    def step(self, val_loss: float) -> bool:
        """
        检查是否应该停止训练。

        Args:
            val_loss: 当前 epoch 的验证集损失

        Returns:
            True 表示应该停止训练，False 表示继续
        """
        if val_loss < self.best_loss - self.min_delta:
            # 有显著改善，重置计数器
            self.best_loss = val_loss
            self.counter = 0
            self.should_stop = False
        else:
            # 无显著改善，计数器加一
            self.counter += 1
            if self.counter >= self.patience:
                self.should_stop = True

        return self.should_stop

    def __call__(self, val_loss: float) -> bool:
        return self.step(val_loss)

    def reset(self):
        """重置早停状态。"""
        self.best_loss = np.inf
        self.counter = 0
        self.should_stop = False

    def save_checkpoint(self, params: List[np.ndarray], epoch: int):
        """
        保存当前最佳模型参数的快照。

        Args:
            params: 当前模型参数列表
            epoch: 当前 epoch 编号
        """
        self._best_epoch = epoch
        self._best_params = [p.copy() for p in params]

    def load_checkpoint(self) -> Optional[List[np.ndarray]]:
        """
        加载最佳模型参数。

        Returns:
            最佳参数列表，若未保存过则返回 None
        """
        return self._best_params


# ============================================================
#  数据正则化工具
# ============================================================

def mixup_data(x: np.ndarray, y: np.ndarray,
               alpha: float = 0.2) -> Tuple[np.ndarray, np.ndarray, float]:
    """
    Mixup 数据正则化（在正则化模块中提供便捷接口）。

    随机混合两个样本及其标签。

    Args:
        x: 输入数据，形状 (N, ...)
        y: 标签，形状 (N, ...)
        alpha: Beta 分布参数，默认 0.2

    Returns:
        (mixed_x, mixed_y, lam) 混合后的数据、标签和混合系数
    """
    if alpha > 0:
        lam = np.random.beta(alpha, alpha)
    else:
        lam = 1.0

    N = x.shape[0]
    indices = np.random.permutation(N)

    mixed_x = lam * x + (1 - lam) * x[indices]
    mixed_y = lam * y + (1 - lam) * y[indices]

    return mixed_x, mixed_y, lam


def shake_shake_regularization(x1: np.ndarray, x2: np.ndarray,
                               training: bool = True) -> np.ndarray:
    """
    Shake-Shake 正则化。

    训练时对两个分支使用随机权重混合，
    推理时使用均匀权重（0.5, 0.5）。

    Args:
        x1: 第一个分支的输出
        x2: 第二个分支的输出
        training: 是否处于训练模式

    Returns:
        混合后的输出
    """
    if training:
        # 训练时使用随机系数
        alpha = np.random.random()
        return alpha * x1 + (1 - alpha) * x2
    else:
        # 推理时使用均匀权重
        return 0.5 * x1 + 0.5 * x2


def stochastic_depth(x: np.ndarray, residual: np.ndarray,
                     survival_prob: float = 0.8,
                     training: bool = True) -> np.ndarray:
    """
    随机深度 (Stochastic Depth)。

    训练时以一定概率跳过残差分支，推理时按概率缩放。
    用于深层 ResNet 的正则化。

    Args:
        x: 恒等映射（跳跃连接）
        residual: 残差分支输出
        survival_prob: 残差分支的存活概率，默认 0.8
        training: 是否处于训练模式

    Returns:
        输出张量
    """
    if not training:
        # 推理时按存活概率缩放残差
        return x + survival_prob * residual

    # 训练时随机决定是否保留残差分支
    if np.random.random() < survival_prob:
        return x + residual
    else:
        return x


# ============================================================
#  导出
# ============================================================

__all__ = [
    # Dropout
    'dropout', 'dropout2d',
    # 参数正则化
    'l1_regularization', 'l2_regularization', 'elastic_net',
    # 归一化
    'batch_norm', 'layer_norm', 'group_norm',
    'instance_norm', 'spectral_norm',
    # 标签平滑
    'label_smoothing',
    # 权重衰减与梯度裁剪
    'weight_decay', 'gradient_clipping', 'gradient_clipping_value',
    # 早停
    'EarlyStopping',
    # 数据正则化
    'mixup_data', 'shake_shake_regularization', 'stochastic_depth',
]
