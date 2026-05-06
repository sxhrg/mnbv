"""
HaLa 深度学习 - 经典网络架构

提供 LeNet、ResNet、VGG、Inception、U-Net、MLP 等经典架构。纯 NumPy 实现。
"""

import numpy as np
from typing import Optional, List, Tuple


# ============ 基础操作 ============

def _im2col(x, kh, kw, stride=1, padding=0):
    """将输入展开为列矩阵（用于卷积）"""
    if padding > 0:
        x = np.pad(x, ((0, 0), (0, 0), (padding, padding), (padding, padding)))
    N, C, H, W = x.shape
    oh = (H - kh) // stride + 1
    ow = (W - kw) // stride + 1
    col = np.zeros((N, C, kh, kw, oh, ow))
    for y in range(kh):
        y_max = y + stride * oh
        for xx in range(kw):
            x_max = xx + stride * ow
            col[:, :, y, xx, :, :] = x[:, :, y:y_max:stride, xx:x_max:stride]
    return col.transpose(0, 4, 5, 1, 2, 3).reshape(N * oh * ow, -1)


def _conv2d(x, W, b=None, stride=1, padding=0):
    """2D 卷积前向传播"""
    N, C, H, Wid = x.shape
    F, C, kh, kw = W.shape
    oh = (H + 2 * padding - kh) // stride + 1
    ow = (Wid + 2 * padding - kw) // stride + 1
    col = _im2col(x, kh, kw, stride, padding)
    W_col = W.reshape(F, -1).T
    out = col @ W_col
    if b is not None:
        out += b
    return out.reshape(N, oh, ow, F).transpose(0, 3, 1, 2)


def _max_pool2d(x, size=2, stride=None):
    """最大池化"""
    if stride is None:
        stride = size
    N, C, H, W = x.shape
    oh = (H - size) // stride + 1
    ow = (W - size) // stride + 1
    out = np.zeros((N, C, oh, ow))
    for i in range(oh):
        for j in range(ow):
            region = x[:, :, i*stride:i*stride+size, j*stride:j*stride+size]
            out[:, :, i, j] = region.max(axis=(2, 3))
    return out


def _avg_pool2d(x, size=2, stride=None):
    """平均池化"""
    if stride is None:
        stride = size
    N, C, H, W = x.shape
    oh = (H - size) // stride + 1
    ow = (W - size) // stride + 1
    out = np.zeros((N, C, oh, ow))
    for i in range(oh):
        for j in range(ow):
            region = x[:, :, i*stride:i*stride+size, j*stride:j*stride+size]
            out[:, :, i, j] = region.mean(axis=(2, 3))
    return out


def _global_avg_pool(x):
    """全局平均池化"""
    return x.mean(axis=(2, 3))


def _relu(x):
    return np.maximum(0, x)


def _batch_norm(x, gamma, beta, eps=1e-5):
    """批归一化（推理模式简化）"""
    if x.ndim == 4:
        mean = x.mean(axis=(0, 2, 3), keepdims=True)
        var = x.var(axis=(0, 2, 3), keepdims=True)
        gamma = gamma.reshape(1, -1, 1, 1)
        beta = beta.reshape(1, -1, 1, 1)
    else:
        mean = x.mean(axis=0, keepdims=True)
        var = x.var(axis=0, keepdims=True)
    return gamma * (x - mean) / np.sqrt(var + eps) + beta


def _linear(x, W, b=None):
    """全连接层"""
    out = x @ W.T
    if b is not None:
        out += b
    return out


def _softmax(x):
    e = np.exp(x - x.max(axis=-1, keepdims=True))
    return e / e.sum(axis=-1, keepdims=True)


def _init_weight(shape, mode='he'):
    """权重初始化"""
    fan_in = np.prod(shape[1:])
    if mode == 'he':
        std = np.sqrt(2.0 / fan_in)
    else:
        std = np.sqrt(1.0 / fan_in)
    return np.random.randn(*shape).astype(np.float32) * std


# ============ MLP ============

class MLP:
    """
    多层感知机

    参数
    ----
    layer_dims : list of int — 各层维度 [input, hidden1, ..., output]
    activation : str — 激活函数 ('relu', 'tanh', 'sigmoid')
    """

    def __init__(self, layer_dims: List[int], activation: str = 'relu'):
        self.weights = []
        self.biases = []
        self.activation = activation

        for i in range(len(layer_dims) - 1):
            W = _init_weight((layer_dims[i + 1], layer_dims[i]))
            b = np.zeros(layer_dims[i + 1], dtype=np.float32)
            self.weights.append(W)
            self.biases.append(b)

    def _activate(self, x):
        if self.activation == 'relu':
            return _relu(x)
        elif self.activation == 'tanh':
            return np.tanh(x)
        elif self.activation == 'sigmoid':
            return 1.0 / (1.0 + np.exp(-np.clip(x, -500, 500)))
        return x

    def forward(self, x: np.ndarray) -> np.ndarray:
        """前向传播"""
        for i, (W, b) in enumerate(zip(self.weights, self.biases)):
            x = _linear(x, W, b)
            if i < len(self.weights) - 1:
                x = self._activate(x)
        return x

    def __call__(self, x):
        return self.forward(x)


