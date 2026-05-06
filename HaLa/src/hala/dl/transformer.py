"""
HaLa Transformer 架构

提供完整的 Transformer 实现。

组件：
- 多头注意力 (Multi-Head Attention)
- 位置编码 (Positional Encoding)
- 前馈网络 (Feed Forward Network)
- Transformer 编码器/解码器
- 完整 Transformer 模型

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable


# ==================== 位置编码 ====================

class PositionalEncoding:
    """
    正弦位置编码

    PE(pos, 2i) = sin(pos / 10000^(2i/d_model))
    PE(pos, 2i+1) = cos(pos / 10000^(2i/d_model))

    Args:
        d_model: 模型维度
        max_len: 最大序列长度
        dropout: Dropout 概率

    Examples:
        >>> pe = PositionalEncoding(d_model=512, max_len=5000)
        >>> x = np.random.randn(32, 100, 512)  # (batch, seq, d_model)
        >>> output = pe.forward(x)
    """

    def __init__(self, d_model: int, max_len: int = 5000, dropout: float = 0.1):
        self.d_model = d_model
        self.max_len = max_len
        self.dropout = dropout

        # 预计算位置编码
        self.pe = self._create_pe(max_len, d_model)
        self.training = True

    def _create_pe(self, max_len: int, d_model: int) -> np.ndarray:
        """创建位置编码矩阵"""
        pe = np.zeros((max_len, d_model))
        position = np.arange(max_len)[:, np.newaxis]
        div_term = np.exp(np.arange(0, d_model, 2) * (-np.log(10000.0) / d_model))

        pe[:, 0::2] = np.sin(position * div_term)
        pe[:, 1::2] = np.cos(position * div_term)

        return pe

    def forward(self, x: np.ndarray) -> np.ndarray:
        """前向传播"""
        seq_len = x.shape[1]
        x = x + self.pe[:seq_len]

        if self.training and self.dropout > 0:
            mask = np.random.binomial(1, 1 - self.dropout, x.shape) / (1 - self.dropout)
            x = x * mask

        return x

    def __call__(self, x: np.ndarray) -> np.ndarray:
        return self.forward(x)


class LearnedPositionalEncoding:
    """
    可学习位置编码

    Args:
        d_model: 模型维度
        max_len: 最大序列长度
    """

    def __init__(self, d_model: int, max_len: int = 5000):
        self.d_model = d_model
        self.max_len = max_len

        # 可学习参数
        self.pe = np.random.randn(max_len, d_model) * 0.02
        self.pe_grad = None

    def forward(self, x: np.ndarray) -> np.ndarray:
        """前向传播"""
        seq_len = x.shape[1]
        self._input = x
        self._seq_len = seq_len
        return x + self.pe[:seq_len]

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """反向传播"""
        if self.pe_grad is None:
            self.pe_grad = np.zeros_like(self.pe)

        # 累积位置编码梯度
        batch_size = grad.shape[0]
        self.pe_grad[:self._seq_len] += np.sum(grad, axis=0)

        return grad

    def __call__(self, x: np.ndarray) -> np.ndarray:
        return self.forward(x)


class RotaryPositionalEncoding:
    """
    旋转位置编码 (RoPE)

    用于现代大语言模型（如 LLaMA）。

    Args:
        d_model: 模型维度
        max_len: 最大序列长度
        base: 基数
    """

    def __init__(self, d_model: int, max_len: int = 5000, base: int = 10000):
        self.d_model = d_model
        self.max_len = max_len
        self.base = base

        # 预计算旋转矩阵
        self.cos_cached, self.sin_cached = self._compute_freqs(max_len, d_model)

    def _compute_freqs(self, max_len: int, d_model: int) -> Tuple[np.ndarray, np.ndarray]:
        """计算频率"""
        inv_freq = 1.0 / (self.base ** (np.arange(0, d_model, 2) / d_model))
        position = np.arange(max_len)
        freqs = np.outer(position, inv_freq)

        cos = np.cos(freqs)
        sin = np.sin(freqs)

        # 扩展到全维度
        cos = np.concatenate([cos, cos], axis=-1)
        sin = np.concatenate([sin, sin], axis=-1)

        return cos, sin

    def _rotate_half(self, x: np.ndarray) -> np.ndarray:
        """旋转一半"""
        d = x.shape[-1] // 2
        x1, x2 = x[..., :d], x[..., d:]
        return np.concatenate([-x2, x1], axis=-1)

    def forward(self, q: np.ndarray, k: np.ndarray,
                start_pos: int = 0) -> Tuple[np.ndarray, np.ndarray]:
        """应用旋转位置编码"""
        seq_len = q.shape[1]

        cos = self.cos_cached[start_pos:start_pos + seq_len]
        sin = self.sin_cached[start_pos:start_pos + seq_len]

        # 扩展维度
        cos = cos[np.newaxis, :, np.newaxis, :]  # (1, seq, 1, d)
        sin = sin[np.newaxis, :, np.newaxis, :]

        q_rotated = q * cos + self._rotate_half(q) * sin
        k_rotated = k * cos + self._rotate_half(k) * sin

        return q_rotated, k_rotated

    def __call__(self, q: np.ndarray, k: np.ndarray,
                 start_pos: int = 0) -> Tuple[np.ndarray, np.ndarray]:
        return self.forward(q, k, start_pos)


# ==================== 注意力机制 ====================

class ScaledDotProductAttention:
    """
    缩放点积注意力

    Attention(Q, K, V) = softmax(QK^T / √d_k) V

    Args:
        dropout: Dropout 概率
    """

    def __init__(self, dropout: float = 0.0):
        self.dropout = dropout
        self.training = True

    def forward(self, query: np.ndarray, key: np.ndarray, value: np.ndarray,
                mask: np.ndarray = None) -> Tuple[np.ndarray, np.ndarray]:
        """
        前向传播

        Args:
            query: (batch, seq_q, d_k)
            key: (batch, seq_k, d_k)
            value: (batch, seq_k, d_v)
            mask: 注意力掩码

        Returns:
            output: (batch, seq_q, d_v)
            attention_weights: (batch, seq_q, seq_k)
        """
        d_k = query.shape[-1]

        # 计算注意力分数
        scores = query @ key.transpose(0, 2, 1) / np.sqrt(d_k)  # (batch, seq_q, seq_k)

        # 应用掩码
        if mask is not None:
            scores = np.where(mask == 0, -1e9, scores)

        # Softmax
        attention_weights = self._softmax(scores)

        # Dropout
        if self.training and self.dropout > 0:
            drop_mask = np.random.binomial(1, 1 - self.dropout, attention_weights.shape)
            attention_weights = attention_weights * drop_mask / (1 - self.dropout)

        # 加权求和
        output = attention_weights @ value

        # 缓存用于反向传播
        self._query = query
        self._key = key
        self._value = value
        self._attention_weights = attention_weights
        self._mask = mask

        return output, attention_weights

    def _softmax(self, x: np.ndarray) -> np.ndarray:
        """数值稳定的 softmax"""
        exp_x = np.exp(x - np.max(x, axis=-1, keepdims=True))
        return exp_x / np.sum(exp_x, axis=-1, keepdims=True)

    def backward(self, grad_output: np.ndarray) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
        """反向传播"""
        # 对 value 的梯度
        grad_value = self._attention_weights.transpose(0, 2, 1) @ grad_output

        # 对 attention_weights 的梯度
        grad_attn = grad_output @ self._value.transpose(0, 2, 1)

        # Softmax 反向传播
        s = self._attention_weights
        grad_scores = s * (grad_attn - np.sum(grad_attn * s, axis=-1, keepdims=True))

        d_k = self._query.shape[-1]
        grad_scores = grad_scores / np.sqrt(d_k)

        # 对 query 和 key 的梯度
        grad_query = grad_scores @ self._key
        grad_key = grad_scores.transpose(0, 2, 1) @ self._query

        return grad_query, grad_key, grad_value

    def __call__(self, query: np.ndarray, key: np.ndarray, value: np.ndarray,
                 mask: np.ndarray = None) -> Tuple[np.ndarray, np.ndarray]:
        return self.forward(query, key, value, mask)


class MultiHeadAttention:
    """
    多头注意力

    MultiHead(Q, K, V) = Concat(head_1, ..., head_h) W^O

    Args:
        d_model: 模型维度
        n_heads: 注意力头数
        dropout: Dropout 概率

    Examples:
        >>> mha = MultiHeadAttention(d_model=512, n_heads=8)
        >>> x = np.random.randn(32, 100, 512)
        >>> output, attn = mha.forward(x, x, x)
    """

    def __init__(self, d_model: int, n_heads: int, dropout: float = 0.0):
        assert d_model % n_heads == 0, "d_model 必须能被 n_heads 整除"

        self.d_model = d_model
        self.n_heads = n_heads
        self.d_k = d_model // n_heads
        self.dropout = dropout

        # 线性投影权重
        scale = np.sqrt(2.0 / (d_model + self.d_k))
        self.W_q = np.random.randn(d_model, d_model) * scale
        self.W_k = np.random.randn(d_model, d_model) * scale
        self.W_v = np.random.randn(d_model, d_model) * scale
        self.W_o = np.random.randn(d_model, d_model) * scale

        # 偏置
        self.b_q = np.zeros(d_model)
        self.b_k = np.zeros(d_model)
        self.b_v = np.zeros(d_model)
        self.b_o = np.zeros(d_model)

        # 梯度
        self.grad_W_q = None
        self.grad_W_k = None
        self.grad_W_v = None
        self.grad_W_o = None
        self.grad_b_q = None
        self.grad_b_k = None
        self.grad_b_v = None
        self.grad_b_o = None

        self.attention = ScaledDotProductAttention(dropout)
        self.training = True

    def _split_heads(self, x: np.ndarray) -> np.ndarray:
        """分割注意力头: (batch, seq, d_model) -> (batch, n_heads, seq, d_k)"""
        batch, seq, _ = x.shape
        x = x.reshape(batch, seq, self.n_heads, self.d_k)
        return x.transpose(0, 2, 1, 3)

    def _concat_heads(self, x: np.ndarray) -> np.ndarray:
        """合并注意力头: (batch, n_heads, seq, d_k) -> (batch, seq, d_model)"""
        batch, _, seq, _ = x.shape
        x = x.transpose(0, 2, 1, 3)
        return x.reshape(batch, seq, self.d_model)

    def forward(self, query: np.ndarray, key: np.ndarray, value: np.ndarray,
                mask: np.ndarray = None) -> Tuple[np.ndarray, np.ndarray]:
        """前向传播"""
        batch_size = query.shape[0]

        # 线性投影
        Q = query @ self.W_q + self.b_q
        K = key @ self.W_k + self.b_k
        V = value @ self.W_v + self.b_v

        # 缓存
        self._query = query
        self._key = key
        self._value = value

        # 分割头
        Q = self._split_heads(Q)
        K = self._split_heads(K)
        V = self._split_heads(V)

        self._Q = Q
        self._K = K
        self._V = V

        # 扩展掩码维度
        if mask is not None:
            if mask.ndim == 3:
                mask = mask[:, np.newaxis, :, :]

        # 注意力计算
        attn_outputs = []
        attn_weights = []

        for h in range(self.n_heads):
            output, weights = self.attention(Q[:, h], K[:, h], V[:, h],
                                             mask[:, h] if mask is not None else None)
            attn_outputs.append(output)
            attn_weights.append(weights)

        # 合并头
        attn_output = np.stack(attn_outputs, axis=1)  # (batch, n_heads, seq, d_k)
        self._attn_output = attn_output

        concat_output = self._concat_heads(attn_output)

        # 输出投影
        output = concat_output @ self.W_o + self.b_o
        self._concat_output = concat_output

        # 平均注意力权重
        mean_attn_weights = np.mean(np.stack(attn_weights, axis=1), axis=1)

        return output, mean_attn_weights

    def backward(self, grad_output: np.ndarray) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
        """反向传播"""
        batch_size = grad_output.shape[0]

        # 输出投影梯度
        self.grad_W_o = self._concat_output.reshape(-1, self.d_model).T @ grad_output.reshape(-1, self.d_model)
        self.grad_b_o = np.sum(grad_output, axis=(0, 1))

        grad_concat = grad_output @ self.W_o.T

        # 分割头梯度
        grad_attn_output = self._split_heads(grad_concat)

        # 注意力反向传播
        grad_Q_list = []
        grad_K_list = []
        grad_V_list = []

        for h in range(self.n_heads):
            # 临时设置注意力层的缓存
            self.attention._query = self._Q[:, h]
            self.attention._key = self._K[:, h]
            self.attention._value = self._V[:, h]

            grad_q, grad_k, grad_v = self.attention.backward(grad_attn_output[:, h])
            grad_Q_list.append(grad_q)
            grad_K_list.append(grad_k)
            grad_V_list.append(grad_v)

        grad_Q = np.stack(grad_Q_list, axis=1)
        grad_K = np.stack(grad_K_list, axis=1)
        grad_V = np.stack(grad_V_list, axis=1)

        # 合并头
        grad_Q = self._concat_heads(grad_Q)
        grad_K = self._concat_heads(grad_K)
        grad_V = self._concat_heads(grad_V)

        # 线性投影梯度
        self.grad_W_q = self._query.reshape(-1, self.d_model).T @ grad_Q.reshape(-1, self.d_model)
        self.grad_W_k = self._key.reshape(-1, self.d_model).T @ grad_K.reshape(-1, self.d_model)
        self.grad_W_v = self._value.reshape(-1, self.d_model).T @ grad_V.reshape(-1, self.d_model)

        self.grad_b_q = np.sum(grad_Q, axis=(0, 1))
        self.grad_b_k = np.sum(grad_K, axis=(0, 1))
        self.grad_b_v = np.sum(grad_V, axis=(0, 1))

        grad_query = grad_Q @ self.W_q.T
        grad_key = grad_K @ self.W_k.T
        grad_value = grad_V @ self.W_v.T

        return grad_query, grad_key, grad_value

    def parameters(self) -> List[np.ndarray]:
        """返回参数列表"""
        return [self.W_q, self.W_k, self.W_v, self.W_o,
                self.b_q, self.b_k, self.b_v, self.b_o]

    def gradients(self) -> List[np.ndarray]:
        """返回梯度列表"""
        return [self.grad_W_q, self.grad_W_k, self.grad_W_v, self.grad_W_o,
                self.grad_b_q, self.grad_b_k, self.grad_b_v, self.grad_b_o]

    def __call__(self, query: np.ndarray, key: np.ndarray, value: np.ndarray,
                 mask: np.ndarray = None) -> Tuple[np.ndarray, np.ndarray]:
        return self.forward(query, key, value, mask)


class CausalSelfAttention:
    """
    因果自注意力（用于 GPT 等自回归模型）

    自动应用因果掩码，防止看到未来信息。

    Args:
        d_model: 模型维度
        n_heads: 注意力头数
        max_len: 最大序列长度
        dropout: Dropout 概率
    """

    def __init__(self, d_model: int, n_heads: int, max_len: int = 2048,
                 dropout: float = 0.0):
        self.mha = MultiHeadAttention(d_model, n_heads, dropout)
        self.max_len = max_len

        # 预计算因果掩码
        self.causal_mask = np.tril(np.ones((max_len, max_len)))

    def forward(self, x: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        """前向传播"""
        seq_len = x.shape[1]
        mask = self.causal_mask[:seq_len, :seq_len]
        mask = mask[np.newaxis, np.newaxis, :, :]  # (1, 1, seq, seq)

        return self.mha(x, x, x, mask)

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """反向传播"""
        grad_q, grad_k, grad_v = self.mha.backward(grad)
        return grad_q + grad_k + grad_v

    def parameters(self) -> List[np.ndarray]:
        return self.mha.parameters()

    def gradients(self) -> List[np.ndarray]:
        return self.mha.gradients()

    def __call__(self, x: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        return self.forward(x)


# ==================== 前馈网络 ====================

class FeedForward:
    """
    前馈网络

    FFN(x) = max(0, xW₁ + b₁)W₂ + b₂

    Args:
        d_model: 模型维度
        d_ff: 前馈层维度
        dropout: Dropout 概率
        activation: 激活函数
    """

    def __init__(self, d_model: int, d_ff: int = None, dropout: float = 0.0,
                 activation: str = 'relu'):
        if d_ff is None:
            d_ff = 4 * d_model

        self.d_model = d_model
        self.d_ff = d_ff
        self.dropout = dropout
        self.activation = activation

        # 权重初始化
        self.W1 = np.random.randn(d_model, d_ff) * np.sqrt(2.0 / d_model)
        self.b1 = np.zeros(d_ff)
        self.W2 = np.random.randn(d_ff, d_model) * np.sqrt(2.0 / d_ff)
        self.b2 = np.zeros(d_model)

        # 梯度
        self.grad_W1 = None
        self.grad_b1 = None
        self.grad_W2 = None
        self.grad_b2 = None

        self.training = True

    def forward(self, x: np.ndarray) -> np.ndarray:
        """前向传播"""
        self._input = x

        # 第一层
        self._z1 = x @ self.W1 + self.b1

        # 激活函数
        if self.activation == 'relu':
            self._a1 = np.maximum(0, self._z1)
        elif self.activation == 'gelu':
            self._a1 = self._gelu(self._z1)
        elif self.activation == 'swish':
            self._a1 = self._z1 * self._sigmoid(self._z1)
        else:
            self._a1 = np.maximum(0, self._z1)

        # Dropout
        if self.training and self.dropout > 0:
            self._drop_mask = np.random.binomial(1, 1 - self.dropout, self._a1.shape)
            self._a1 = self._a1 * self._drop_mask / (1 - self.dropout)

        # 第二层
        output = self._a1 @ self.W2 + self.b2

        return output

    def _gelu(self, x: np.ndarray) -> np.ndarray:
        """GELU 激活"""
        return 0.5 * x * (1 + np.tanh(np.sqrt(2 / np.pi) * (x + 0.044715 * x ** 3)))

    def _sigmoid(self, x: np.ndarray) -> np.ndarray:
        """Sigmoid"""
        return 1 / (1 + np.exp(-np.clip(x, -500, 500)))

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """反向传播"""
        # 第二层梯度
        self.grad_W2 = self._a1.reshape(-1, self.d_ff).T @ grad.reshape(-1, self.d_model)
        self.grad_b2 = np.sum(grad, axis=(0, 1)) if grad.ndim == 3 else np.sum(grad, axis=0)

        grad_a1 = grad @ self.W2.T

        # Dropout 反向
        if self.training and self.dropout > 0:
            grad_a1 = grad_a1 * self._drop_mask / (1 - self.dropout)

        # 激活函数反向
        if self.activation == 'relu':
            grad_z1 = grad_a1 * (self._z1 > 0)
        elif self.activation == 'gelu':
            # GELU 近似导数
            c = np.sqrt(2 / np.pi)
            tanh_arg = c * (self._z1 + 0.044715 * self._z1 ** 3)
            tanh_val = np.tanh(tanh_arg)
            sech2 = 1 - tanh_val ** 2
            gelu_prime = 0.5 * (1 + tanh_val) + 0.5 * self._z1 * sech2 * c * (1 + 0.134145 * self._z1 ** 2)
            grad_z1 = grad_a1 * gelu_prime
        else:
            grad_z1 = grad_a1 * (self._z1 > 0)

        # 第一层梯度
        self.grad_W1 = self._input.reshape(-1, self.d_model).T @ grad_z1.reshape(-1, self.d_ff)
        self.grad_b1 = np.sum(grad_z1, axis=(0, 1)) if grad_z1.ndim == 3 else np.sum(grad_z1, axis=0)

        grad_input = grad_z1 @ self.W1.T

        return grad_input

    def parameters(self) -> List[np.ndarray]:
        return [self.W1, self.b1, self.W2, self.b2]

    def gradients(self) -> List[np.ndarray]:
        return [self.grad_W1, self.grad_b1, self.grad_W2, self.grad_b2]

    def __call__(self, x: np.ndarray) -> np.ndarray:
        return self.forward(x)


class GatedFeedForward:
    """
    门控前馈网络 (SwiGLU)

    用于 LLaMA 等现代模型。

    FFN(x) = (xW₁ * σ(xW_gate)) W₂
    """

    def __init__(self, d_model: int, d_ff: int = None, dropout: float = 0.0):
        if d_ff is None:
            d_ff = int(8 / 3 * d_model)  # LLaMA 使用的比例

        self.d_model = d_model
        self.d_ff = d_ff
        self.dropout = dropout

        self.W1 = np.random.randn(d_model, d_ff) * np.sqrt(2.0 / d_model)
        self.W_gate = np.random.randn(d_model, d_ff) * np.sqrt(2.0 / d_model)
        self.W2 = np.random.randn(d_ff, d_model) * np.sqrt(2.0 / d_ff)

        self.training = True

    def _silu(self, x: np.ndarray) -> np.ndarray:
        """SiLU (Swish) 激活"""
        return x * (1 / (1 + np.exp(-np.clip(x, -500, 500))))

    def forward(self, x: np.ndarray) -> np.ndarray:
        """前向传播"""
        self._input = x

        self._h1 = x @ self.W1
        self._gate = x @ self.W_gate
        self._gate_activated = self._silu(self._gate)

        self._h = self._h1 * self._gate_activated

        if self.training and self.dropout > 0:
            self._drop_mask = np.random.binomial(1, 1 - self.dropout, self._h.shape)
            self._h = self._h * self._drop_mask / (1 - self.dropout)

        output = self._h @ self.W2
        return output

    def __call__(self, x: np.ndarray) -> np.ndarray:
        return self.forward(x)


# ==================== 层归一化 ====================

class LayerNorm:
    """
    层归一化

    Args:
        d_model: 特征维度
        eps: 数值稳定性常数
    """

    def __init__(self, d_model: int, eps: float = 1e-6):
        self.d_model = d_model
        self.eps = eps

        self.gamma = np.ones(d_model)
        self.beta = np.zeros(d_model)

        self.grad_gamma = None
        self.grad_beta = None

    def forward(self, x: np.ndarray) -> np.ndarray:
        """前向传播"""
        self._input = x
        self._mean = np.mean(x, axis=-1, keepdims=True)
        self._var = np.var(x, axis=-1, keepdims=True)
        self._std = np.sqrt(self._var + self.eps)
        self._x_norm = (x - self._mean) / self._std

        return self.gamma * self._x_norm + self.beta

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """反向传播"""
        n = self.d_model

        self.grad_gamma = np.sum(grad * self._x_norm, axis=tuple(range(grad.ndim - 1)))
        self.grad_beta = np.sum(grad, axis=tuple(range(grad.ndim - 1)))

        dx_norm = grad * self.gamma
        dvar = np.sum(dx_norm * (self._input - self._mean) * -0.5 * (self._var + self.eps) ** (-1.5),
                      axis=-1, keepdims=True)
        dmean = np.sum(dx_norm * -1 / self._std, axis=-1, keepdims=True) + \
                dvar * np.mean(-2 * (self._input - self._mean), axis=-1, keepdims=True)

        dx = dx_norm / self._std + dvar * 2 * (self._input - self._mean) / n + dmean / n

        return dx

    def parameters(self) -> List[np.ndarray]:
        return [self.gamma, self.beta]

    def gradients(self) -> List[np.ndarray]:
        return [self.grad_gamma, self.grad_beta]

    def __call__(self, x: np.ndarray) -> np.ndarray:
        return self.forward(x)


class RMSNorm:
    """
    RMS 归一化

    用于 LLaMA 等现代模型。

    RMSNorm(x) = x / RMS(x) * γ
    """

    def __init__(self, d_model: int, eps: float = 1e-6):
        self.d_model = d_model
        self.eps = eps
        self.gamma = np.ones(d_model)
        self.grad_gamma = None

    def forward(self, x: np.ndarray) -> np.ndarray:
        """前向传播"""
        self._input = x
        self._rms = np.sqrt(np.mean(x ** 2, axis=-1, keepdims=True) + self.eps)
        self._x_norm = x / self._rms
        return self.gamma * self._x_norm

    def backward(self, grad: np.ndarray) -> np.ndarray:
        """反向传播"""
        self.grad_gamma = np.sum(grad * self._x_norm, axis=tuple(range(grad.ndim - 1)))

        n = self.d_model
        dx_norm = grad * self.gamma
        d_rms = np.sum(dx_norm * self._input * -1 / (self._rms ** 2), axis=-1, keepdims=True)
        dx = dx_norm / self._rms + d_rms * self._input / (n * self._rms)

        return dx

    def parameters(self) -> List[np.ndarray]:
        return [self.gamma]

    def gradients(self) -> List[np.ndarray]:
        return [self.grad_gamma]

    def __call__(self, x: np.ndarray) -> np.ndarray:
        return self.forward(x)


# ==================== Transformer 块 ====================

class TransformerEncoderLayer:
    """
    Transformer 编码器层

    包含自注意力和前馈网络。

    Args:
        d_model: 模型维度
        n_heads: 注意力头数
        d_ff: 前馈层维度
        dropout: Dropout 概率
        activation: 激活函数
        norm_first: 是否使用 Pre-LN 结构
    """

    def __init__(self, d_model: int, n_heads: int, d_ff: int = None,
                 dropout: float = 0.1, activation: str = 'relu',
                 norm_first: bool = False):
        if d_ff is None:
            d_ff = 4 * d_model

        self.d_model = d_model
        self.n_heads = n_heads
        self.norm_first = norm_first

        self.self_attn = MultiHeadAttention(d_model, n_heads, dropout)
        self.ffn = FeedForward(d_model, d_ff, dropout, activation)

        self.norm1 = LayerNorm(d_model)
        self.norm2 = LayerNorm(d_model)

        self.dropout = dropout
        self.training = True

    def forward(self, x: np.ndarray, mask: np.ndarray = None) -> np.ndarray:
        """前向传播"""
        if self.norm_first:
            # Pre-LN 结构
            x_norm = self.norm1(x)
            attn_out, _ = self.self_attn(x_norm, x_norm, x_norm, mask)
            x = x + self._dropout(attn_out)

            x_norm = self.norm2(x)
            ffn_out = self.ffn(x_norm)
            x = x + self._dropout(ffn_out)
        else:
            # Post-LN 结构
            attn_out, _ = self.self_attn(x, x, x, mask)
            x = self.norm1(x + self._dropout(attn_out))

            ffn_out = self.ffn(x)
            x = self.norm2(x + self._dropout(ffn_out))

        return x

    def _dropout(self, x: np.ndarray) -> np.ndarray:
        """应用 Dropout"""
        if self.training and self.dropout > 0:
            mask = np.random.binomial(1, 1 - self.dropout, x.shape)
            return x * mask / (1 - self.dropout)
        return x

    def parameters(self) -> List[np.ndarray]:
        params = []
        params.extend(self.self_attn.parameters())
        params.extend(self.ffn.parameters())
        params.extend(self.norm1.parameters())
        params.extend(self.norm2.parameters())
        return params

    def __call__(self, x: np.ndarray, mask: np.ndarray = None) -> np.ndarray:
        return self.forward(x, mask)


class TransformerDecoderLayer:
    """
    Transformer 解码器层

    包含自注意力、交叉注意力和前馈网络。

    Args:
        d_model: 模型维度
        n_heads: 注意力头数
        d_ff: 前馈层维度
        dropout: Dropout 概率
        activation: 激活函数
    """

    def __init__(self, d_model: int, n_heads: int, d_ff: int = None,
                 dropout: float = 0.1, activation: str = 'relu',
                 norm_first: bool = False):
        if d_ff is None:
            d_ff = 4 * d_model

        self.d_model = d_model
        self.n_heads = n_heads
        self.norm_first = norm_first

        self.self_attn = MultiHeadAttention(d_model, n_heads, dropout)
        self.cross_attn = MultiHeadAttention(d_model, n_heads, dropout)
        self.ffn = FeedForward(d_model, d_ff, dropout, activation)

        self.norm1 = LayerNorm(d_model)
        self.norm2 = LayerNorm(d_model)
        self.norm3 = LayerNorm(d_model)

        self.dropout = dropout
        self.training = True

    def forward(self, x: np.ndarray, memory: np.ndarray,
                tgt_mask: np.ndarray = None,
                memory_mask: np.ndarray = None) -> np.ndarray:
        """前向传播"""
        if self.norm_first:
            # 自注意力
            x_norm = self.norm1(x)
            attn_out, _ = self.self_attn(x_norm, x_norm, x_norm, tgt_mask)
            x = x + self._dropout(attn_out)

            # 交叉注意力
            x_norm = self.norm2(x)
            cross_out, _ = self.cross_attn(x_norm, memory, memory, memory_mask)
            x = x + self._dropout(cross_out)

            # 前馈网络
            x_norm = self.norm3(x)
            ffn_out = self.ffn(x_norm)
            x = x + self._dropout(ffn_out)
        else:
            # 自注意力
            attn_out, _ = self.self_attn(x, x, x, tgt_mask)
            x = self.norm1(x + self._dropout(attn_out))

            # 交叉注意力
            cross_out, _ = self.cross_attn(x, memory, memory, memory_mask)
            x = self.norm2(x + self._dropout(cross_out))

            # 前馈网络
            ffn_out = self.ffn(x)
            x = self.norm3(x + self._dropout(ffn_out))

        return x

    def _dropout(self, x: np.ndarray) -> np.ndarray:
        if self.training and self.dropout > 0:
            mask = np.random.binomial(1, 1 - self.dropout, x.shape)
            return x * mask / (1 - self.dropout)
        return x

    def parameters(self) -> List[np.ndarray]:
        params = []
        params.extend(self.self_attn.parameters())
        params.extend(self.cross_attn.parameters())
        params.extend(self.ffn.parameters())
        params.extend(self.norm1.parameters())
        params.extend(self.norm2.parameters())
        params.extend(self.norm3.parameters())
        return params

    def __call__(self, x: np.ndarray, memory: np.ndarray,
                 tgt_mask: np.ndarray = None,
                 memory_mask: np.ndarray = None) -> np.ndarray:
        return self.forward(x, memory, tgt_mask, memory_mask)


# ==================== 完整 Transformer ====================

class TransformerEncoder:
    """
    Transformer 编码器

    Args:
        d_model: 模型维度
        n_heads: 注意力头数
        n_layers: 层数
        d_ff: 前馈层维度
        dropout: Dropout 概率
    """

    def __init__(self, d_model: int, n_heads: int, n_layers: int,
                 d_ff: int = None, dropout: float = 0.1,
                 activation: str = 'relu', norm_first: bool = False):
        self.layers = [
            TransformerEncoderLayer(d_model, n_heads, d_ff, dropout, activation, norm_first)
            for _ in range(n_layers)
        ]
        self.norm = LayerNorm(d_model)

    def forward(self, x: np.ndarray, mask: np.ndarray = None) -> np.ndarray:
        """前向传播"""
        for layer in self.layers:
            x = layer(x, mask)
        return self.norm(x)

    def parameters(self) -> List[np.ndarray]:
        params = []
        for layer in self.layers:
            params.extend(layer.parameters())
        params.extend(self.norm.parameters())
        return params

    def __call__(self, x: np.ndarray, mask: np.ndarray = None) -> np.ndarray:
        return self.forward(x, mask)


class TransformerDecoder:
    """
    Transformer 解码器

    Args:
        d_model: 模型维度
        n_heads: 注意力头数
        n_layers: 层数
        d_ff: 前馈层维度
        dropout: Dropout 概率
    """

    def __init__(self, d_model: int, n_heads: int, n_layers: int,
                 d_ff: int = None, dropout: float = 0.1,
                 activation: str = 'relu', norm_first: bool = False):
        self.layers = [
            TransformerDecoderLayer(d_model, n_heads, d_ff, dropout, activation, norm_first)
            for _ in range(n_layers)
        ]
        self.norm = LayerNorm(d_model)

    def forward(self, x: np.ndarray, memory: np.ndarray,
                tgt_mask: np.ndarray = None,
                memory_mask: np.ndarray = None) -> np.ndarray:
        """前向传播"""
        for layer in self.layers:
            x = layer(x, memory, tgt_mask, memory_mask)
        return self.norm(x)

    def parameters(self) -> List[np.ndarray]:
        params = []
        for layer in self.layers:
            params.extend(layer.parameters())
        params.extend(self.norm.parameters())
        return params

    def __call__(self, x: np.ndarray, memory: np.ndarray,
                 tgt_mask: np.ndarray = None,
                 memory_mask: np.ndarray = None) -> np.ndarray:
        return self.forward(x, memory, tgt_mask, memory_mask)


class Transformer:
    """
    完整 Transformer 模型

    Args:
        src_vocab_size: 源词汇表大小
        tgt_vocab_size: 目标词汇表大小
        d_model: 模型维度
        n_heads: 注意力头数
        n_encoder_layers: 编码器层数
        n_decoder_layers: 解码器层数
        d_ff: 前馈层维度
        dropout: Dropout 概率
        max_len: 最大序列长度

    Examples:
        >>> transformer = Transformer(
        ...     src_vocab_size=10000,
        ...     tgt_vocab_size=10000,
        ...     d_model=512,
        ...     n_heads=8,
        ...     n_encoder_layers=6,
        ...     n_decoder_layers=6
        ... )
        >>> src = np.random.randint(0, 10000, (32, 100))
        >>> tgt = np.random.randint(0, 10000, (32, 50))
        >>> output = transformer(src, tgt)
    """

    def __init__(self, src_vocab_size: int, tgt_vocab_size: int,
                 d_model: int = 512, n_heads: int = 8,
                 n_encoder_layers: int = 6, n_decoder_layers: int = 6,
                 d_ff: int = 2048, dropout: float = 0.1,
                 max_len: int = 5000):
        self.d_model = d_model

        # 词嵌入
        self.src_embedding = np.random.randn(src_vocab_size, d_model) * 0.02
        self.tgt_embedding = np.random.randn(tgt_vocab_size, d_model) * 0.02

        # 位置编码
        self.pos_encoding = PositionalEncoding(d_model, max_len, dropout)

        # 编码器和解码器
        self.encoder = TransformerEncoder(d_model, n_heads, n_encoder_layers,
                                          d_ff, dropout)
        self.decoder = TransformerDecoder(d_model, n_heads, n_decoder_layers,
                                          d_ff, dropout)

        # 输出层
        self.output_projection = np.random.randn(d_model, tgt_vocab_size) * np.sqrt(2.0 / d_model)

        self.training = True

    def _generate_square_subsequent_mask(self, size: int) -> np.ndarray:
        """生成因果掩码"""
        return np.tril(np.ones((size, size)))

    def forward(self, src: np.ndarray, tgt: np.ndarray,
                src_mask: np.ndarray = None,
                tgt_mask: np.ndarray = None,
                memory_mask: np.ndarray = None) -> np.ndarray:
        """
        前向传播

        Args:
            src: 源序列 (batch, src_len)
            tgt: 目标序列 (batch, tgt_len)
            src_mask: 源序列掩码
            tgt_mask: 目标序列掩码（因果）
            memory_mask: 交叉注意力掩码

        Returns:
            output: (batch, tgt_len, tgt_vocab_size)
        """
        # 嵌入
        src_emb = self.src_embedding[src] * np.sqrt(self.d_model)
        tgt_emb = self.tgt_embedding[tgt] * np.sqrt(self.d_model)

        # 位置编码
        src_emb = self.pos_encoding(src_emb)
        tgt_emb = self.pos_encoding(tgt_emb)

        # 生成因果掩码
        if tgt_mask is None:
            tgt_len = tgt.shape[1]
            tgt_mask = self._generate_square_subsequent_mask(tgt_len)
            tgt_mask = tgt_mask[np.newaxis, np.newaxis, :, :]

        # 编码
        memory = self.encoder(src_emb, src_mask)

        # 解码
        decoder_output = self.decoder(tgt_emb, memory, tgt_mask, memory_mask)

        # 输出投影
        output = decoder_output @ self.output_projection

        return output

    def parameters(self) -> List[np.ndarray]:
        params = [self.src_embedding, self.tgt_embedding, self.output_projection]
        params.extend(self.encoder.parameters())
        params.extend(self.decoder.parameters())
        return params

    def __call__(self, src: np.ndarray, tgt: np.ndarray,
                 src_mask: np.ndarray = None,
                 tgt_mask: np.ndarray = None,
                 memory_mask: np.ndarray = None) -> np.ndarray:
        return self.forward(src, tgt, src_mask, tgt_mask, memory_mask)


# ==================== GPT 风格模型 ====================

class GPT:
    """
    GPT 风格的解码器模型

    仅使用解码器的自回归语言模型。

    Args:
        vocab_size: 词汇表大小
        d_model: 模型维度
        n_heads: 注意力头数
        n_layers: 层数
        d_ff: 前馈层维度
        max_len: 最大序列长度
        dropout: Dropout 概率
    """

    def __init__(self, vocab_size: int, d_model: int = 768,
                 n_heads: int = 12, n_layers: int = 12,
                 d_ff: int = None, max_len: int = 1024,
                 dropout: float = 0.1):
        if d_ff is None:
            d_ff = 4 * d_model

        self.vocab_size = vocab_size
        self.d_model = d_model
        self.max_len = max_len

        # 词嵌入和位置嵌入
        self.token_embedding = np.random.randn(vocab_size, d_model) * 0.02
        self.position_embedding = np.random.randn(max_len, d_model) * 0.02

        # Transformer 块
        self.layers = [
            TransformerEncoderLayer(d_model, n_heads, d_ff, dropout, 'gelu', norm_first=True)
            for _ in range(n_layers)
        ]

        # 最终层归一化
        self.ln_f = LayerNorm(d_model)

        # 输出层（与词嵌入共享权重）
        self.lm_head = self.token_embedding.T

        # 因果掩码
        self.causal_mask = np.tril(np.ones((max_len, max_len)))

        self.training = True

    def forward(self, x: np.ndarray) -> np.ndarray:
        """
        前向传播

        Args:
            x: 输入序列 (batch, seq_len)

        Returns:
            logits: (batch, seq_len, vocab_size)
        """
        batch_size, seq_len = x.shape

        # 嵌入
        token_emb = self.token_embedding[x]
        pos_emb = self.position_embedding[:seq_len]
        h = token_emb + pos_emb

        # 因果掩码
        mask = self.causal_mask[:seq_len, :seq_len]
        mask = mask[np.newaxis, np.newaxis, :, :]

        # Transformer 块
        for layer in self.layers:
            h = layer(h, mask)

        # 最终归一化
        h = self.ln_f(h)

        # 语言模型头
        logits = h @ self.lm_head

        return logits

    def generate(self, prompt: np.ndarray, max_new_tokens: int = 100,
                 temperature: float = 1.0, top_k: int = None,
                 top_p: float = None) -> np.ndarray:
        """
        自回归生成

        Args:
            prompt: 提示序列 (1, prompt_len)
            max_new_tokens: 最大生成 token 数
            temperature: 采样温度
            top_k: Top-K 采样
            top_p: Top-P（核）采样

        Returns:
            生成的序列
        """
        self.training = False
        x = prompt.copy()

        for _ in range(max_new_tokens):
            # 截断到最大长度
            x_cond = x if x.shape[1] <= self.max_len else x[:, -self.max_len:]

            # 前向传播
            logits = self.forward(x_cond)
            logits = logits[:, -1, :] / temperature

            # Top-K 采样
            if top_k is not None:
                indices = np.argsort(logits, axis=-1)[:, :-top_k]
                for b in range(logits.shape[0]):
                    logits[b, indices[b]] = -np.inf

            # Top-P 采样
            if top_p is not None:
                sorted_indices = np.argsort(logits, axis=-1)[:, ::-1]
                sorted_logits = np.take_along_axis(logits, sorted_indices, axis=-1)
                cumulative_probs = np.cumsum(self._softmax(sorted_logits), axis=-1)
                sorted_indices_to_remove = cumulative_probs > top_p
                sorted_indices_to_remove[:, 1:] = sorted_indices_to_remove[:, :-1].copy()
                sorted_indices_to_remove[:, 0] = False

                for b in range(logits.shape[0]):
                    logits[b, sorted_indices[b, sorted_indices_to_remove[b]]] = -np.inf

            # 采样
            probs = self._softmax(logits)
            next_token = np.array([np.random.choice(self.vocab_size, p=p) for p in probs])
            next_token = next_token.reshape(-1, 1)

            # 拼接
            x = np.concatenate([x, next_token], axis=1)

        return x

    def _softmax(self, x: np.ndarray) -> np.ndarray:
        """Softmax"""
        exp_x = np.exp(x - np.max(x, axis=-1, keepdims=True))
        return exp_x / np.sum(exp_x, axis=-1, keepdims=True)

    def parameters(self) -> List[np.ndarray]:
        params = [self.token_embedding, self.position_embedding]
        for layer in self.layers:
            params.extend(layer.parameters())
        params.extend(self.ln_f.parameters())
        return params

    def __call__(self, x: np.ndarray) -> np.ndarray:
        return self.forward(x)


# ==================== BERT 风格模型 ====================

class BERT:
    """
    BERT 风格的编码器模型

    Args:
        vocab_size: 词汇表大小
        d_model: 模型维度
        n_heads: 注意力头数
        n_layers: 层数
        d_ff: 前馈层维度
        max_len: 最大序列长度
        dropout: Dropout 概率
    """

    def __init__(self, vocab_size: int, d_model: int = 768,
                 n_heads: int = 12, n_layers: int = 12,
                 d_ff: int = 3072, max_len: int = 512,
                 dropout: float = 0.1):
        self.vocab_size = vocab_size
        self.d_model = d_model

        # 嵌入层
        self.token_embedding = np.random.randn(vocab_size, d_model) * 0.02
        self.position_embedding = np.random.randn(max_len, d_model) * 0.02
        self.segment_embedding = np.random.randn(2, d_model) * 0.02

        # 嵌入层归一化
        self.emb_norm = LayerNorm(d_model)

        # Transformer 编码器
        self.encoder = TransformerEncoder(d_model, n_heads, n_layers,
                                          d_ff, dropout, 'gelu')

        # MLM 头
        self.mlm_dense = np.random.randn(d_model, d_model) * np.sqrt(2.0 / d_model)
        self.mlm_norm = LayerNorm(d_model)
        self.mlm_head = self.token_embedding.T

        # NSP 头
        self.nsp_dense = np.random.randn(d_model, 2) * np.sqrt(2.0 / d_model)

        self.training = True

    def forward(self, input_ids: np.ndarray,
                segment_ids: np.ndarray = None,
                attention_mask: np.ndarray = None) -> Tuple[np.ndarray, np.ndarray]:
        """
        前向传播

        Args:
            input_ids: 输入 token ID (batch, seq_len)
            segment_ids: 段 ID (batch, seq_len)
            attention_mask: 注意力掩码

        Returns:
            last_hidden_state: (batch, seq_len, d_model)
            pooled_output: (batch, d_model) - CLS token 的表示
        """
        batch_size, seq_len = input_ids.shape

        # Token 嵌入
        token_emb = self.token_embedding[input_ids]

        # 位置嵌入
        positions = np.arange(seq_len)
        pos_emb = self.position_embedding[positions]

        # 段嵌入
        if segment_ids is None:
            segment_ids = np.zeros_like(input_ids)
        seg_emb = self.segment_embedding[segment_ids]

        # 组合嵌入
        embeddings = token_emb + pos_emb + seg_emb
        embeddings = self.emb_norm(embeddings)

        # 编码
        hidden_states = self.encoder(embeddings, attention_mask)

        # 池化（取 CLS token）
        pooled_output = hidden_states[:, 0]

        return hidden_states, pooled_output

    def get_mlm_logits(self, hidden_states: np.ndarray) -> np.ndarray:
        """获取 MLM logits"""
        h = hidden_states @ self.mlm_dense
        h = self._gelu(h)
        h = self.mlm_norm(h)
        return h @ self.mlm_head

    def get_nsp_logits(self, pooled_output: np.ndarray) -> np.ndarray:
        """获取 NSP logits"""
        return pooled_output @ self.nsp_dense

    def _gelu(self, x: np.ndarray) -> np.ndarray:
        """GELU 激活"""
        return 0.5 * x * (1 + np.tanh(np.sqrt(2 / np.pi) * (x + 0.044715 * x ** 3)))

    def parameters(self) -> List[np.ndarray]:
        params = [self.token_embedding, self.position_embedding, self.segment_embedding,
                  self.mlm_dense, self.nsp_dense]
        params.extend(self.emb_norm.parameters())
        params.extend(self.encoder.parameters())
        params.extend(self.mlm_norm.parameters())
        return params

    def __call__(self, input_ids: np.ndarray,
                 segment_ids: np.ndarray = None,
                 attention_mask: np.ndarray = None) -> Tuple[np.ndarray, np.ndarray]:
        return self.forward(input_ids, segment_ids, attention_mask)


# ==================== Vision Transformer ====================

class PatchEmbedding:
    """
    图像块嵌入

    将图像分割成块并嵌入。

    Args:
        img_size: 图像大小
        patch_size: 块大小
        in_channels: 输入通道数
        d_model: 嵌入维度
    """

    def __init__(self, img_size: int = 224, patch_size: int = 16,
                 in_channels: int = 3, d_model: int = 768):
        self.img_size = img_size
        self.patch_size = patch_size
        self.n_patches = (img_size // patch_size) ** 2

        # 卷积投影
        self.proj = np.random.randn(in_channels * patch_size * patch_size, d_model) * 0.02

    def forward(self, x: np.ndarray) -> np.ndarray:
        """
        前向传播

        Args:
            x: 输入图像 (batch, channels, height, width)

        Returns:
            patches: (batch, n_patches, d_model)
        """
        batch_size, channels, height, width = x.shape

        # 分割成块
        patches = []
        for i in range(0, height, self.patch_size):
            for j in range(0, width, self.patch_size):
                patch = x[:, :, i:i + self.patch_size, j:j + self.patch_size]
                patch = patch.reshape(batch_size, -1)
                patches.append(patch)

        patches = np.stack(patches, axis=1)  # (batch, n_patches, patch_dim)

        # 线性投影
        return patches @ self.proj

    def __call__(self, x: np.ndarray) -> np.ndarray:
        return self.forward(x)


class ViT:
    """
    Vision Transformer

    Args:
        img_size: 图像大小
        patch_size: 块大小
        in_channels: 输入通道数
        n_classes: 分类数
        d_model: 模型维度
        n_heads: 注意力头数
        n_layers: 层数
        d_ff: 前馈层维度
        dropout: Dropout 概率
    """

    def __init__(self, img_size: int = 224, patch_size: int = 16,
                 in_channels: int = 3, n_classes: int = 1000,
                 d_model: int = 768, n_heads: int = 12,
                 n_layers: int = 12, d_ff: int = 3072,
                 dropout: float = 0.1):
        self.d_model = d_model
        n_patches = (img_size // patch_size) ** 2

        # 块嵌入
        self.patch_embed = PatchEmbedding(img_size, patch_size, in_channels, d_model)

        # CLS token
        self.cls_token = np.random.randn(1, 1, d_model) * 0.02

        # 位置嵌入
        self.pos_embedding = np.random.randn(1, n_patches + 1, d_model) * 0.02

        # Transformer 编码器
        self.encoder = TransformerEncoder(d_model, n_heads, n_layers,
                                          d_ff, dropout, 'gelu', norm_first=True)

        # 分类头
        self.head = np.random.randn(d_model, n_classes) * np.sqrt(2.0 / d_model)

        self.training = True

    def forward(self, x: np.ndarray) -> np.ndarray:
        """
        前向传播

        Args:
            x: 输入图像 (batch, channels, height, width)

        Returns:
            logits: (batch, n_classes)
        """
        batch_size = x.shape[0]

        # 块嵌入
        patches = self.patch_embed(x)

        # 添加 CLS token
        cls_tokens = np.repeat(self.cls_token, batch_size, axis=0)
        patches = np.concatenate([cls_tokens, patches], axis=1)

        # 添加位置嵌入
        patches = patches + self.pos_embedding

        # Transformer 编码
        hidden_states = self.encoder(patches)

        # 分类（使用 CLS token）
        cls_output = hidden_states[:, 0]
        logits = cls_output @ self.head

        return logits

    def parameters(self) -> List[np.ndarray]:
        params = [self.patch_embed.proj, self.cls_token, self.pos_embedding, self.head]
        params.extend(self.encoder.parameters())
        return params

    def __call__(self, x: np.ndarray) -> np.ndarray:
        return self.forward(x)


# ==================== 导出 ====================

__all__ = [
    # 位置编码
    'PositionalEncoding', 'LearnedPositionalEncoding', 'RotaryPositionalEncoding',

    # 注意力
    'ScaledDotProductAttention', 'MultiHeadAttention', 'CausalSelfAttention',

    # 前馈网络
    'FeedForward', 'GatedFeedForward',

    # 归一化
    'LayerNorm', 'RMSNorm',

    # Transformer 组件
    'TransformerEncoderLayer', 'TransformerDecoderLayer',
    'TransformerEncoder', 'TransformerDecoder', 'Transformer',

    # 预训练模型架构
    'GPT', 'BERT', 'ViT',

    # Vision Transformer
    'PatchEmbedding',
]
