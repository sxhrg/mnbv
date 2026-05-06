"""
HaLa 深度学习 - 函数式接口

提供无状态的纯函数版本的深度学习操作。
所有函数基于纯 numpy 实现，不依赖外部深度学习框架。

包含:
- 线性层、卷积、转置卷积
- 池化操作（最大池化、平均池化、自适应池化）
- 激活函数（ReLU、LeakyReLU、GELU、Sigmoid、Tanh、Softmax等）
- 损失函数（交叉熵、二元交叉熵、MSE、Smooth L1）
- 工具函数（插值、填充、展平、One-hot编码）
"""

import numpy as np
from typing import Optional, Tuple, Union, List


# ============================================================
#  辅助工具：im2col / col2im
# ============================================================

def _im2col(x: np.ndarray, kh: int, kw: int,
            stride: int = 1, padding: int = 0) -> np.ndarray:
    """
    将输入图像转换为列矩阵，用于高效卷积计算。

    Args:
        x: 输入张量，形状 (N, C, H, W)
        kh: 卷积核高度
        kw: 卷积核宽度
        stride: 步幅
        padding: 填充大小

    Returns:
        col: 列矩阵，形状 (N * out_h * out_w, C * kh * kw)
    """
    N, C, H, W = x.shape

    # 添加零填充
    if padding > 0:
        x = np.pad(x, ((0, 0), (0, 0),
                        (padding, padding), (padding, padding)),
                   mode='constant', constant_values=0)

    _, _, H_pad, W_pad = x.shape
    out_h = (H_pad - kh) // stride + 1
    out_w = (W_pad - kw) // stride + 1

    # 使用 stride_tricks 高效提取滑动窗口
    shape = (N, C, out_h, out_w, kh, kw)
    strides_val = (x.strides[0], x.strides[1],
                   x.strides[2] * stride, x.strides[3] * stride,
                   x.strides[2], x.strides[3])
    cols = np.lib.stride_tricks.as_strided(x, shape=shape, strides=strides_val)
    # 重排为 (N, out_h, out_w, C, kh, kw) -> (N*out_h*out_w, C*kh*kw)
    cols = cols.transpose(0, 2, 3, 1, 4, 5).reshape(N * out_h * out_w, -1)
    return cols


def _col2im(cols: np.ndarray, x_shape: Tuple[int, ...],
            kh: int, kw: int, stride: int = 1,
            padding: int = 0) -> np.ndarray:
    """
    将列矩阵还原为图像张量（im2col 的逆操作）。

    Args:
        cols: 列矩阵，形状 (N * out_h * out_w, C * kh * kw)
        x_shape: 原始输入形状 (N, C, H, W)
        kh: 卷积核高度
        kw: 卷积核宽度
        stride: 步幅
        padding: 填充大小

    Returns:
        img: 还原后的图像张量，形状 (N, C, H, W)
    """
    N, C, H, W = x_shape
    H_pad = H + 2 * padding
    W_pad = W + 2 * padding
    out_h = (H_pad - kh) // stride + 1
    out_w = (W_pad - kw) // stride + 1

    # 重塑列矩阵
    cols_reshaped = cols.reshape(N, out_h, out_w, C, kh, kw)
    cols_reshaped = cols_reshaped.transpose(0, 3, 1, 2, 4, 5)

    # 初始化输出（含填充）
    img = np.zeros((N, C, H_pad, W_pad), dtype=cols.dtype)

    # 累加各窗口的贡献
    for i in range(out_h):
        for j in range(out_w):
            h_start = i * stride
            w_start = j * stride
            img[:, :, h_start:h_start + kh, w_start:w_start + kw] += \
                cols_reshaped[:, :, i, j, :, :]

    # 去除填充
    if padding > 0:
        img = img[:, :, padding:-padding, padding:-padding]
    return img


# ============================================================
#  线性层
# ============================================================

def linear(x: np.ndarray, W: np.ndarray,
           b: Optional[np.ndarray] = None) -> np.ndarray:
    """
    全连接层前向计算: y = xW^T + b

    Args:
        x: 输入，形状 (..., in_features)
        W: 权重矩阵，形状 (out_features, in_features)
        b: 偏置向量，形状 (out_features,)，可选

    Returns:
        输出，形状 (..., out_features)
    """
    out = x @ W.T
    if b is not None:
        out = out + b
    return out


# ============================================================
#  卷积操作
# ============================================================