# ============ LeNet-5 ============

class LeNet5:
    """
    LeNet-5 卷积神经网络

    输入: (N, 1, 32, 32)
    结构: Conv5→Pool→Conv5→Pool→FC→FC→FC

    参数
    ----
    num_classes : int — 输出类别数
    """

    def __init__(self, num_classes: int = 10):
        self.conv1_w = _init_weight((6, 1, 5, 5))
        self.conv1_b = np.zeros(6, dtype=np.float32)
        self.conv2_w = _init_weight((16, 6, 5, 5))
        self.conv2_b = np.zeros(16, dtype=np.float32)
        self.fc1_w = _init_weight((120, 16 * 5 * 5))
        self.fc1_b = np.zeros(120, dtype=np.float32)
        self.fc2_w = _init_weight((84, 120))
        self.fc2_b = np.zeros(84, dtype=np.float32)
        self.fc3_w = _init_weight((num_classes, 84))
        self.fc3_b = np.zeros(num_classes, dtype=np.float32)

    def forward(self, x: np.ndarray) -> np.ndarray:
        """前向传播 (N, 1, 32, 32) -> (N, num_classes)"""
        x = _relu(_conv2d(x, self.conv1_w, self.conv1_b))
        x = _avg_pool2d(x, 2)
        x = _relu(_conv2d(x, self.conv2_w, self.conv2_b))
        x = _avg_pool2d(x, 2)
        x = x.reshape(x.shape[0], -1)
        x = _relu(_linear(x, self.fc1_w, self.fc1_b))
        x = _relu(_linear(x, self.fc2_w, self.fc2_b))
        x = _linear(x, self.fc3_w, self.fc3_b)
        return x

    def __call__(self, x):
        return self.forward(x)


# ============ VGG Block ============

class VGGBlock:
    """
    VGG 块: n 个 Conv3x3-BN-ReLU + MaxPool

    参数
    ----
    in_channels : int
    out_channels : int
    n_convs : int — 卷积层数
    """

    def __init__(self, in_channels: int, out_channels: int, n_convs: int = 2):
        self.convs_w = []
        self.convs_b = []
        self.bn_gamma = []
        self.bn_beta = []

        ch_in = in_channels
        for _ in range(n_convs):
            self.convs_w.append(_init_weight((out_channels, ch_in, 3, 3)))
            self.convs_b.append(np.zeros(out_channels, dtype=np.float32))
            self.bn_gamma.append(np.ones(out_channels, dtype=np.float32))
            self.bn_beta.append(np.zeros(out_channels, dtype=np.float32))
            ch_in = out_channels

    def forward(self, x: np.ndarray) -> np.ndarray:
        for W, b, g, bt in zip(self.convs_w, self.convs_b, self.bn_gamma, self.bn_beta):
            x = _conv2d(x, W, b, padding=1)
            x = _batch_norm(x, g, bt)
            x = _relu(x)
        x = _max_pool2d(x, 2)
        return x


# ============ Residual Block ============

class ResidualBlock:
    """
    残差块 (BasicBlock)

    Conv3x3→BN→ReLU→Conv3x3→BN + skip connection

    参数
    ----
    channels : int — 通道数
    downsample : bool — 是否下采样（stride=2）
    """

    def __init__(self, in_channels: int, out_channels: int, downsample: bool = False):
        self.downsample = downsample
        stride = 2 if downsample else 1

        self.conv1_w = _init_weight((out_channels, in_channels, 3, 3))
        self.bn1_g = np.ones(out_channels, dtype=np.float32)
        self.bn1_b = np.zeros(out_channels, dtype=np.float32)

        self.conv2_w = _init_weight((out_channels, out_channels, 3, 3))
        self.bn2_g = np.ones(out_channels, dtype=np.float32)
        self.bn2_b = np.zeros(out_channels, dtype=np.float32)

        self.stride = stride
        if downsample or in_channels != out_channels:
            self.skip_w = _init_weight((out_channels, in_channels, 1, 1))
            self.skip_bn_g = np.ones(out_channels, dtype=np.float32)
            self.skip_bn_b = np.zeros(out_channels, dtype=np.float32)
            self.has_skip_conv = True
        else:
            self.has_skip_conv = False

    def forward(self, x: np.ndarray) -> np.ndarray:
        identity = x

        out = _conv2d(x, self.conv1_w, stride=self.stride, padding=1)
        out = _batch_norm(out, self.bn1_g, self.bn1_b)
        out = _relu(out)

        out = _conv2d(out, self.conv2_w, stride=1, padding=1)
        out = _batch_norm(out, self.bn2_g, self.bn2_b)

        if self.has_skip_conv:
            identity = _conv2d(x, self.skip_w, stride=self.stride, padding=0)
            identity = _batch_norm(identity, self.skip_bn_g, self.skip_bn_b)

        out = _relu(out + identity)
        return out


# ============ ResNet ============

