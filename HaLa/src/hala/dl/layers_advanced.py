"""
HaLa 深度学习 - 高级神经网络层

提供高级层的实现，包括转置卷积、深度可分离卷积、分组卷积、
空洞卷积、自适应池化、像素重排、归一化层、多头注意力、
SE模块、残差块、上采样和填充层。

所有实现基于纯 numpy，数据格式为 NHWC。
"""

from typing import Optional, Tuple, Union, List
import numpy as np
from hala.dl.layers import Layer


# ==================== 辅助函数 ====================

def _pair(x):
    return (x, x) if isinstance(x, int) else tuple(x)


def _im2col_2d(x, kh, kw, sh, sw, out_h, out_w):
    batch_size, h, w, c = x.shape
    col = np.zeros((batch_size, out_h, out_w, kh, kw, c))
    for i in range(kh):
        i_max = i + sh * out_h
        for j in range(kw):
            j_max = j + sw * out_w
            col[:, :, :, i, j, :] = x[:, i:i_max:sh, j:j_max:sw, :]
    return col.reshape(batch_size * out_h * out_w, -1)


def _col2im_2d(col, x_shape, kh, kw, sh, sw, out_h, out_w):
    batch_size, h, w, c = x_shape
    col_reshaped = col.reshape(batch_size, out_h, out_w, kh, kw, c)
    dx = np.zeros(x_shape)
    for i in range(kh):
        i_max = i + sh * out_h
        for j in range(kw):
            j_max = j + sw * out_w
            dx[:, i:i_max:sh, j:j_max:sw, :] += col_reshaped[:, :, :, i, j, :]
    return dx


class GlobalAvgPool2D(Layer):
    """全局平均池化层"""

    def __init__(self, name: Optional[str] = None):
        super().__init__(name)
        self.trainable = False

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input_shape = x.shape
        return np.mean(x, axis=(1, 2))

    def backward(self, grad: np.ndarray) -> np.ndarray:
        batch_size, h, w, c = self._input_shape
        return np.broadcast_to(
            grad[:, np.newaxis, np.newaxis, :] / (h * w),
            self._input_shape
        ).copy()


class GlobalMaxPool2D(Layer):
    """全局最大池化层"""

    def __init__(self, name: Optional[str] = None):
        super().__init__(name)
        self.trainable = False

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input = x
        self._input_shape = x.shape
        # (batch, c)
        out = np.max(x, axis=(1, 2))
        # 记录最大值位置
        self._max_mask = (x == out[:, np.newaxis, np.newaxis, :])
        return out

    def backward(self, grad: np.ndarray) -> np.ndarray:
        # 梯度只传递到最大值位置
        dx = self._max_mask * grad[:, np.newaxis, np.newaxis, :]
        # 如果有多个最大值，均分梯度
        count = np.sum(self._max_mask, axis=(1, 2), keepdims=True)
        count = np.maximum(count, 1)
        return dx / count


# ==================== 转置卷积 ====================