def conv2d(x: np.ndarray, W: np.ndarray,
           b: Optional[np.ndarray] = None,
           stride: int = 1, padding: int = 0) -> np.ndarray:
    """
    2D 卷积（基于 im2col 实现）。

    Args:
        x: 输入张量，形状 (N, C_in, H, W)
        W: 卷积核，形状 (C_out, C_in, kH, kW)
        b: 偏置，形状 (C_out,)，可选
        stride: 步幅，默认 1
        padding: 零填充大小，默认 0

    Returns:
        输出张量，形状 (N, C_out, out_H, out_W)
    """
    N, C_in, H, W_in = x.shape
    C_out, _, kh, kw = W.shape

    # 计算输出尺寸
    out_h = (H + 2 * padding - kh) // stride + 1
    out_w = (W_in + 2 * padding - kw) // stride + 1

    # im2col 展开
    col = _im2col(x, kh, kw, stride, padding)  # (N*out_h*out_w, C_in*kh*kw)
    W_col = W.reshape(C_out, -1)               # (C_out, C_in*kh*kw)

    # 矩阵乘法
    out = col @ W_col.T  # (N*out_h*out_w, C_out)

    # 加偏置
    if b is not None:
        out = out + b

    # 重塑为 (N, out_h, out_w, C_out) -> (N, C_out, out_h, out_w)
    out = out.reshape(N, out_h, out_w, C_out).transpose(0, 3, 1, 2)
    return out


def conv_transpose2d(x: np.ndarray, W: np.ndarray,
                     b: Optional[np.ndarray] = None,
                     stride: int = 1, padding: int = 0) -> np.ndarray:
    """
    转置卷积（反卷积），用于上采样。

    通过在输入元素之间插入零来实现步幅 > 1 的转置卷积。

    Args:
        x: 输入张量，形状 (N, C_in, H, W)
        W: 卷积核，形状 (C_in, C_out, kH, kW)  注意：与 conv2d 的核维度顺序不同
        b: 偏置，形状 (C_out,)，可选
        stride: 步幅，默认 1
        padding: 填充大小，默认 0

    Returns:
        输出张量，形状 (N, C_out, out_H, out_W)
    """
    N, C_in, H_in, W_in = x.shape
    _, C_out, kh, kw = W.shape

    # 在输入元素之间插入零（实现步幅效果）
    if stride > 1:
        H_dilated = H_in + (H_in - 1) * (stride - 1)
        W_dilated = W_in + (W_in - 1) * (stride - 1)
        x_dilated = np.zeros((N, C_in, H_dilated, W_dilated), dtype=x.dtype)
        x_dilated[:, :, ::stride, ::stride] = x
    else:
        x_dilated = x
        H_dilated = H_in
        W_dilated = W_in

    # 翻转卷积核并交换输入/输出通道维度
    W_flipped = W[:, :, ::-1, ::-1]  # (C_in, C_out, kh, kw)
    W_t = W_flipped.transpose(1, 0, 2, 3)  # (C_out, C_in, kh, kw)

    # 计算需要的填充量：转置卷积的填充 = kh - 1 - padding
    trans_pad = kh - 1 - padding

    # 使用标准卷积完成转置卷积
    out = conv2d(x_dilated, W_t, b=None, stride=1, padding=trans_pad)

    # 加偏置
    if b is not None:
        out = out + b.reshape(1, -1, 1, 1)

    return out


# ============================================================
#  池化操作
# ============================================================

def max_pool2d(x: np.ndarray, kernel_size: int,
               stride: Optional[int] = None) -> np.ndarray:
    """
    2D 最大池化。

    Args:
        x: 输入张量，形状 (N, C, H, W)
        kernel_size: 池化窗口大小
        stride: 步幅，默认等于 kernel_size

    Returns:
        输出张量，形状 (N, C, out_H, out_W)
    """
    if stride is None:
        stride = kernel_size

    N, C, H, W_in = x.shape
    out_h = (H - kernel_size) // stride + 1
    out_w = (W_in - kernel_size) // stride + 1

    # 使用 stride_tricks 提取池化窗口
    shape = (N, C, out_h, out_w, kernel_size, kernel_size)
    strides_val = (x.strides[0], x.strides[1],
                   x.strides[2] * stride, x.strides[3] * stride,
                   x.strides[2], x.strides[3])
    windows = np.lib.stride_tricks.as_strided(x, shape=shape, strides=strides_val)

    # 在池化窗口维度上取最大值
    out = windows.max(axis=(4, 5))
    return out