class ResNet:
    """
    ResNet 网络

    参数
    ----
    block_counts : list of int — 每个 stage 的残差块数 [2, 2, 2, 2] for ResNet-18
    num_classes : int — 输出类别数
    in_channels : int — 输入通道数
    """

    def __init__(self, block_counts: List[int] = None,
                 num_classes: int = 10, in_channels: int = 3):
        if block_counts is None:
            block_counts = [2, 2, 2, 2]

        # Stem
        self.stem_w = _init_weight((64, in_channels, 7, 7))
        self.stem_bn_g = np.ones(64, dtype=np.float32)
        self.stem_bn_b = np.zeros(64, dtype=np.float32)

        # Stages
        self.stages = []
        channels = [64, 128, 256, 512]
        in_ch = 64

        for stage_idx, n_blocks in enumerate(block_counts):
            blocks = []
            out_ch = channels[stage_idx]
            for b in range(n_blocks):
                ds = (b == 0 and stage_idx > 0)
                ch_in = in_ch if b == 0 else out_ch
                blocks.append(ResidualBlock(ch_in, out_ch, downsample=ds))
            self.stages.append(blocks)
            in_ch = out_ch

        # Classifier
        self.fc_w = _init_weight((num_classes, 512))
        self.fc_b = np.zeros(num_classes, dtype=np.float32)

    def forward(self, x: np.ndarray) -> np.ndarray:
        """前向传播"""
        # Stem
        x = _conv2d(x, self.stem_w, stride=2, padding=3)
        x = _batch_norm(x, self.stem_bn_g, self.stem_bn_b)
        x = _relu(x)
        x = _max_pool2d(x, 3, stride=2)

        # Stages
        for stage in self.stages:
            for block in stage:
                x = block.forward(x)

        # Global average pool + FC
        x = _global_avg_pool(x)
        x = _linear(x, self.fc_w, self.fc_b)
        return x


# ============ Inception Module ============

class InceptionModule:
    """
    Inception 模块

    并行 1x1, 3x3, 5x5 卷积和 MaxPool 分支。

    参数
    ----
    in_channels : int
    ch1x1 : int — 1x1 分支输出通道
    ch3x3_reduce : int — 3x3 分支降维通道
    ch3x3 : int — 3x3 分支输出通道
    ch5x5_reduce : int — 5x5 分支降维通道
    ch5x5 : int — 5x5 分支输出通道
    pool_proj : int — 池化分支投影通道
    """

    def __init__(self, in_channels, ch1x1=64, ch3x3_reduce=96, ch3x3=128,
                 ch5x5_reduce=16, ch5x5=32, pool_proj=32):
        # 1x1 分支
        self.b1_w = _init_weight((ch1x1, in_channels, 1, 1))
        # 3x3 分支
        self.b2_reduce_w = _init_weight((ch3x3_reduce, in_channels, 1, 1))
        self.b2_w = _init_weight((ch3x3, ch3x3_reduce, 3, 3))
        # 5x5 分支
        self.b3_reduce_w = _init_weight((ch5x5_reduce, in_channels, 1, 1))
        self.b3_w = _init_weight((ch5x5, ch5x5_reduce, 5, 5))
        # Pool 分支
        self.b4_w = _init_weight((pool_proj, in_channels, 1, 1))

    def forward(self, x: np.ndarray) -> np.ndarray:
        b1 = _relu(_conv2d(x, self.b1_w))
        b2 = _relu(_conv2d(x, self.b2_reduce_w))
        b2 = _relu(_conv2d(b2, self.b2_w, padding=1))
        b3 = _relu(_conv2d(x, self.b3_reduce_w))
        b3 = _relu(_conv2d(b3, self.b3_w, padding=2))
        b4 = _max_pool2d(x, 3, stride=1)
        # 需要 padding 保持尺寸
        if b4.shape[2:] != x.shape[2:]:
            b4 = x  # 简化处理
        b4 = _relu(_conv2d(b4, self.b4_w))
        return np.concatenate([b1, b2, b3, b4], axis=1)


# ============ U-Net Block ============

class UNetBlock:
    """
    U-Net 编解码块

    参数
    ----
    in_channels : int
    out_channels : int
    """

    def __init__(self, in_channels: int, out_channels: int):
        self.conv1_w = _init_weight((out_channels, in_channels, 3, 3))
        self.conv1_b = np.zeros(out_channels, dtype=np.float32)
        self.conv2_w = _init_weight((out_channels, out_channels, 3, 3))
        self.conv2_b = np.zeros(out_channels, dtype=np.float32)
        self.bn1_g = np.ones(out_channels, dtype=np.float32)
        self.bn1_b = np.zeros(out_channels, dtype=np.float32)
        self.bn2_g = np.ones(out_channels, dtype=np.float32)
        self.bn2_b = np.zeros(out_channels, dtype=np.float32)

    def forward(self, x: np.ndarray) -> np.ndarray:
        x = _conv2d(x, self.conv1_w, self.conv1_b, padding=1)
        x = _batch_norm(x, self.bn1_g, self.bn1_b)
        x = _relu(x)
        x = _conv2d(x, self.conv2_w, self.conv2_b, padding=1)
        x = _batch_norm(x, self.bn2_g, self.bn2_b)
        x = _relu(x)
        return x