class ConvTranspose2d(Layer):
    """二维转置卷积层（反卷积）

    通过在输入元素之间插入零来实现上采样效果。
    常用于生成模型和语义分割的解码器。

    Args:
        filters: 输出通道数
        kernel_size: 卷积核大小
        strides: 步幅
        padding: 填充方式 ('valid' 或 'same')
        output_padding: 输出填充
        use_bias: 是否使用偏置
    """

    def __init__(self, filters: int, kernel_size: Union[int, Tuple[int, int]],
                 strides: Union[int, Tuple[int, int]] = 1,
                 padding: str = 'valid', output_padding: int = 0,
                 use_bias: bool = True, name: Optional[str] = None):
        super().__init__(name)
        self.filters = filters
        self.kernel_size = _pair(kernel_size)
        self.strides = _pair(strides)
        self.padding = padding
        self.output_padding = output_padding
        self.use_bias = use_bias

    def build(self, input_shape: Tuple):
        in_channels = input_shape[-1]
        kh, kw = self.kernel_size
        fan_in = kh * kw * in_channels
        self._params['W'] = np.random.randn(kh, kw, self.filters, in_channels) * np.sqrt(2 / fan_in)
        if self.use_bias:
            self._params['b'] = np.zeros(self.filters)
        self._in_channels = in_channels
        super().build(input_shape)

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input = x
        batch_size, h_in, w_in, c_in = x.shape
        kh, kw = self.kernel_size
        sh, sw = self.strides

        if self.padding == 'same':
            out_h = h_in * sh
            out_w = w_in * sw
        else:
            out_h = (h_in - 1) * sh + kh + self.output_padding
            out_w = (w_in - 1) * sw + kw + self.output_padding

        # 在输入元素之间插零
        h_dilated = (h_in - 1) * sh + 1
        w_dilated = (w_in - 1) * sw + 1
        x_dilated = np.zeros((batch_size, h_dilated, w_dilated, c_in))
        x_dilated[:, ::sh, ::sw, :] = x

        # 计算填充
        if self.padding == 'same':
            pad_h = max((out_h - 1) + kh - h_dilated, 0)
            pad_w = max((out_w - 1) + kw - w_dilated, 0)
        else:
            pad_h = kh - 1
            pad_w = kw - 1

        pt, pb = pad_h // 2, pad_h - pad_h // 2
        pl, pr = pad_w // 2, pad_w - pad_w // 2
        x_padded = np.pad(x_dilated, ((0, 0), (pt, pb), (pl, pr), (0, 0)))

        # 翻转卷积核并做标准卷积
        W_flipped = self._params['W'][::-1, ::-1, :, :]
        h_p, w_p = x_padded.shape[1], x_padded.shape[2]
        real_out_h = h_p - kh + 1
        real_out_w = w_p - kw + 1

        col = _im2col_2d(x_padded, kh, kw, 1, 1, real_out_h, real_out_w)
        W_col = W_flipped.transpose(0, 1, 3, 2).reshape(-1, self.filters)
        out = col @ W_col
        if self.use_bias:
            out = out + self._params['b']
        out = out.reshape(batch_size, real_out_h, real_out_w, self.filters)
        return out[:, :out_h, :out_w, :]

    def backward(self, grad: np.ndarray) -> np.ndarray:
        x = self._input
        batch_size, h_in, w_in, c_in = x.shape
        kh, kw = self.kernel_size
        sh, sw = self.strides
        _, out_h, out_w, _ = grad.shape
        W = self._params['W']

        if self.use_bias:
            self._grads['b'] = np.sum(grad, axis=(0, 1, 2))

        # 输入梯度：标准卷积 grad * W
        dx = np.zeros_like(x)
        pad_h = max((out_h - kh + sh) // sh * sh + kh - out_h - 1, 0) if self.padding == 'valid' else 0
        for i in range(h_in):
            for j in range(w_in):
                for ki in range(kh):
                    for kj in range(kw):
                        oi = i * sh + ki if self.padding == 'valid' else i * sh + ki - kh // 2
                        oj = j * sw + kj if self.padding == 'valid' else j * sw + kj - kw // 2
                        if 0 <= oi < out_h and 0 <= oj < out_w:
                            dx[:, i, j, :] += np.einsum(
                                'bf,fc->bc', grad[:, oi, oj, :], W[ki, kj, :, :])

        # 权重梯度
        self._grads['W'] = np.zeros_like(W)
        for ki in range(kh):
            for kj in range(kw):
                for oi in range(out_h):
                    for oj in range(out_w):
                        ii = oi - ki if self.padding == 'valid' else oi - ki + kh // 2
                        jj = oj - kj if self.padding == 'valid' else oj - kj + kw // 2
                        if 0 <= ii and ii % sh == 0 and 0 <= jj and jj % sw == 0:
                            xi, xj = ii // sh, jj // sw
                            if 0 <= xi < h_in and 0 <= xj < w_in:
                                self._grads['W'][ki, kj, :, :] += (
                                    grad[:, oi, oj, :].T @ x[:, xi, xj, :])
        return dx


# ==================== 深度可分离卷积 ====================

class DepthwiseConv2D(Layer):
    """深度卷积层

    对每个输入通道独立做卷积，不混合通道信息。
    参数量 = kh * kw * in_channels * depth_multiplier。

    Args:
        kernel_size: 卷积核大小
        strides: 步幅
        padding: 'valid' 或 'same'
        depth_multiplier: 每个输入通道产生的输出通道数
        use_bias: 是否使用偏置
    """

    def __init__(self, kernel_size: Union[int, Tuple[int, int]],
                 strides: Union[int, Tuple[int, int]] = 1,
                 padding: str = 'valid', depth_multiplier: int = 1,
                 use_bias: bool = True, name: Optional[str] = None):
        super().__init__(name)
        self.kernel_size = _pair(kernel_size)
        self.strides = _pair(strides)
        self.padding = padding
        self.depth_multiplier = depth_multiplier
        self.use_bias = use_bias

    def build(self, input_shape: Tuple):
        in_channels = input_shape[-1]
        kh, kw = self.kernel_size
        self._in_channels = in_channels
        fan_in = kh * kw
        self._params['W'] = np.random.randn(
            kh, kw, in_channels, self.depth_multiplier) * np.sqrt(2 / fan_in)
        if self.use_bias:
            self._params['b'] = np.zeros(in_channels * self.depth_multiplier)
        super().build(input_shape)

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input = x
        batch_size, h, w, c = x.shape
        kh, kw = self.kernel_size
        sh, sw = self.strides
        dm = self.depth_multiplier

        if self.padding == 'same':
            pad_h = max((int(np.ceil(h / sh)) - 1) * sh + kh - h, 0)
            pad_w = max((int(np.ceil(w / sw)) - 1) * sw + kw - w, 0)
            pt, pb = pad_h // 2, pad_h - pad_h // 2
            pl, pr = pad_w // 2, pad_w - pad_w // 2
            x = np.pad(x, ((0, 0), (pt, pb), (pl, pr), (0, 0)))
            self._pad = (pt, pb, pl, pr)
        else:
            self._pad = (0, 0, 0, 0)

        self._x_padded = x
        h_p, w_p = x.shape[1], x.shape[2]
        out_h = (h_p - kh) // sh + 1
        out_w = (w_p - kw) // sw + 1

        out = np.zeros((batch_size, out_h, out_w, c * dm))
        W = self._params['W']

        for ch in range(c):
            for d in range(dm):
                for i in range(out_h):
                    for j in range(out_w):
                        region = x[:, i*sh:i*sh+kh, j*sw:j*sw+kw, ch]
                        out[:, i, j, ch*dm+d] = np.sum(
                            region * W[:, :, ch, d], axis=(1, 2))

        if self.use_bias:
            out = out + self._params['b']
        return out

    def backward(self, grad: np.ndarray) -> np.ndarray:
        x = self._x_padded
        batch_size, h_p, w_p, c = x.shape
        kh, kw = self.kernel_size
        sh, sw = self.strides
        dm = self.depth_multiplier
        _, out_h, out_w, _ = grad.shape
        W = self._params['W']

        if self.use_bias:
            self._grads['b'] = np.sum(grad, axis=(0, 1, 2))

        self._grads['W'] = np.zeros_like(W)
        dx_padded = np.zeros_like(x)

        for ch in range(self._in_channels):
            for d in range(dm):
                g = grad[:, :, :, ch*dm+d]
                for i in range(out_h):
                    for j in range(out_w):
                        region = x[:, i*sh:i*sh+kh, j*sw:j*sw+kw, ch]
                        self._grads['W'][:, :, ch, d] += np.sum(
                            region * g[:, i, j, np.newaxis, np.newaxis], axis=0)
                        dx_padded[:, i*sh:i*sh+kh, j*sw:j*sw+kw, ch] += (
                            W[:, :, ch, d] * g[:, i, j, np.newaxis, np.newaxis])

        pt, pb, pl, pr = self._pad
        if pt > 0 or pb > 0 or pl > 0 or pr > 0:
            dx = dx_padded[:, pt:h_p-pb if pb else h_p, pl:w_p-pr if pr else w_p, :]
        else:
            dx = dx_padded
        return dx


class SeparableConv2D(Layer):
    """深度可分离卷积层

    先做深度卷积（DepthwiseConv2D），再做 1x1 逐点卷积。
    参数量远小于标准卷积：kh*kw*C + C*filters vs kh*kw*C*filters。

    Args:
        filters: 输出通道数
        kernel_size: 卷积核大小
        strides: 步幅
        padding: 'valid' 或 'same'
        use_bias: 是否使用偏置
    """

    def __init__(self, filters: int, kernel_size: Union[int, Tuple[int, int]],
                 strides: Union[int, Tuple[int, int]] = 1,
                 padding: str = 'valid', use_bias: bool = True,
                 name: Optional[str] = None):
        super().__init__(name)
        self.filters = filters
        self.kernel_size = _pair(kernel_size)
        self.strides = _pair(strides)
        self.padding = padding
        self.use_bias = use_bias

    def build(self, input_shape: Tuple):
        in_channels = input_shape[-1]
        kh, kw = self.kernel_size
        fan_in_dw = kh * kw
        self._params['W_dw'] = np.random.randn(
            kh, kw, in_channels, 1) * np.sqrt(2 / fan_in_dw)
        self._params['W_pw'] = np.random.randn(
            in_channels, self.filters) * np.sqrt(2 / in_channels)
        if self.use_bias:
            self._params['b'] = np.zeros(self.filters)
        self._in_channels = in_channels
        self._dw_layer = DepthwiseConv2D(
            self.kernel_size, self.strides, self.padding, 1, False)
        self._dw_layer.build(input_shape)
        super().build(input_shape)

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._dw_layer._params['W'] = self._params['W_dw']
        dw_out = self._dw_layer.forward(x, training)
        self._dw_out = dw_out

        batch_size = dw_out.shape[0]
        h, w = dw_out.shape[1], dw_out.shape[2]
        flat = dw_out.reshape(-1, self._in_channels)
        out = flat @ self._params['W_pw']
        if self.use_bias:
            out = out + self._params['b']
        return out.reshape(batch_size, h, w, self.filters)

    def backward(self, grad: np.ndarray) -> np.ndarray:
        batch_size, h, w, _ = grad.shape
        grad_flat = grad.reshape(-1, self.filters)
        dw_flat = self._dw_out.reshape(-1, self._in_channels)

        self._grads['W_pw'] = dw_flat.T @ grad_flat
        if self.use_bias:
            self._grads['b'] = np.sum(grad_flat, axis=0)

        d_dw = (grad_flat @ self._params['W_pw'].T).reshape(
            batch_size, h, w, self._in_channels)
        self._dw_layer._params['W'] = self._params['W_dw']
        dx = self._dw_layer.backward(d_dw)
        self._grads['W_dw'] = self._dw_layer._grads['W']
        return dx


# ==================== 空洞卷积 ====================

class DilatedConv2D(Layer):
    """空洞卷积（膨胀卷积）

    通过在卷积核元素之间插入空洞来扩大感受野，
    不增加参数量也不降低分辨率。常用于语义分割。

    Args:
        filters: 输出通道数
        kernel_size: 卷积核大小
        dilation: 膨胀率
        padding: 'valid' 或 'same'
        use_bias: 是否使用偏置
    """

    def __init__(self, filters: int, kernel_size: Union[int, Tuple[int, int]],
                 dilation: Union[int, Tuple[int, int]] = 2,
                 padding: str = 'valid', use_bias: bool = True,
                 name: Optional[str] = None):
        super().__init__(name)
        self.filters = filters
        self.kernel_size = _pair(kernel_size)
        self.dilation = _pair(dilation)
        self.padding = padding
        self.use_bias = use_bias

    def build(self, input_shape: Tuple):
        in_channels = input_shape[-1]
        kh, kw = self.kernel_size
        fan_in = kh * kw * in_channels
        self._params['W'] = np.random.randn(
            kh, kw, in_channels, self.filters) * np.sqrt(2 / fan_in)
        if self.use_bias:
            self._params['b'] = np.zeros(self.filters)
        self._in_channels = in_channels
        super().build(input_shape)

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input = x
        batch_size, h, w, c = x.shape
        kh, kw = self.kernel_size
        dh, dw = self.dilation
        eff_kh = kh + (kh - 1) * (dh - 1)
        eff_kw = kw + (kw - 1) * (dw - 1)

        if self.padding == 'same':
            pad_h = max(eff_kh - 1, 0)
            pad_w = max(eff_kw - 1, 0)
            pt, pb = pad_h // 2, pad_h - pad_h // 2
            pl, pr = pad_w // 2, pad_w - pad_w // 2
            x = np.pad(x, ((0, 0), (pt, pb), (pl, pr), (0, 0)))
            self._pad = (pt, pb, pl, pr)
        else:
            self._pad = (0, 0, 0, 0)

        self._x_padded = x
        h_p, w_p = x.shape[1], x.shape[2]
        out_h = (h_p - eff_kh) + 1
        out_w = (w_p - eff_kw) + 1

        out = np.zeros((batch_size, out_h, out_w, self.filters))
        W = self._params['W']

        for i in range(out_h):
            for j in range(out_w):
                region = x[:, i:i+eff_kh:dh, j:j+eff_kw:dw, :]
                out[:, i, j, :] = np.tensordot(
                    region, W, axes=([1, 2, 3], [0, 1, 2]))

        if self.use_bias:
            out = out + self._params['b']
        return out

    def backward(self, grad: np.ndarray) -> np.ndarray:
        x = self._x_padded
        batch_size, h_p, w_p, c = x.shape
        kh, kw = self.kernel_size
        dh, dw = self.dilation
        eff_kh = kh + (kh - 1) * (dh - 1)
        eff_kw = kw + (kw - 1) * (dw - 1)
        _, out_h, out_w, _ = grad.shape
        W = self._params['W']

        if self.use_bias:
            self._grads['b'] = np.sum(grad, axis=(0, 1, 2))

        self._grads['W'] = np.zeros_like(W)
        dx_padded = np.zeros_like(x)

        for i in range(out_h):
            for j in range(out_w):
                region = x[:, i:i+eff_kh:dh, j:j+eff_kw:dw, :]
                g = grad[:, i, j, :]
                self._grads['W'] += np.tensordot(
                    region, g, axes=([0], [0]))
                dx_padded[:, i:i+eff_kh:dh, j:j+eff_kw:dw, :] += np.tensordot(
                    g, W, axes=([1], [3]))

        pt, pb, pl, pr = self._pad
        if pt > 0 or pb > 0 or pl > 0 or pr > 0:
            dx = dx_padded[:, pt:h_p-pb if pb else h_p, pl:w_p-pr if pr else w_p, :]
        else:
            dx = dx_padded
        return dx


# ==================== 自适应池化 ====================

class AdaptiveAvgPool2D(Layer):
    """自适应平均池化层

    自动计算池化窗口大小，使输出为指定尺寸。

    Args:
        output_size: 目标输出尺寸 (H, W) 或单个整数
    """

    def __init__(self, output_size: Union[int, Tuple[int, int]],
                 name: Optional[str] = None):
        super().__init__(name)
        self.output_size = _pair(output_size)
        self.trainable = False

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input = x
        batch_size, h, w, c = x.shape
        oh, ow = self.output_size

        out = np.zeros((batch_size, oh, ow, c))
        self._regions = []

        for i in range(oh):
            h_start = int(np.floor(i * h / oh))
            h_end = int(np.ceil((i + 1) * h / oh))
            for j in range(ow):
                w_start = int(np.floor(j * w / ow))
                w_end = int(np.ceil((j + 1) * w / ow))
                self._regions.append((h_start, h_end, w_start, w_end))
                out[:, i, j, :] = np.mean(
                    x[:, h_start:h_end, w_start:w_end, :], axis=(1, 2))

        return out

    def backward(self, grad: np.ndarray) -> np.ndarray:
        dx = np.zeros_like(self._input)
        oh, ow = self.output_size
        idx = 0
        for i in range(oh):
            for j in range(ow):
                hs, he, ws, we = self._regions[idx]
                area = (he - hs) * (we - ws)
                dx[:, hs:he, ws:we, :] += grad[:, i:i+1, j:j+1, :] / area
                idx += 1
        return dx


class AdaptiveMaxPool2D(Layer):
    """自适应最大池化层

    Args:
        output_size: 目标输出尺寸 (H, W) 或单个整数
    """

    def __init__(self, output_size: Union[int, Tuple[int, int]],
                 name: Optional[str] = None):
        super().__init__(name)
        self.output_size = _pair(output_size)
        self.trainable = False

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input = x
        batch_size, h, w, c = x.shape
        oh, ow = self.output_size

        out = np.zeros((batch_size, oh, ow, c))
        self._max_masks = []

        for i in range(oh):
            h_start = int(np.floor(i * h / oh))
            h_end = int(np.ceil((i + 1) * h / oh))
            for j in range(ow):
                w_start = int(np.floor(j * w / ow))
                w_end = int(np.ceil((j + 1) * w / ow))
                region = x[:, h_start:h_end, w_start:w_end, :]
                max_val = np.max(region, axis=(1, 2))
                out[:, i, j, :] = max_val
                mask = (region == max_val[:, np.newaxis, np.newaxis, :])
                self._max_masks.append((h_start, h_end, w_start, w_end, mask))

        return out

    def backward(self, grad: np.ndarray) -> np.ndarray:
        dx = np.zeros_like(self._input)
        oh, ow = self.output_size
        idx = 0
        for i in range(oh):
            for j in range(ow):
                hs, he, ws, we, mask = self._max_masks[idx]
                count = np.sum(mask, axis=(1, 2), keepdims=True)
                count = np.maximum(count, 1)
                dx[:, hs:he, ws:we, :] += (
                    mask * grad[:, i:i+1, j:j+1, :] / count)
                idx += 1
        return dx


# ==================== 像素重排 ====================

class PixelShuffle(Layer):
    """像素重排层（亚像素卷积）

    将通道维度重排到空间维度，实现高效上采样。
    输入 (B, H, W, C*r^2) -> 输出 (B, H*r, W*r, C)。
    常用于超分辨率网络（如 ESPCN）。

    Args:
        upscale_factor: 上采样倍数 r
    """

    def __init__(self, upscale_factor: int, name: Optional[str] = None):
        super().__init__(name)
        self.upscale_factor = upscale_factor
        self.trainable = False

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input_shape = x.shape
        batch, h, w, c = x.shape
        r = self.upscale_factor
        oc = c // (r * r)
        # (B, H, W, oc, r, r) -> (B, H, r, W, r, oc) -> (B, H*r, W*r, oc)
        x = x.reshape(batch, h, w, oc, r, r)
        x = x.transpose(0, 1, 4, 2, 5, 3)
        return x.reshape(batch, h * r, w * r, oc)

    def backward(self, grad: np.ndarray) -> np.ndarray:
        batch, h_out, w_out, oc = grad.shape
        r = self.upscale_factor
        h, w = h_out // r, w_out // r
        grad = grad.reshape(batch, h, r, w, r, oc)
        grad = grad.transpose(0, 1, 3, 5, 2, 4)
        return grad.reshape(self._input_shape)


class PixelUnshuffle(Layer):
    """像素逆重排层

    PixelShuffle 的逆操作。
    输入 (B, H*r, W*r, C) -> 输出 (B, H, W, C*r^2)。

    Args:
        downscale_factor: 下采样倍数 r
    """

    def __init__(self, downscale_factor: int, name: Optional[str] = None):
        super().__init__(name)
        self.downscale_factor = downscale_factor
        self.trainable = False

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input_shape = x.shape
        batch, h, w, c = x.shape
        r = self.downscale_factor
        oh, ow = h // r, w // r
        x = x.reshape(batch, oh, r, ow, r, c)
        x = x.transpose(0, 1, 3, 5, 2, 4)
        return x.reshape(batch, oh, ow, c * r * r)

    def backward(self, grad: np.ndarray) -> np.ndarray:
        batch, oh, ow, _ = grad.shape
        r = self.downscale_factor
        c = self._input_shape[-1]
        grad = grad.reshape(batch, oh, ow, c, r, r)
        grad = grad.transpose(0, 1, 4, 2, 5, 3)
        return grad.reshape(self._input_shape)


# ==================== 归一化层 ====================

class InstanceNorm(Layer):
    """实例归一化层

    对每个样本的每个通道独立归一化。
    常用于风格迁移和图像生成任务。

    Args:
        epsilon: 数值稳定性常数
    """

    def __init__(self, epsilon: float = 1e-5, name: Optional[str] = None):
        super().__init__(name)
        self.epsilon = epsilon

    def build(self, input_shape: Tuple):
        dim = input_shape[-1]
        self._params['gamma'] = np.ones(dim)
        self._params['beta'] = np.zeros(dim)
        super().build(input_shape)

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input = x
        axes = tuple(range(1, x.ndim - 1))  # (1, 2) for 4D
        self._mean = np.mean(x, axis=axes, keepdims=True)
        self._var = np.var(x, axis=axes, keepdims=True)
        self._std_inv = 1.0 / np.sqrt(self._var + self.epsilon)
        self._x_norm = (x - self._mean) * self._std_inv
        return self._params['gamma'] * self._x_norm + self._params['beta']

    def backward(self, grad: np.ndarray) -> np.ndarray:
        gamma = self._params['gamma']
        x_norm = self._x_norm
        std_inv = self._std_inv
        axes = tuple(range(1, self._input.ndim - 1))
        N = np.prod([self._input.shape[ax] for ax in axes])

        self._grads['gamma'] = np.sum(grad * x_norm, axis=(0,) + axes)
        self._grads['beta'] = np.sum(grad, axis=(0,) + axes)

        dx_norm = grad * gamma
        dx = std_inv / N * (
            N * dx_norm
            - np.sum(dx_norm, axis=axes, keepdims=True)
            - x_norm * np.sum(dx_norm * x_norm, axis=axes, keepdims=True)
        )
        return dx


class GroupNorm(Layer):
    """分组归一化层

    将通道分成若干组，在每组内做归一化。
    不依赖 batch size，适合小 batch 训练。

    Args:
        num_groups: 分组数
        epsilon: 数值稳定性常数
    """

    def __init__(self, num_groups: int = 32, epsilon: float = 1e-5,
                 name: Optional[str] = None):
        super().__init__(name)
        self.num_groups = num_groups
        self.epsilon = epsilon

    def build(self, input_shape: Tuple):
        dim = input_shape[-1]
        self._params['gamma'] = np.ones(dim)
        self._params['beta'] = np.zeros(dim)
        super().build(input_shape)

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input = x
        shape = x.shape
        C = shape[-1]
        G = self.num_groups
        gpg = C // G

        x_g = x.reshape(shape[:-1] + (G, gpg))
        g_axes = tuple(range(1, x_g.ndim - 2)) + (x_g.ndim - 1,)
        self._mean = np.mean(x_g, axis=g_axes, keepdims=True)
        self._var = np.var(x_g, axis=g_axes, keepdims=True)
        self._std_inv = 1.0 / np.sqrt(self._var + self.epsilon)
        x_g_norm = (x_g - self._mean) * self._std_inv
        self._x_norm = x_g_norm.reshape(shape)
        return self._params['gamma'] * self._x_norm + self._params['beta']

    def backward(self, grad: np.ndarray) -> np.ndarray:
        shape = self._input.shape
        C = shape[-1]
        G = self.num_groups
        gpg = C // G
        gamma = self._params['gamma']

        batch_axes = tuple(range(len(shape) - 1))
        self._grads['gamma'] = np.sum(grad * self._x_norm, axis=batch_axes)
        self._grads['beta'] = np.sum(grad, axis=batch_axes)

        dx_norm = (grad * gamma).reshape(shape[:-1] + (G, gpg))
        x_g_norm = self._x_norm.reshape(shape[:-1] + (G, gpg))
        std_inv = self._std_inv
        g_axes = tuple(range(1, dx_norm.ndim - 2)) + (dx_norm.ndim - 1,)
        N = np.prod([dx_norm.shape[ax] for ax in g_axes])

        dx_g = std_inv / N * (
            N * dx_norm
            - np.sum(dx_norm, axis=g_axes, keepdims=True)
            - x_g_norm * np.sum(dx_norm * x_g_norm, axis=g_axes, keepdims=True)
        )
        return dx_g.reshape(shape)


# ==================== SE 模块 ====================

class SEBlock(Layer):
    """Squeeze-and-Excitation 模块

    通过全局信息自适应地重新校准通道特征响应。
    1. Squeeze: 全局平均池化压缩空间维度
    2. Excitation: 两层全连接学习通道注意力权重
    3. Scale: 用注意力权重重新加权原始特征

    Args:
        reduction: 中间层通道缩减比例
    """

    def __init__(self, reduction: int = 16, name: Optional[str] = None):
        super().__init__(name)
        self.reduction = reduction

    def build(self, input_shape: Tuple):
        C = input_shape[-1]
        mid = max(C // self.reduction, 1)
        self._params['W1'] = np.random.randn(C, mid) * np.sqrt(2 / C)
        self._params['b1'] = np.zeros(mid)
        self._params['W2'] = np.random.randn(mid, C) * np.sqrt(2 / mid)
        self._params['b2'] = np.zeros(C)
        self._C = C
        self._mid = mid
        super().build(input_shape)

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        from hala.dl.activations import sigmoid, relu
        self._input = x
        # Squeeze: (B, H, W, C) -> (B, C)
        self._squeezed = np.mean(x, axis=(1, 2))
        # Excitation
        self._fc1_out = relu(self._squeezed @ self._params['W1'] + self._params['b1'])
        self._fc2_out = self._fc1_out @ self._params['W2'] + self._params['b2']
        self._scale = sigmoid(self._fc2_out)
        # Scale: 广播乘法
        return x * self._scale[:, np.newaxis, np.newaxis, :]

    def backward(self, grad: np.ndarray) -> np.ndarray:
        from hala.dl.activations import sigmoid_derivative, relu_derivative
        x = self._input
        scale = self._scale

        # dx_main: 直接通过 scale 的梯度
        dx = grad * scale[:, np.newaxis, np.newaxis, :]

        # d_scale: 通过 x * scale 对 scale 的梯度
        d_scale = np.sum(grad * x, axis=(1, 2))  # (B, C)
        d_fc2 = d_scale * scale * (1 - scale)  # sigmoid 导数

        self._grads['W2'] = self._fc1_out.T @ d_fc2
        self._grads['b2'] = np.sum(d_fc2, axis=0)

        d_fc1 = d_fc2 @ self._params['W2'].T
        d_fc1 = d_fc1 * (self._fc1_out > 0).astype(np.float64)  # relu 导数

        self._grads['W1'] = self._squeezed.T @ d_fc1
        self._grads['b1'] = np.sum(d_fc1, axis=0)

        return dx


# ==================== 残差块 ====================

class ResidualBlock(Layer):
    """残差块

    实现 skip connection: output = F(x) + x。
    当输入输出维度不同时，使用 1x1 卷积做投影。

    Args:
        layers: 残差路径中的层列表
        projection: 可选的投影层（用于维度匹配）
    """

    def __init__(self, layers: List[Layer],
                 projection: Optional[Layer] = None,
                 name: Optional[str] = None):
        super().__init__(name)
        self._layers = layers
        self._projection = projection
        self.trainable = True

    @property
    def params(self) -> dict:
        all_params = {}
        for i, layer in enumerate(self._layers):
            for k, v in layer.params.items():
                all_params[f'layer{i}_{k}'] = v
        if self._projection:
            for k, v in self._projection.params.items():
                all_params[f'proj_{k}'] = v
        return all_params

    @property
    def grads(self) -> dict:
        all_grads = {}
        for i, layer in enumerate(self._layers):
            for k, v in layer.grads.items():
                all_grads[f'layer{i}_{k}'] = v
        if self._projection:
            for k, v in self._projection.grads.items():
                all_grads[f'proj_{k}'] = v
        return all_grads

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input = x
        out = x
        for layer in self._layers:
            out = layer(out, training=training)

        shortcut = x
        if self._projection is not None:
            shortcut = self._projection(x, training=training)

        return out + shortcut

    def backward(self, grad: np.ndarray) -> np.ndarray:
        # 残差路径梯度
        d = grad
        for layer in reversed(self._layers):
            d = layer.backward(d)

        # shortcut 路径梯度
        if self._projection is not None:
            d_shortcut = self._projection.backward(grad)
        else:
            d_shortcut = grad

        return d + d_shortcut


# ==================== 上采样 ====================

class Upsample2D(Layer):
    """二维上采样层

    支持最近邻和双线性插值。

    Args:
        scale_factor: 上采样倍数
        mode: 'nearest' 或 'bilinear'
    """

    def __init__(self, scale_factor: Union[int, Tuple[int, int]] = 2,
                 mode: str = 'nearest', name: Optional[str] = None):
        super().__init__(name)
        self.scale_factor = _pair(scale_factor)
        self.mode = mode
        self.trainable = False

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input_shape = x.shape
        batch, h, w, c = x.shape
        sh, sw = self.scale_factor
        oh, ow = h * sh, w * sw

        if self.mode == 'nearest':
            return x.repeat(sh, axis=1).repeat(sw, axis=2)
        else:
            # 双线性插值
            out = np.zeros((batch, oh, ow, c))
            for i in range(oh):
                for j in range(ow):
                    src_h = (i + 0.5) / sh - 0.5
                    src_w = (j + 0.5) / sw - 0.5
                    h0 = int(np.floor(src_h))
                    w0 = int(np.floor(src_w))
                    h1 = min(h0 + 1, h - 1)
                    w1 = min(w0 + 1, w - 1)
                    h0 = max(h0, 0)
                    w0 = max(w0, 0)
                    fh = src_h - np.floor(src_h)
                    fw = src_w - np.floor(src_w)
                    out[:, i, j, :] = (
                        (1 - fh) * (1 - fw) * x[:, h0, w0, :] +
                        (1 - fh) * fw * x[:, h0, w1, :] +
                        fh * (1 - fw) * x[:, h1, w0, :] +
                        fh * fw * x[:, h1, w1, :])
            return out

    def backward(self, grad: np.ndarray) -> np.ndarray:
        batch, h, w, c = self._input_shape
        sh, sw = self.scale_factor
        oh, ow = h * sh, w * sw

        if self.mode == 'nearest':
            dx = np.zeros(self._input_shape)
            for i in range(sh):
                for j in range(sw):
                    dx += grad[:, i::sh, j::sw, :]
            return dx
        else:
            dx = np.zeros(self._input_shape)
            for i in range(oh):
                for j in range(ow):
                    src_h = (i + 0.5) / sh - 0.5
                    src_w = (j + 0.5) / sw - 0.5
                    h0 = int(np.floor(src_h))
                    w0 = int(np.floor(src_w))
                    h1 = min(h0 + 1, h - 1)
                    w1 = min(w0 + 1, w - 1)
                    h0 = max(h0, 0)
                    w0 = max(w0, 0)
                    fh = src_h - np.floor(src_h)
                    fw = src_w - np.floor(src_w)
                    g = grad[:, i, j, :]
                    dx[:, h0, w0, :] += (1 - fh) * (1 - fw) * g
                    dx[:, h0, w1, :] += (1 - fh) * fw * g
                    dx[:, h1, w0, :] += fh * (1 - fw) * g
                    dx[:, h1, w1, :] += fh * fw * g
            return dx


# ==================== 填充层 ====================

class ZeroPad2D(Layer):
    """零填充层

    Args:
        padding: 填充大小。整数表示四边相同，
                 (h, w) 表示上下和左右，
                 ((top, bottom), (left, right)) 表示各边独立。
    """

    def __init__(self, padding: Union[int, Tuple], name: Optional[str] = None):
        super().__init__(name)
        if isinstance(padding, int):
            self._pad = ((padding, padding), (padding, padding))
        elif len(padding) == 2 and isinstance(padding[0], int):
            self._pad = ((padding[0], padding[0]), (padding[1], padding[1]))
        else:
            self._pad = tuple(padding)
        self.trainable = False

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input_shape = x.shape
        (pt, pb), (pl, pr) = self._pad
        return np.pad(x, ((0, 0), (pt, pb), (pl, pr), (0, 0)))

    def backward(self, grad: np.ndarray) -> np.ndarray:
        (pt, pb), (pl, pr) = self._pad
        _, h, w, _ = self._input_shape
        return grad[:, pt:pt+h, pl:pl+w, :]


class ReflectionPad2D(Layer):
    """反射填充层

    使用边界值的镜像进行填充，避免零填充带来的边界伪影。

    Args:
        padding: 填充大小（同 ZeroPad2D）
    """

    def __init__(self, padding: Union[int, Tuple], name: Optional[str] = None):
        super().__init__(name)
        if isinstance(padding, int):
            self._pad = ((padding, padding), (padding, padding))
        elif len(padding) == 2 and isinstance(padding[0], int):
            self._pad = ((padding[0], padding[0]), (padding[1], padding[1]))
        else:
            self._pad = tuple(padding)
        self.trainable = False

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input_shape = x.shape
        (pt, pb), (pl, pr) = self._pad
        return np.pad(x, ((0, 0), (pt, pb), (pl, pr), (0, 0)), mode='reflect')

    def backward(self, grad: np.ndarray) -> np.ndarray:
        (pt, pb), (pl, pr) = self._pad
        _, h, w, _ = self._input_shape
        dx = grad[:, pt:pt+h, pl:pl+w, :].copy()
        # 反射填充的梯度需要累加回原始位置
        if pt > 0:
            dx[:, :pt, :, :] += grad[:, pt-1::-1, pl:pl+w, :][:, :pt, :, :]
        if pb > 0:
            dx[:, -pb:, :, :] += grad[:, -1:-pb-1:-1, pl:pl+w, :][:, :pb, :, :]
        if pl > 0:
            dx[:, :, :pl, :] += grad[:, pt:pt+h, pl-1::-1, :][:, :, :pl, :]
        if pr > 0:
            dx[:, :, -pr:, :] += grad[:, pt:pt+h, -1:-pr-1:-1, :][:, :, :pr, :]
        return dx


# ==================== SpatialDropout ====================

class SpatialDropout2D(Layer):
    """空间 Dropout 层

    随机丢弃整个通道（而非单个元素），
    保持空间结构的一致性。常用于卷积网络。

    Args:
        rate: 丢弃概率
    """

    def __init__(self, rate: float = 0.5, name: Optional[str] = None):
        super().__init__(name)
        self.rate = rate
        self.trainable = False

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        if training and self.rate > 0:
            batch, h, w, c = x.shape
            # 对每个通道生成一个 mask
            self._mask = np.random.binomial(
                1, 1 - self.rate, (batch, 1, 1, c)
            ).astype(np.float64) / (1 - self.rate)
            return x * self._mask
        self._mask = np.ones_like(x)
        return x

    def backward(self, grad: np.ndarray) -> np.ndarray:
        return grad * self._mask