def avg_pool2d(x: np.ndarray, kernel_size: int,
               stride: Optional[int] = None) -> np.ndarray:
    """
    2D 平均池化。

    Args:
        x: 输入张量，形状 (N, C, H, W)
        kernel_size: 池化窗口大小
        stride: 步幅，默认等于 kernel_size

    Returns:
        输出张量，形状 (N, C, out_H, out_W)
    """
    if stride is None:
        stride = kernel_size

    N, C, H, W_in = x.shape
    out_h = (H - kernel_size) // stride + 1
    out_w = (W_in - kernel_size) // stride + 1

    shape = (N, C, out_h, out_w, kernel_size, kernel_size)
    strides_val = (x.strides[0], x.strides[1],
                   x.strides[2] * stride, x.strides[3] * stride,
                   x.strides[2], x.strides[3])
    windows = np.lib.stride_tricks.as_strided(x, shape=shape, strides=strides_val)

    # 在池化窗口维度上取平均值
    out = windows.mean(axis=(4, 5))
    return out


def adaptive_avg_pool2d(x: np.ndarray,
                        output_size: Union[int, Tuple[int, int]]) -> np.ndarray:
    """
    自适应平均池化，将任意尺寸的输入池化到指定输出尺寸。

    根据输入和目标输出尺寸自动计算每个输出位置对应的输入区域。

    Args:
        x: 输入张量，形状 (N, C, H, W)
        output_size: 目标输出尺寸，整数或 (out_H, out_W)

    Returns:
        输出张量，形状 (N, C, out_H, out_W)
    """
    if isinstance(output_size, int):
        output_size = (output_size, output_size)

    N, C, H, W_in = x.shape
    out_h, out_w = output_size
    out = np.zeros((N, C, out_h, out_w), dtype=x.dtype)

    # 对每个输出位置计算对应的输入区域并取平均
    for i in range(out_h):
        h_start = int(np.floor(i * H / out_h))
        h_end = int(np.ceil((i + 1) * H / out_h))
        for j in range(out_w):
            w_start = int(np.floor(j * W_in / out_w))
            w_end = int(np.ceil((j + 1) * W_in / out_w))
            out[:, :, i, j] = x[:, :, h_start:h_end, w_start:w_end].mean(
                axis=(2, 3))

    return out


# ============================================================
#  激活函数
# ============================================================

def relu(x: np.ndarray) -> np.ndarray:
    """
    ReLU 激活函数: max(0, x)

    Args:
        x: 输入数组

    Returns:
        激活后的数组，负值被置零
    """
    return np.maximum(0, x)


def leaky_relu(x: np.ndarray, negative_slope: float = 0.01) -> np.ndarray:
    """
    Leaky ReLU 激活函数。

    对负值区域保留一个小的斜率，避免神经元"死亡"问题。

    Args:
        x: 输入数组
        negative_slope: 负值区域的斜率，默认 0.01

    Returns:
        激活后的数组
    """
    return np.where(x > 0, x, x * negative_slope)


def gelu(x: np.ndarray) -> np.ndarray:
    """
    GELU (Gaussian Error Linear Unit) 激活函数。

    使用近似公式: 0.5 * x * (1 + tanh(sqrt(2/pi) * (x + 0.044715 * x^3)))

    Args:
        x: 输入数组

    Returns:
        激活后的数组
    """
    cdf = 0.5 * (1.0 + np.tanh(
        np.sqrt(2.0 / np.pi) * (x + 0.044715 * x ** 3)))
    return x * cdf


def sigmoid(x: np.ndarray) -> np.ndarray:
    """
    Sigmoid 激活函数: 1 / (1 + exp(-x))

    对输入做裁剪以避免数值溢出。

    Args:
        x: 输入数组

    Returns:
        激活后的数组，值域 (0, 1)
    """
    x_clipped = np.clip(x, -500, 500)
    return 1.0 / (1.0 + np.exp(-x_clipped))


def tanh(x: np.ndarray) -> np.ndarray:
    """
    Tanh 激活函数。

    Args:
        x: 输入数组

    Returns:
        激活后的数组，值域 (-1, 1)
    """
    return np.tanh(x)


def softmax(x: np.ndarray, axis: int = -1) -> np.ndarray:
    """
    Softmax 函数，将输入转换为概率分布。

    减去最大值以保证数值稳定性。

    Args:
        x: 输入数组
        axis: 计算 softmax 的轴，默认 -1（最后一个轴）

    Returns:
        概率分布数组，沿指定轴求和为 1
    """
    # 数值稳定：减去最大值
    x_shifted = x - np.max(x, axis=axis, keepdims=True)
    exp_x = np.exp(x_shifted)
    return exp_x / np.sum(exp_x, axis=axis, keepdims=True)


