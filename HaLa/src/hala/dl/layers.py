"""
HaLa 深度学习 - 神经网络层

提供各种神经网络层的实现。
"""

from typing import Union, Optional, Tuple, List, Callable
import numpy as np
from abc import ABC, abstractmethod


class Layer(ABC):
    """神经网络层基类"""

    def __init__(self, name: Optional[str] = None):
        self.name = name
        self.trainable = True
        self.built = False
        self._params = {}
        self._grads = {}
        self.input_shape = None
        self.output_shape = None

    @abstractmethod
    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        """前向传播"""
        pass

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """反向传播"""
        raise NotImplementedError

    def __call__(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        if not self.built:
            self.build(x.shape)
        return self.forward(x, training)

    def build(self, input_shape: Tuple):
        """构建层（初始化权重）"""
        self.input_shape = input_shape
        self.built = True

    @property
    def params(self) -> dict:
        return self._params

    @property
    def grads(self) -> dict:
        return self._grads

    def get_config(self) -> dict:
        return {'name': self.name}


class Dense(Layer):
    """全连接层"""

    def __init__(self, units: int, activation: Optional[str] = None,
                 use_bias: bool = True, kernel_initializer: str = 'glorot_uniform',
                 name: Optional[str] = None):
        super().__init__(name)
        self.input_dim_hint = None
        self.units = units
        self.activation_name = activation
        if isinstance(activation, (int, np.integer)):
            self.input_dim_hint = int(units)
            self.units = int(activation)
            self.activation_name = None
        self.use_bias = use_bias
        self.kernel_initializer = kernel_initializer
        self._input = None

    def build(self, input_shape: Tuple):
        input_dim = self.input_dim_hint or input_shape[-1]
        if self.input_dim_hint is not None and int(input_shape[-1]) != int(self.input_dim_hint):
            raise ValueError(
                f"Dense expected input dimension {self.input_dim_hint}, got {input_shape[-1]}"
            )

        # 初始化权重
        if self.kernel_initializer == 'glorot_uniform':
            limit = np.sqrt(6 / (input_dim + self.units))
            self._params['W'] = np.random.uniform(-limit, limit, (input_dim, self.units))
        elif self.kernel_initializer == 'he_normal':
            self._params['W'] = np.random.randn(input_dim, self.units) * np.sqrt(2 / input_dim)
        else:
            self._params['W'] = np.random.randn(input_dim, self.units) * 0.01

        if self.use_bias:
            self._params['b'] = np.zeros(self.units)

        self.output_shape = input_shape[:-1] + (self.units,)
        super().build(input_shape)

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input = x
        out = x @ self._params['W']
        if self.use_bias:
            out = out + self._params['b']

        if self.activation_name:
            from hala.dl.activations import Activation
            self._activation = Activation(self.activation_name)
            self._pre_activation = out
            out = self._activation(out)

        return out

    def backward(self, grad: np.ndarray) -> np.ndarray:
        if self.activation_name:
            grad = grad * self._activation.derivative(self._pre_activation)

        self._grads['W'] = self._input.T @ grad
        if self.use_bias:
            self._grads['b'] = np.sum(grad, axis=0)

        return grad @ self._params['W'].T


class Conv2D(Layer):
    """二维卷积层"""

    def __init__(self, filters: int, kernel_size: Union[int, Tuple[int, int]],
                 strides: Union[int, Tuple[int, int]] = 1,
                 padding: str = 'valid', activation: Optional[str] = None,
                 use_bias: bool = True, name: Optional[str] = None):
        super().__init__(name)
        self.filters = filters
        self.kernel_size = (kernel_size, kernel_size) if isinstance(kernel_size, int) else kernel_size
        self.strides = (strides, strides) if isinstance(strides, int) else strides
        self.padding = padding
        self.activation_name = activation
        self.use_bias = use_bias

    def build(self, input_shape: Tuple):
        # input_shape: (batch, height, width, channels)
        in_channels = input_shape[-1]
        kh, kw = self.kernel_size

        # He 初始化
        fan_in = kh * kw * in_channels
        self._params['W'] = np.random.randn(kh, kw, in_channels, self.filters) * np.sqrt(2 / fan_in)

        if self.use_bias:
            self._params['b'] = np.zeros(self.filters)

        # 计算输出形状
        h, w = input_shape[1], input_shape[2]
        if self.padding == 'same':
            out_h = int(np.ceil(h / self.strides[0]))
            out_w = int(np.ceil(w / self.strides[1]))
        else:
            out_h = (h - kh) // self.strides[0] + 1
            out_w = (w - kw) // self.strides[1] + 1

        self.output_shape = (input_shape[0], out_h, out_w, self.filters)
        super().build(input_shape)

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input = x
        batch_size, h, w, c = x.shape
        kh, kw = self.kernel_size
        sh, sw = self.strides

        # 填充
        if self.padding == 'same':
            pad_h = max((int(np.ceil(h / sh)) - 1) * sh + kh - h, 0)
            pad_w = max((int(np.ceil(w / sw)) - 1) * sw + kw - w, 0)
            pad_top, pad_bottom = pad_h // 2, pad_h - pad_h // 2
            pad_left, pad_right = pad_w // 2, pad_w - pad_w // 2
            x = np.pad(x, ((0, 0), (pad_top, pad_bottom), (pad_left, pad_right), (0, 0)))
            h, w = x.shape[1], x.shape[2]

        out_h = (h - kh) // sh + 1
        out_w = (w - kw) // sw + 1

        # im2col 优化
        col = self._im2col(x, kh, kw, sh, sw, out_h, out_w)
        W_col = self._params['W'].reshape(-1, self.filters)

        out = col @ W_col
        if self.use_bias:
            out = out + self._params['b']

        out = out.reshape(batch_size, out_h, out_w, self.filters)

        if self.activation_name:
            from hala.dl.activations import Activation
            self._activation = Activation(self.activation_name)
            self._pre_activation = out.copy()
            out = self._activation(out)

        return out

    def _im2col(self, x, kh, kw, sh, sw, out_h, out_w):
        batch_size, h, w, c = x.shape
        col = np.zeros((batch_size, out_h, out_w, kh, kw, c))

        for i in range(kh):
            i_max = i + sh * out_h
            for j in range(kw):
                j_max = j + sw * out_w
                col[:, :, :, i, j, :] = x[:, i:i_max:sh, j:j_max:sw, :]

        return col.reshape(batch_size * out_h * out_w, -1)

    def _col2im(self, col, x_shape, kh, kw, sh, sw, out_h, out_w):
        """col2im: 将列矩阵还原为图像张量（im2col 的逆操作）"""
        batch_size, h, w, c = x_shape
        col_reshaped = col.reshape(batch_size, out_h, out_w, kh, kw, c)
        dx = np.zeros(x_shape)

        for i in range(kh):
            i_max = i + sh * out_h
            for j in range(kw):
                j_max = j + sw * out_w
                dx[:, i:i_max:sh, j:j_max:sw, :] += col_reshaped[:, :, :, i, j, :]

        return dx

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """Conv2D 反向传播

        计算权重梯度和输入梯度：
        - dW = im2col(input)^T @ grad_col
        - dx = col2im(grad_col @ W^T)
        """
        x = self._input
        batch_size, h, w, c = x.shape
        kh, kw = self.kernel_size
        sh, sw = self.strides

        # 处理激活函数的梯度
        if self.activation_name:
            grad = grad * self._activation.derivative(self._pre_activation)

        # 处理 same padding
        if self.padding == 'same':
            pad_h = max((int(np.ceil(h / sh)) - 1) * sh + kh - h, 0)
            pad_w = max((int(np.ceil(w / sw)) - 1) * sw + kw - w, 0)
            pad_top, pad_bottom = pad_h // 2, pad_h - pad_h // 2
            pad_left, pad_right = pad_w // 2, pad_w - pad_w // 2
            x_padded = np.pad(x, ((0, 0), (pad_top, pad_bottom), (pad_left, pad_right), (0, 0)))
            padded_shape = x_padded.shape
        else:
            x_padded = x
            padded_shape = x.shape
            pad_top = pad_bottom = pad_left = pad_right = 0

        h_pad, w_pad = padded_shape[1], padded_shape[2]
        out_h = (h_pad - kh) // sh + 1
        out_w = (w_pad - kw) // sw + 1

        # grad: (batch, out_h, out_w, filters) -> (batch*out_h*out_w, filters)
        grad_col = grad.reshape(-1, self.filters)

        # im2col 输入
        col = self._im2col(x_padded, kh, kw, sh, sw, out_h, out_w)

        # 权重梯度: dW = col^T @ grad_col
        W_col = self._params['W'].reshape(-1, self.filters)
        self._grads['W'] = (col.T @ grad_col).reshape(self._params['W'].shape)

        if self.use_bias:
            self._grads['b'] = np.sum(grad_col, axis=0)

        # 输入梯度: dx_col = grad_col @ W_col^T, 然后 col2im
        dx_col = grad_col @ W_col.T
        dx_padded = self._col2im(dx_col, padded_shape, kh, kw, sh, sw, out_h, out_w)

        # 去除 padding
        if self.padding == 'same':
            if pad_bottom == 0:
                dx = dx_padded[:, pad_top:, :, :]
            else:
                dx = dx_padded[:, pad_top:-pad_bottom, :, :]
            if pad_right == 0:
                dx = dx[:, :, pad_left:, :]
            else:
                dx = dx[:, :, pad_left:-pad_right, :]
        else:
            dx = dx_padded

        return dx


class Conv1D(Layer):
    """一维卷积层"""

    def __init__(self, filters: int, kernel_size: int,
                 strides: int = 1, padding: str = 'valid',
                 activation: Optional[str] = None, use_bias: bool = True,
                 name: Optional[str] = None):
        super().__init__(name)
        self.filters = filters
        self.kernel_size = kernel_size
        self.strides = strides
        self.padding = padding
        self.activation_name = activation
        self.use_bias = use_bias

    def build(self, input_shape: Tuple):
        in_channels = input_shape[-1]
        fan_in = self.kernel_size * in_channels
        self._params['W'] = np.random.randn(self.kernel_size, in_channels, self.filters) * np.sqrt(2 / fan_in)

        if self.use_bias:
            self._params['b'] = np.zeros(self.filters)

        super().build(input_shape)

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input_raw = x
        batch_size, seq_len, channels = x.shape
        k = self.kernel_size
        s = self.strides

        if self.padding == 'same':
            pad = (k - 1) // 2
            x = np.pad(x, ((0, 0), (pad, pad), (0, 0)))
            self._pad = pad
            seq_len = x.shape[1]
        else:
            self._pad = 0

        self._input_padded = x
        out_len = (seq_len - k) // s + 1
        self._out_len = out_len

        # im2col: 展开为列矩阵
        col = np.zeros((batch_size, out_len, k, channels))
        for i in range(out_len):
            start = i * s
            col[:, i, :, :] = x[:, start:start+k, :]

        col_flat = col.reshape(batch_size * out_len, k * channels)
        W_flat = self._params['W'].reshape(k * channels, self.filters)

        out = col_flat @ W_flat
        if self.use_bias:
            out = out + self._params['b']

        out = out.reshape(batch_size, out_len, self.filters)

        if self.activation_name:
            from hala.dl.activations import Activation
            self._activation = Activation(self.activation_name)
            self._pre_activation = out.copy()
            out = self._activation(out)

        return out

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """Conv1D 反向传播"""
        x = self._input_padded
        batch_size, seq_len, channels = x.shape
        k = self.kernel_size
        s = self.strides
        out_len = self._out_len

        if self.activation_name:
            grad = grad * self._activation.derivative(self._pre_activation)

        # grad: (batch, out_len, filters) -> (batch*out_len, filters)
        grad_flat = grad.reshape(-1, self.filters)

        # im2col 输入
        col = np.zeros((batch_size, out_len, k, channels))
        for i in range(out_len):
            start = i * s
            col[:, i, :, :] = x[:, start:start+k, :]
        col_flat = col.reshape(batch_size * out_len, k * channels)

        W_flat = self._params['W'].reshape(k * channels, self.filters)

        # 权重梯度
        self._grads['W'] = (col_flat.T @ grad_flat).reshape(self._params['W'].shape)
        if self.use_bias:
            self._grads['b'] = np.sum(grad_flat, axis=0)

        # 输入梯度: col2im
        dx_col = grad_flat @ W_flat.T  # (batch*out_len, k*channels)
        dx_col = dx_col.reshape(batch_size, out_len, k, channels)

        dx = np.zeros_like(x)
        for i in range(out_len):
            start = i * s
            dx[:, start:start+k, :] += dx_col[:, i, :, :]

        # 去除 padding
        if self._pad > 0:
            dx = dx[:, self._pad:-self._pad, :]

        return dx


class MaxPool2D(Layer):
    """最大池化层"""

    def __init__(self, pool_size: Union[int, Tuple[int, int]] = 2,
                 strides: Optional[Union[int, Tuple[int, int]]] = None,
                 padding: str = 'valid', name: Optional[str] = None):
        super().__init__(name)
        self.pool_size = (pool_size, pool_size) if isinstance(pool_size, int) else pool_size
        self.strides = strides if strides else self.pool_size
        if isinstance(self.strides, int):
            self.strides = (self.strides, self.strides)
        self.padding = padding
        self.trainable = False

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input = x
        batch_size, h, w, c = x.shape
        ph, pw = self.pool_size
        sh, sw = self.strides

        out_h = (h - ph) // sh + 1
        out_w = (w - pw) // sw + 1

        out = np.zeros((batch_size, out_h, out_w, c))
        # 记录最大值位置用于反向传播
        self._max_indices = np.zeros((batch_size, out_h, out_w, c, 2), dtype=int)

        for i in range(out_h):
            for j in range(out_w):
                h_start, w_start = i * sh, j * sw
                region = x[:, h_start:h_start+ph, w_start:w_start+pw, :]
                # (batch, ph*pw, c)
                region_flat = region.reshape(batch_size, -1, c)
                max_idx = np.argmax(region_flat, axis=1)  # (batch, c)
                out[:, i, j, :] = np.take_along_axis(
                    region_flat, max_idx[:, np.newaxis, :], axis=1
                ).squeeze(1)
                # 将 flat index 转换为 (row, col) 偏移
                self._max_indices[:, i, j, :, 0] = h_start + max_idx // pw
                self._max_indices[:, i, j, :, 1] = w_start + max_idx % pw

        return out

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """MaxPool2D 反向传播：梯度只传递到前向传播中取最大值的位置"""
        dx = np.zeros_like(self._input)
        batch_size, out_h, out_w, c = grad.shape

        for i in range(out_h):
            for j in range(out_w):
                for b in range(batch_size):
                    for ch in range(c):
                        r = self._max_indices[b, i, j, ch, 0]
                        col = self._max_indices[b, i, j, ch, 1]
                        dx[b, r, col, ch] += grad[b, i, j, ch]

        return dx


class AvgPool2D(Layer):
    """平均池化层"""

    def __init__(self, pool_size: Union[int, Tuple[int, int]] = 2,
                 strides: Optional[Union[int, Tuple[int, int]]] = None,
                 padding: str = 'valid', name: Optional[str] = None):
        super().__init__(name)
        self.pool_size = (pool_size, pool_size) if isinstance(pool_size, int) else pool_size
        self.strides = strides if strides else self.pool_size
        if isinstance(self.strides, int):
            self.strides = (self.strides, self.strides)
        self.padding = padding
        self.trainable = False

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input = x
        batch_size, h, w, c = x.shape
        ph, pw = self.pool_size
        sh, sw = self.strides

        out_h = (h - ph) // sh + 1
        out_w = (w - pw) // sw + 1

        out = np.zeros((batch_size, out_h, out_w, c))

        for i in range(out_h):
            for j in range(out_w):
                region = x[:, i*sh:i*sh+ph, j*sw:j*sw+pw, :]
                out[:, i, j, :] = np.mean(region, axis=(1, 2))

        return out

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """AvgPool2D 反向传播：梯度均匀分配到池化窗口内所有位置"""
        dx = np.zeros_like(self._input)
        batch_size, out_h, out_w, c = grad.shape
        ph, pw = self.pool_size
        sh, sw = self.strides
        pool_area = ph * pw

        for i in range(out_h):
            for j in range(out_w):
                h_start, w_start = i * sh, j * sw
                dx[:, h_start:h_start+ph, w_start:w_start+pw, :] += \
                    grad[:, i:i+1, j:j+1, :] / pool_area

        return dx


class Flatten(Layer):
    """展平层"""

    def __init__(self, name: Optional[str] = None):
        super().__init__(name)
        self.trainable = False

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input_shape = x.shape
        return x.reshape(x.shape[0], -1)

    def backward(self, grad: np.ndarray) -> np.ndarray:
        return grad.reshape(self._input_shape)


class Dropout(Layer):
    """Dropout 层"""

    def __init__(self, rate: float = 0.5, name: Optional[str] = None):
        super().__init__(name)
        self.rate = rate
        self.trainable = False

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        if training and self.rate > 0:
            self._mask = np.random.binomial(1, 1 - self.rate, x.shape) / (1 - self.rate)
            return x * self._mask
        return x

    def backward(self, grad: np.ndarray) -> np.ndarray:
        return grad * self._mask


class BatchNorm(Layer):
    """批归一化层"""

    def __init__(self, momentum: float = 0.99, epsilon: float = 1e-5,
                 name: Optional[str] = None):
        super().__init__(name)
        self.momentum = momentum
        self.epsilon = epsilon

    def build(self, input_shape: Tuple):
        dim = input_shape[-1]
        self._params['gamma'] = np.ones(dim)
        self._params['beta'] = np.zeros(dim)
        self._running_mean = np.zeros(dim)
        self._running_var = np.ones(dim)
        super().build(input_shape)

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input = x
        if training:
            # 对空间维度求均值：支持 2D (batch, features) 和 4D (batch, h, w, c)
            axes = tuple(range(x.ndim - 1))  # 除最后一维外的所有维度
            self._mean = np.mean(x, axis=axes)
            self._var = np.var(x, axis=axes)
            self._running_mean = self.momentum * self._running_mean + (1 - self.momentum) * self._mean
            self._running_var = self.momentum * self._running_var + (1 - self.momentum) * self._var
        else:
            self._mean = self._running_mean
            self._var = self._running_var

        self._std_inv = 1.0 / np.sqrt(self._var + self.epsilon)
        self._x_norm = (x - self._mean) * self._std_inv
        return self._params['gamma'] * self._x_norm + self._params['beta']

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """BatchNorm 反向传播

        使用标准的 BatchNorm 梯度公式：
        dx = (1/N) * gamma * std_inv * (N * dout - sum(dout) - x_norm * sum(dout * x_norm))
        """
        x = self._input
        gamma = self._params['gamma']
        x_norm = self._x_norm
        std_inv = self._std_inv

        # 沿 batch（及空间）维度的样本数
        axes = tuple(range(x.ndim - 1))
        N = np.prod([x.shape[ax] for ax in axes])

        # gamma 和 beta 的梯度
        self._grads['gamma'] = np.sum(grad * x_norm, axis=axes)
        self._grads['beta'] = np.sum(grad, axis=axes)

        # 输入梯度（高效公式，避免中间大矩阵）
        dx_norm = grad * gamma
        dx = (1.0 / N) * std_inv * (
            N * dx_norm
            - np.sum(dx_norm, axis=axes)
            - x_norm * np.sum(dx_norm * x_norm, axis=axes)
        )

        return dx


class LayerNorm(Layer):
    """层归一化"""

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
        self._mean = np.mean(x, axis=-1, keepdims=True)
        self._var = np.var(x, axis=-1, keepdims=True)
        self._std_inv = 1.0 / np.sqrt(self._var + self.epsilon)
        self._x_norm = (x - self._mean) * self._std_inv
        return self._params['gamma'] * self._x_norm + self._params['beta']

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """LayerNorm 反向传播

        与 BatchNorm 类似，但归一化维度是最后一维（特征维度）。
        dx = (1/D) * std_inv * (D * dx_norm - sum(dx_norm) - x_norm * sum(dx_norm * x_norm))
        其中 sum 沿最后一维求和。
        """
        gamma = self._params['gamma']
        x_norm = self._x_norm
        std_inv = self._std_inv
        D = self._input.shape[-1]

        # gamma 和 beta 的梯度：沿除最后一维外的所有维度求和
        axes = tuple(range(self._input.ndim - 1))
        self._grads['gamma'] = np.sum(grad * x_norm, axis=axes)
        self._grads['beta'] = np.sum(grad, axis=axes)

        # 输入梯度
        dx_norm = grad * gamma
        dx = std_inv / D * (
            D * dx_norm
            - np.sum(dx_norm, axis=-1, keepdims=True)
            - x_norm * np.sum(dx_norm * x_norm, axis=-1, keepdims=True)
        )

        return dx


class RNN(Layer):
    """简单 RNN 层"""

    def __init__(self, units: int, activation: str = 'tanh',
                 return_sequences: bool = False, name: Optional[str] = None):
        super().__init__(name)
        self.units = units
        self.activation_name = activation
        self.return_sequences = return_sequences

    def build(self, input_shape: Tuple):
        input_dim = input_shape[-1]
        limit = np.sqrt(6 / (input_dim + self.units))

        self._params['Wx'] = np.random.uniform(-limit, limit, (input_dim, self.units))
        self._params['Wh'] = np.random.uniform(-limit, limit, (self.units, self.units))
        self._params['b'] = np.zeros(self.units)
        super().build(input_shape)

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        from hala.dl.activations import Activation
        self._activation = Activation(self.activation_name)

        batch_size, seq_len, _ = x.shape
        self._input = x
        self._seq_len = seq_len

        # 保存所有时间步的隐藏状态和预激活值用于 BPTT
        h = np.zeros((batch_size, self.units))
        self._h_states = [h]  # h_0, h_1, ..., h_T
        self._pre_activations = []

        for t in range(seq_len):
            z = x[:, t, :] @ self._params['Wx'] + h @ self._params['Wh'] + self._params['b']
            self._pre_activations.append(z)
            h = self._activation(z)
            self._h_states.append(h)

        if self.return_sequences:
            return np.stack(self._h_states[1:], axis=1)
        return h

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """RNN 反向传播 (BPTT - Backpropagation Through Time)

        沿时间维度展开梯度，计算 Wx, Wh, b 的梯度以及输入梯度。
        """
        batch_size = self._input.shape[0]
        seq_len = self._seq_len
        input_dim = self._input.shape[-1]

        self._grads['Wx'] = np.zeros_like(self._params['Wx'])
        self._grads['Wh'] = np.zeros_like(self._params['Wh'])
        self._grads['b'] = np.zeros_like(self._params['b'])
        dx = np.zeros_like(self._input)

        # 初始化隐藏状态梯度
        dh_next = np.zeros((batch_size, self.units))

        if self.return_sequences:
            # grad: (batch, seq_len, units)
            grad_seq = grad
        else:
            # grad: (batch, units) — 只有最后一个时间步有梯度
            grad_seq = np.zeros((batch_size, seq_len, self.units))
            grad_seq[:, -1, :] = grad

        # 从最后一个时间步向前传播
        for t in reversed(range(seq_len)):
            dh = grad_seq[:, t, :] + dh_next

            # 激活函数的导数
            dz = dh * self._activation.derivative(self._pre_activations[t])

            # 参数梯度累加
            self._grads['Wx'] += self._input[:, t, :].T @ dz
            self._grads['Wh'] += self._h_states[t].T @ dz  # h_{t-1}
            self._grads['b'] += np.sum(dz, axis=0)

            # 输入梯度
            dx[:, t, :] = dz @ self._params['Wx'].T

            # 传递到前一个时间步的隐藏状态梯度
            dh_next = dz @ self._params['Wh'].T

        return dx


class LSTM(Layer):
    """LSTM 层"""

    def __init__(self, units: int, return_sequences: bool = False,
                 name: Optional[str] = None):
        super().__init__(name)
        self.units = units
        self.return_sequences = return_sequences

    def build(self, input_shape: Tuple):
        input_dim = input_shape[-1]
        limit = np.sqrt(6 / (input_dim + self.units))

        # 4 个门的权重: input, forget, cell, output
        self._params['Wi'] = np.random.uniform(-limit, limit, (input_dim, self.units * 4))
        self._params['Wh'] = np.random.uniform(-limit, limit, (self.units, self.units * 4))
        self._params['b'] = np.zeros(self.units * 4)
        super().build(input_shape)

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        from hala.dl.activations import sigmoid, tanh

        batch_size, seq_len, _ = x.shape
        self._input = x
        self._seq_len = seq_len

        h = np.zeros((batch_size, self.units))
        c = np.zeros((batch_size, self.units))

        # 保存所有中间状态用于 BPTT
        self._h_states = [h]  # h_0 ... h_T
        self._c_states = [c]  # c_0 ... c_T
        self._gates_i = []
        self._gates_f = []
        self._gates_g = []
        self._gates_o = []
        self._tanh_c = []

        for t in range(seq_len):
            gates = x[:, t, :] @ self._params['Wi'] + h @ self._params['Wh'] + self._params['b']

            i = sigmoid(gates[:, :self.units])
            f = sigmoid(gates[:, self.units:2*self.units])
            g = tanh(gates[:, 2*self.units:3*self.units])
            o = sigmoid(gates[:, 3*self.units:])

            c = f * c + i * g
            tanh_c = tanh(c)
            h = o * tanh_c

            self._gates_i.append(i)
            self._gates_f.append(f)
            self._gates_g.append(g)
            self._gates_o.append(o)
            self._tanh_c.append(tanh_c)
            self._h_states.append(h)
            self._c_states.append(c)

        if self.return_sequences:
            return np.stack(self._h_states[1:], axis=1)
        return h

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """LSTM 反向传播 (BPTT)

        沿时间展开，计算四个门的梯度，累加 Wi, Wh, b 的梯度。
        LSTM 的梯度流通过 cell state 的加法连接，有效缓解梯度消失。
        """
        batch_size = self._input.shape[0]
        seq_len = self._seq_len
        u = self.units

        self._grads['Wi'] = np.zeros_like(self._params['Wi'])
        self._grads['Wh'] = np.zeros_like(self._params['Wh'])
        self._grads['b'] = np.zeros_like(self._params['b'])
        dx = np.zeros_like(self._input)

        dh_next = np.zeros((batch_size, u))
        dc_next = np.zeros((batch_size, u))

        if self.return_sequences:
            grad_seq = grad
        else:
            grad_seq = np.zeros((batch_size, seq_len, u))
            grad_seq[:, -1, :] = grad

        for t in reversed(range(seq_len)):
            dh = grad_seq[:, t, :] + dh_next

            i = self._gates_i[t]
            f = self._gates_f[t]
            g = self._gates_g[t]
            o = self._gates_o[t]
            tanh_c = self._tanh_c[t]
            c_prev = self._c_states[t]  # c_{t-1}

            # dh -> dc: dh/dc = o * (1 - tanh_c^2)
            dc = dh * o * (1 - tanh_c ** 2) + dc_next

            # 四个门的梯度（sigmoid/tanh 的导数）
            di = dc * g * i * (1 - i)           # sigmoid 导数: σ(1-σ)
            df = dc * c_prev * f * (1 - f)
            dg = dc * i * (1 - g ** 2)          # tanh 导数: 1-tanh^2
            do = dh * tanh_c * o * (1 - o)

            # 拼接四个门的梯度: (batch, 4*units)
            dgates = np.concatenate([di, df, dg, do], axis=1)

            # 参数梯度累加
            self._grads['Wi'] += self._input[:, t, :].T @ dgates
            self._grads['Wh'] += self._h_states[t].T @ dgates  # h_{t-1}
            self._grads['b'] += np.sum(dgates, axis=0)

            # 输入梯度
            dx[:, t, :] = dgates @ self._params['Wi'].T

            # 传递到前一个时间步
            dh_next = dgates @ self._params['Wh'].T
            dc_next = dc * f

        return dx


class GRU(Layer):
    """GRU 层"""

    def __init__(self, units: int, return_sequences: bool = False,
                 name: Optional[str] = None):
        super().__init__(name)
        self.units = units
        self.return_sequences = return_sequences

    def build(self, input_shape: Tuple):
        input_dim = input_shape[-1]
        limit = np.sqrt(6 / (input_dim + self.units))

        # 3 个门: reset, update, new
        self._params['Wx'] = np.random.uniform(-limit, limit, (input_dim, self.units * 3))
        self._params['Wh'] = np.random.uniform(-limit, limit, (self.units, self.units * 3))
        self._params['b'] = np.zeros(self.units * 3)
        super().build(input_shape)

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        from hala.dl.activations import sigmoid, tanh

        batch_size, seq_len, _ = x.shape
        self._input = x
        self._seq_len = seq_len

        h = np.zeros((batch_size, self.units))
        u = self.units

        # 保存中间状态用于 BPTT
        self._h_states = [h]
        self._gates_r = []
        self._gates_z = []
        self._gates_n = []
        self._xw_cache = []
        self._hw_cache = []

        for t in range(seq_len):
            xw = x[:, t, :] @ self._params['Wx'] + self._params['b']
            hw = h @ self._params['Wh']

            r = sigmoid(xw[:, :u] + hw[:, :u])
            z = sigmoid(xw[:, u:2*u] + hw[:, u:2*u])
            n = tanh(xw[:, 2*u:] + r * hw[:, 2*u:])

            h = (1 - z) * n + z * h

            self._gates_r.append(r)
            self._gates_z.append(z)
            self._gates_n.append(n)
            self._xw_cache.append(xw)
            self._hw_cache.append(hw)
            self._h_states.append(h)

        if self.return_sequences:
            return np.stack(self._h_states[1:], axis=1)
        return h

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """GRU 反向传播 (BPTT)

        GRU 有三个门：reset (r), update (z), new (n)。
        h_t = (1-z)*n + z*h_{t-1}
        梯度通过 update gate 的线性插值路径流动。
        """
        batch_size = self._input.shape[0]
        seq_len = self._seq_len
        u = self.units
        input_dim = self._input.shape[-1]

        self._grads['Wx'] = np.zeros_like(self._params['Wx'])
        self._grads['Wh'] = np.zeros_like(self._params['Wh'])
        self._grads['b'] = np.zeros_like(self._params['b'])
        dx = np.zeros_like(self._input)

        dh_next = np.zeros((batch_size, u))

        if self.return_sequences:
            grad_seq = grad
        else:
            grad_seq = np.zeros((batch_size, seq_len, u))
            grad_seq[:, -1, :] = grad

        for t in reversed(range(seq_len)):
            dh = grad_seq[:, t, :] + dh_next

            r = self._gates_r[t]
            z = self._gates_z[t]
            n = self._gates_n[t]
            hw = self._hw_cache[t]
            h_prev = self._h_states[t]  # h_{t-1}

            # dh/dz = h_prev - n, dh/dn = (1-z)
            dn = dh * (1 - z) * (1 - n ** 2)  # tanh 导数
            dz = dh * (h_prev - n) * z * (1 - z)  # sigmoid 导数

            # dn/dr: n = tanh(xw_n + r * hw_n), dn/dr = (1-n^2) * hw_n
            # 但 (1-n^2) 已经在 dn 中了，所以：
            dr_input = dn * hw[:, 2*u:]
            dr = dr_input * r * (1 - r)  # sigmoid 导数

            # 拼接三个门的梯度
            dxw = np.zeros((batch_size, 3 * u))
            dxw[:, :u] = dr
            dxw[:, u:2*u] = dz
            dxw[:, 2*u:] = dn

            dhw = np.zeros((batch_size, 3 * u))
            dhw[:, :u] = dr
            dhw[:, u:2*u] = dz
            dhw[:, 2*u:] = dn * r  # reset gate 作用于 hw 的 n 部分

            # 参数梯度
            self._grads['Wx'] += self._input[:, t, :].T @ dxw
            self._grads['Wh'] += h_prev.T @ dhw
            self._grads['b'] += np.sum(dxw, axis=0)

            # 输入梯度
            dx[:, t, :] = dxw @ self._params['Wx'].T

            # 隐藏状态梯度传递到前一个时间步
            dh_next = dh * z + dhw @ self._params['Wh'].T

        return dx


class Embedding(Layer):
    """嵌入层"""

    def __init__(self, input_dim: int, output_dim: int, name: Optional[str] = None):
        super().__init__(name)
        self.input_dim = input_dim
        self.output_dim = output_dim

    def build(self, input_shape: Tuple):
        self._params['W'] = np.random.randn(self.input_dim, self.output_dim) * 0.01
        super().build(input_shape)

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input_indices = x.astype(int)
        return self._params['W'][self._input_indices]

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """Embedding 反向传播

        将梯度散布回嵌入矩阵对应的行。
        同一个 token 出现多次时梯度累加。
        """
        self._grads['W'] = np.zeros_like(self._params['W'])
        indices = self._input_indices.flatten()
        grad_flat = grad.reshape(-1, self.output_dim)
        np.add.at(self._grads['W'], indices, grad_flat)
        # Embedding 层不向下传播梯度（输入是离散索引）
        return np.zeros_like(self._input_indices, dtype=np.float64)


class Add(Layer):
    """加法层（残差连接）"""

    def __init__(self, name: Optional[str] = None):
        super().__init__(name)
        self.trainable = False

    def forward(self, inputs: List[np.ndarray], training: bool = True) -> np.ndarray:
        self._num_inputs = len(inputs)
        return sum(inputs)

    def backward(self, grad: np.ndarray) -> List[np.ndarray]:
        """Add 反向传播：梯度直接复制到每个输入分支"""
        return [grad.copy() for _ in range(self._num_inputs)]


class Concatenate(Layer):
    """拼接层"""

    def __init__(self, axis: int = -1, name: Optional[str] = None):
        super().__init__(name)
        self.axis = axis
        self.trainable = False

    def forward(self, inputs: List[np.ndarray], training: bool = True) -> np.ndarray:
        self._input_shapes = [inp.shape for inp in inputs]
        return np.concatenate(inputs, axis=self.axis)

    def backward(self, grad: np.ndarray) -> List[np.ndarray]:
        """Concatenate 反向传播：沿拼接轴将梯度切分回各个输入"""
        # 计算沿拼接轴的切分点
        axis = self.axis
        split_indices = []
        cumsum = 0
        for shape in self._input_shapes[:-1]:
            cumsum += shape[axis]
            split_indices.append(cumsum)
        return np.split(grad, split_indices, axis=axis)


class Reshape(Layer):
    """重塑层"""

    def __init__(self, target_shape: Tuple, name: Optional[str] = None):
        super().__init__(name)
        self.target_shape = target_shape
        self.trainable = False

    def forward(self, x: np.ndarray, training: bool = True) -> np.ndarray:
        self._input_shape = x.shape
        return x.reshape((x.shape[0],) + self.target_shape)

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """Reshape 反向传播：恢复为原始形状"""
        return grad.reshape(self._input_shape)