def log_softmax(x: np.ndarray, axis: int = -1) -> np.ndarray:
    """
    Log-Softmax 函数，等价于 log(softmax(x)) 但数值更稳定。

    Args:
        x: 输入数组
        axis: 计算的轴，默认 -1

    Returns:
        对数概率数组
    """
    max_val = np.max(x, axis=axis, keepdims=True)
    log_sum_exp = np.log(
        np.sum(np.exp(x - max_val), axis=axis, keepdims=True))
    return x - max_val - log_sum_exp


# ============================================================
#  损失函数
# ============================================================

def cross_entropy(logits: np.ndarray, targets: np.ndarray) -> float:
    """
    交叉熵损失（结合 log-softmax 和 NLL）。

    Args:
        logits: 模型原始输出，形状 (N, C)，C 为类别数
        targets: 目标类别索引，形状 (N,)，值为 0 到 C-1

    Returns:
        标量损失值
    """
    N = logits.shape[0]
    # 数值稳定的 log-softmax
    log_probs = log_softmax(logits, axis=-1)
    # 取出目标类别对应的对数概率
    loss = -log_probs[np.arange(N), targets.astype(int)]
    return float(np.mean(loss))


def binary_cross_entropy(pred: np.ndarray,
                         target: np.ndarray) -> float:
    """
    二元交叉熵损失。

    Args:
        pred: 预测概率，形状任意，值域 (0, 1)
        target: 目标标签，与 pred 形状相同，值为 0 或 1

    Returns:
        标量损失值
    """
    eps = 1e-7
    pred_clipped = np.clip(pred, eps, 1.0 - eps)
    loss = -(target * np.log(pred_clipped) +
             (1 - target) * np.log(1 - pred_clipped))
    return float(np.mean(loss))


def mse_loss(pred: np.ndarray, target: np.ndarray) -> float:
    """
    均方误差损失 (Mean Squared Error)。

    Args:
        pred: 预测值
        target: 目标值，与 pred 形状相同

    Returns:
        标量损失值
    """
    return float(np.mean((pred - target) ** 2))


def smooth_l1_loss(pred: np.ndarray, target: np.ndarray,
                   beta: float = 1.0) -> float:
    """
    Smooth L1 损失（Huber 损失）。

    当误差小于 beta 时使用 L2 损失，否则使用 L1 损失，
    兼顾了 L1 的鲁棒性和 L2 的平滑性。

    Args:
        pred: 预测值
        target: 目标值
        beta: 切换阈值，默认 1.0

    Returns:
        标量损失值
    """
    diff = np.abs(pred - target)
    loss = np.where(diff < beta,
                    0.5 * diff ** 2 / beta,
                    diff - 0.5 * beta)
    return float(np.mean(loss))


# ============================================================
#  工具函数
# ============================================================

def interpolate(x: np.ndarray,
                size: Optional[Tuple[int, int]] = None,
                scale_factor: Optional[float] = None,
                mode: str = 'nearest') -> np.ndarray:
    """
    插值上采样/下采样。

    支持最近邻插值和双线性插值两种模式。

    Args:
        x: 输入张量，形状 (N, C, H, W)
        size: 目标尺寸 (out_H, out_W)，与 scale_factor 二选一
        scale_factor: 缩放因子，与 size 二选一
        mode: 插值模式，'nearest' 或 'bilinear'

    Returns:
        插值后的张量
    """
    N, C, H, W_in = x.shape

    # 确定目标尺寸
    if size is not None:
        out_h, out_w = size
    elif scale_factor is not None:
        out_h = int(H * scale_factor)
        out_w = int(W_in * scale_factor)
    else:
        raise ValueError("必须指定 size 或 scale_factor 之一")

    if mode == 'nearest':
        # 最近邻插值：直接映射到最近的源像素
        row_idx = (np.arange(out_h) * H / out_h).astype(int)
        col_idx = (np.arange(out_w) * W_in / out_w).astype(int)
        row_idx = np.clip(row_idx, 0, H - 1)
        col_idx = np.clip(col_idx, 0, W_in - 1)
        out = x[:, :, row_idx[:, None], col_idx[None, :]]

    elif mode == 'bilinear':
        # 双线性插值：使用四个最近邻像素的加权平均
        out = np.zeros((N, C, out_h, out_w), dtype=x.dtype)

        # 计算源坐标（对齐角点）
        if out_h > 1:
            row_src = np.linspace(0, H - 1, out_h)
        else:
            row_src = np.array([0.0])
        if out_w > 1:
            col_src = np.linspace(0, W_in - 1, out_w)
        else:
            col_src = np.array([0.0])

        for i in range(out_h):
            for j in range(out_w):
                r = row_src[i]
                c = col_src[j]
                r0 = int(np.floor(r))
                r1 = min(r0 + 1, H - 1)
                c0 = int(np.floor(c))
                c1 = min(c0 + 1, W_in - 1)
                # 双线性权重
                wr = r - r0
                wc = c - c0
                out[:, :, i, j] = (
                    (1 - wr) * (1 - wc) * x[:, :, r0, c0] +
                    (1 - wr) * wc * x[:, :, r0, c1] +
                    wr * (1 - wc) * x[:, :, r1, c0] +
                    wr * wc * x[:, :, r1, c1]
                )
    else:
        raise ValueError(f"不支持的插值模式: {mode}，可选 'nearest' 或 'bilinear'")

    return out


def pad(x: np.ndarray, padding: Union[int, Tuple[int, ...], List[int]],
        mode: str = 'constant', value: float = 0) -> np.ndarray:
    """
    对张量进行填充。

    Args:
        x: 输入张量，形状 (N, C, H, W)
        padding: 填充大小。
            - 整数: 四边等量填充
            - 2元组 (pad_w, pad_h): 宽度和高度方向填充
            - 4元组 (left, right, top, bottom): 各边独立填充
        mode: 填充模式，'constant'（常数）、'reflect'（反射）、'replicate'（复制边缘）
        value: 常数填充时的填充值，默认 0

    Returns:
        填充后的张量
    """
    # 解析填充参数
    if isinstance(padding, int):
        pad_left = pad_right = pad_top = pad_bottom = padding
    elif len(padding) == 2:
        pad_left = pad_right = padding[0]
        pad_top = pad_bottom = padding[1]
    elif len(padding) == 4:
        pad_left, pad_right, pad_top, pad_bottom = padding
    else:
        raise ValueError("padding 必须是整数、2元组或4元组")

    # 构建 numpy pad 参数
    pad_width = ((0, 0), (0, 0),
                 (pad_top, pad_bottom), (pad_left, pad_right))

    if mode == 'constant':
        return np.pad(x, pad_width, mode='constant', constant_values=value)
    elif mode == 'reflect':
        return np.pad(x, pad_width, mode='reflect')
    elif mode == 'replicate':
        return np.pad(x, pad_width, mode='edge')
    else:
        raise ValueError(f"不支持的填充模式: {mode}")


def flatten(x: np.ndarray, start_dim: int = 1) -> np.ndarray:
    """
    展平张量，将 start_dim 及之后的维度合并为一个维度。

    Args:
        x: 输入张量
        start_dim: 开始展平的维度，默认 1（保留 batch 维度）

    Returns:
        展平后的张量

    Examples:
        >>> x = np.zeros((2, 3, 4, 5))
        >>> flatten(x, start_dim=1).shape
        (2, 60)
    """
    shape = x.shape
    new_shape = shape[:start_dim] + (-1,)
    return x.reshape(new_shape)


def one_hot(indices: np.ndarray, num_classes: int) -> np.ndarray:
    """
    One-hot 编码。

    Args:
        indices: 类别索引数组，值为 0 到 num_classes-1
        num_classes: 类别总数

    Returns:
        One-hot 编码数组，形状为 (*indices.shape, num_classes)

    Examples:
        >>> one_hot(np.array([0, 2, 1]), 3)
        array([[1, 0, 0],
               [0, 0, 1],
               [0, 1, 0]])
    """
    indices = np.asarray(indices, dtype=int)
    result = np.zeros(indices.shape + (num_classes,), dtype=np.float32)
    # 使用高级索引设置对应位置为 1
    result[np.arange(indices.size), indices.ravel()] = 1.0
    return result.reshape(indices.shape + (num_classes,))


# ============================================================
#  导出
# ============================================================

__all__ = [
    # 线性层
    'linear',
    # 卷积
    'conv2d', 'conv_transpose2d',
    # 池化
    'max_pool2d', 'avg_pool2d', 'adaptive_avg_pool2d',
    # 激活函数
    'relu', 'leaky_relu', 'gelu', 'sigmoid', 'tanh',
    'softmax', 'log_softmax',
    # 损失函数
    'cross_entropy', 'binary_cross_entropy',
    'mse_loss', 'smooth_l1_loss',
    # 工具函数
    'interpolate', 'pad', 'flatten', 'one_hot',
]
