"""
HaLa 深度学习模块

提供神经网络构建、训练和推理功能，对标 PyTorch + MATLAB Deep Learning Toolbox。

核心功能：
- 自动微分 (Autograd)
- 神经网络层 (Layers)
- 激活函数 (Activations)
- 损失函数 (Losses)
- 优化器 (Optimizers)
- Transformer 架构
- 预训练模型架构 (GPT, BERT, ViT)

所有代码从底层实现。
"""

from hala.dl.autograd import (
    # 核心类
    Tensor, Parameter, ParameterList, ParameterDict,
    # 创建函数
    tensor, zeros, ones, randn, rand,
    arange, linspace, eye,
    # 操作函数
    cat, stack, split, where, clamp,
    # 上下文管理
    no_grad, enable_grad, is_grad_enabled,
)
from hala.dl.layers import (
    Layer, Dense, Conv2D, Conv1D, MaxPool2D, AvgPool2D,
    Flatten, Dropout, BatchNorm, LayerNorm,
    RNN, LSTM, GRU, Embedding,
    Add, Concatenate, Reshape,
)
from hala.dl.layers_advanced import (
    GlobalAvgPool2D, GlobalMaxPool2D,
    ConvTranspose2d, DepthwiseConv2D, SeparableConv2D,
    DilatedConv2D,
    AdaptiveAvgPool2D, AdaptiveMaxPool2D,
    PixelShuffle, PixelUnshuffle,
    InstanceNorm, GroupNorm,
    SEBlock, ResidualBlock,
    Upsample2D, ZeroPad2D, ReflectionPad2D,
    SpatialDropout2D,
)
from hala.dl.activations import (
    relu, sigmoid, tanh, softmax, leaky_relu,
    elu, selu, swish, gelu, softplus,
    Activation,
)
from hala.dl.losses import (
    mse_loss, mae_loss, cross_entropy, binary_cross_entropy,
    huber_loss, hinge_loss, kl_divergence,
    Loss, MSELoss, CrossEntropyLoss, BCELoss,
)
from hala.dl.optimizers import (
    Optimizer, SGD, Adam, RMSprop, AdaGrad, AdaDelta,
    Momentum, NAdam, AdamW,
)
from hala.dl.models import (
    Model, Sequential, save_model, load_model,
)
from hala.dl.transformer import (
    # 位置编码
    PositionalEncoding, LearnedPositionalEncoding, RotaryPositionalEncoding,
    # 注意力
    ScaledDotProductAttention, MultiHeadAttention, CausalSelfAttention,
    # 前馈网络
    FeedForward, GatedFeedForward,
    # 归一化
    LayerNorm as TransformerLayerNorm, RMSNorm,
    # Transformer 组件
    TransformerEncoderLayer, TransformerDecoderLayer,
    TransformerEncoder, TransformerDecoder, Transformer,
    # 预训练模型架构
    GPT, BERT, ViT,
    # Vision Transformer
    PatchEmbedding,
)
from hala.dl.utils import (
    one_hot, to_categorical, normalize, standardize,
    train_test_split, DataLoader, Dataset,
)
from hala.dl.architectures import (
    MLP, LeNet5, VGGBlock, ResidualBlock as ResBlock,
    ResNet, InceptionModule, UNetBlock,
)
from hala.dl.generative import (
    AutoEncoder, VAE, GAN, WGAN, DenoisingAE,
)
from hala.dl.augmentation import (
    random_crop, center_crop,
    random_flip_horizontal, random_flip_vertical,
    random_rotation, random_brightness, random_contrast,
    random_noise, cutout, mixup, cutmix,
    normalize as aug_normalize, random_erasing,
    Compose, RandomApply,
)
from hala.dl.regularization import (
    dropout, dropout2d,
    l1_regularization, l2_regularization, elastic_net,
    batch_norm, layer_norm, group_norm, instance_norm,
    spectral_norm, label_smoothing, weight_decay,
    gradient_clipping, EarlyStopping,
)
from hala.dl.functional import (
    linear, conv2d, conv_transpose2d,
    max_pool2d, avg_pool2d, adaptive_avg_pool2d,
    cross_entropy as F_cross_entropy,
    binary_cross_entropy as F_bce,
    mse_loss as F_mse, smooth_l1_loss,
    interpolate, pad, flatten, one_hot as F_one_hot,
)

__all__ = [
    # ==================== 自动微分 ====================
    # 核心类
    "Tensor", "Parameter", "ParameterList", "ParameterDict",
    # 创建函数
    "tensor", "zeros", "ones", "randn", "rand",
    "arange", "linspace", "eye",
    # 操作函数
    "cat", "stack", "split", "where", "clamp",
    # 上下文管理
    "no_grad", "enable_grad", "is_grad_enabled",

    # ==================== 神经网络层 ====================
    "Layer", "Dense", "Conv2D", "Conv1D", "MaxPool2D", "AvgPool2D",
    "Flatten", "Dropout", "BatchNorm", "LayerNorm",
    "RNN", "LSTM", "GRU", "Embedding",
    "Add", "Concatenate", "Reshape",

    # ==================== 高级层 ====================
    "GlobalAvgPool2D", "GlobalMaxPool2D",
    "ConvTranspose2d", "DepthwiseConv2D", "SeparableConv2D",
    "DilatedConv2D",
    "AdaptiveAvgPool2D", "AdaptiveMaxPool2D",
    "PixelShuffle", "PixelUnshuffle",
    "InstanceNorm", "GroupNorm",
    "SEBlock", "ResidualBlock",
    "Upsample2D", "ZeroPad2D", "ReflectionPad2D",
    "SpatialDropout2D",

    # ==================== 激活函数 ====================
    "relu", "sigmoid", "tanh", "softmax", "leaky_relu",
    "elu", "selu", "swish", "gelu", "softplus",
    "Activation",

    # ==================== 损失函数 ====================
    "mse_loss", "mae_loss", "cross_entropy", "binary_cross_entropy",
    "huber_loss", "hinge_loss", "kl_divergence",
    "Loss", "MSELoss", "CrossEntropyLoss", "BCELoss",

    # ==================== 优化器 ====================
    "Optimizer", "SGD", "Adam", "RMSprop", "AdaGrad", "AdaDelta",
    "Momentum", "NAdam", "AdamW",

    # ==================== 模型 ====================
    "Model", "Sequential", "save_model", "load_model",

    # ==================== Transformer ====================
    # 位置编码
    "PositionalEncoding", "LearnedPositionalEncoding", "RotaryPositionalEncoding",
    # 注意力
    "ScaledDotProductAttention", "MultiHeadAttention", "CausalSelfAttention",
    # 前馈网络
    "FeedForward", "GatedFeedForward",
    # 归一化
    "TransformerLayerNorm", "RMSNorm",
    # Transformer 组件
    "TransformerEncoderLayer", "TransformerDecoderLayer",
    "TransformerEncoder", "TransformerDecoder", "Transformer",
    # 预训练模型架构
    "GPT", "BERT", "ViT",
    # Vision Transformer
    "PatchEmbedding",

    # ==================== 工具 ====================
    "one_hot", "to_categorical", "normalize", "standardize",
    "train_test_split", "DataLoader", "Dataset",

    # ==================== 经典架构 ====================
    "MLP", "LeNet5", "VGGBlock", "ResBlock",
    "ResNet", "InceptionModule", "UNetBlock",

    # ==================== 生成模型 ====================
    "AutoEncoder", "VAE", "GAN", "WGAN", "DenoisingAE",

    # ==================== 数据增强 ====================
    "random_crop", "center_crop",
    "random_flip_horizontal", "random_flip_vertical",
    "random_rotation", "random_brightness", "random_contrast",
    "random_noise", "cutout", "mixup", "cutmix",
    "random_erasing", "Compose", "RandomApply",

    # ==================== 正则化 ====================
    "dropout", "dropout2d",
    "l1_regularization", "l2_regularization", "elastic_net",
    "batch_norm", "layer_norm", "group_norm", "instance_norm",
    "spectral_norm", "label_smoothing", "weight_decay",
    "gradient_clipping", "EarlyStopping",
]

# ==================== C-accelerated forwarding ====================
# Thin ctypes wrappers that call into libhala for hot-path ops.
# Every wrapper falls back to the original Python implementation on
# any failure (missing symbol, shape mismatch, etc.).

def _patch_dl_functions():
    """Replace selected DL functions / methods with C-accelerated versions."""
    import numpy as np
    try:
        from hala.backends._clib import get_lib
        from hala.backends._array import as_double_p, as_int_p, out_double, out_int
    except ImportError:
        return

    lib = get_lib()
    if lib is None:
        return

    # Keep references to the original Python implementations
    import hala.dl.activations as _act_mod
    from hala.dl.autograd import Tensor as _Tensor
    import hala.dl.functional as _fn_mod
    import hala.dl.losses as _loss_mod
    import hala.dl.regularization as _reg_mod
    import hala.dl.optimizers as _optim_mod

    # ---- relu (activations) ----------------------------------------
    _relu_py = _act_mod.relu

    def _relu_c(x, inplace=False):
        try:
            if isinstance(x, _Tensor):
                return _relu_py(x, inplace=inplace)
            x_arr = np.asarray(x, dtype=np.float64)
            n = x_arr.size
            src_p, src = as_double_p(x_arr.ravel())
            dst_p, dst = out_double(n)
            lib.hala_dl_relu(src_p, dst_p, n)
            return dst.reshape(x_arr.shape)
        except Exception:
            return _relu_py(x, inplace=inplace)

    _act_mod.relu = _relu_c
    globals()['relu'] = _relu_c

    # ---- relu (functional) -----------------------------------------
    _relu_fn_py = _fn_mod.relu

    def _relu_fn_c(x):
        try:
            x_arr = np.asarray(x, dtype=np.float64)
            n = x_arr.size
            src_p, src = as_double_p(x_arr.ravel())
            dst_p, dst = out_double(n)
            lib.hala_dl_relu(src_p, dst_p, n)
            return dst.reshape(x_arr.shape)
        except Exception:
            return _relu_fn_py(x)

    _fn_mod.relu = _relu_fn_c

    # ---- sigmoid (activations) -------------------------------------
    _sigmoid_py = _act_mod.sigmoid

    def _sigmoid_c(x):
        try:
            if isinstance(x, _Tensor):
                return _sigmoid_py(x)
            x_arr = np.asarray(x, dtype=np.float64)
            n = x_arr.size
            src_p, src = as_double_p(x_arr.ravel())
            dst_p, dst = out_double(n)
            lib.hala_dl_sigmoid(src_p, dst_p, n)
            return dst.reshape(x_arr.shape)
        except Exception:
            return _sigmoid_py(x)

    _act_mod.sigmoid = _sigmoid_c
    globals()['sigmoid'] = _sigmoid_c

    # ---- sigmoid (functional) --------------------------------------
    _sigmoid_fn_py = _fn_mod.sigmoid

    def _sigmoid_fn_c(x):
        try:
            x_arr = np.asarray(x, dtype=np.float64)
            n = x_arr.size
            src_p, src = as_double_p(x_arr.ravel())
            dst_p, dst = out_double(n)
            lib.hala_dl_sigmoid(src_p, dst_p, n)
            return dst.reshape(x_arr.shape)
        except Exception:
            return _sigmoid_fn_py(x)

    _fn_mod.sigmoid = _sigmoid_fn_c

    # ---- softmax (activations) -------------------------------------
    _softmax_py = _act_mod.softmax

    def _softmax_c(x, axis=-1):
        try:
            if isinstance(x, _Tensor):
                return _softmax_py(x, axis=axis)
            x_arr = np.asarray(x, dtype=np.float64)
            # C function operates on 1-D vectors; only accelerate last-axis
            if axis not in (-1, x_arr.ndim - 1) or x_arr.ndim < 1:
                return _softmax_py(x, axis=axis)
            orig_shape = x_arr.shape
            rows = x_arr.reshape(-1, orig_shape[-1])
            n = rows.shape[1]
            out = np.empty_like(rows)
            for i in range(rows.shape[0]):
                src_p, _ = as_double_p(rows[i])
                dst_p, dst = out_double(n)
                lib.hala_dl_softmax(src_p, dst_p, n)
                out[i] = dst
            return out.reshape(orig_shape)
        except Exception:
            return _softmax_py(x, axis=axis)

    _act_mod.softmax = _softmax_c
    globals()['softmax'] = _softmax_c

    # ---- softmax (functional) --------------------------------------
    _softmax_fn_py = _fn_mod.softmax

    def _softmax_fn_c(x, axis=-1):
        try:
            x_arr = np.asarray(x, dtype=np.float64)
            if axis not in (-1, x_arr.ndim - 1) or x_arr.ndim < 1:
                return _softmax_fn_py(x, axis=axis)
            orig_shape = x_arr.shape
            rows = x_arr.reshape(-1, orig_shape[-1])
            n = rows.shape[1]
            out = np.empty_like(rows)
            for i in range(rows.shape[0]):
                src_p, _ = as_double_p(rows[i])
                dst_p, dst = out_double(n)
                lib.hala_dl_softmax(src_p, dst_p, n)
                out[i] = dst
            return out.reshape(orig_shape)
        except Exception:
            return _softmax_fn_py(x, axis=axis)

    _fn_mod.softmax = _softmax_fn_c

    # ---- cross_entropy (losses) ------------------------------------
    _ce_py = _loss_mod.cross_entropy

    def _ce_c(y_pred, y_true, reduction='mean', eps=1e-15):
        try:
            y_pred = np.asarray(y_pred, dtype=np.float64)
            y_true = np.asarray(y_true)
            if y_true.ndim == 1 or (y_true.ndim == 2 and y_true.shape[1] == 1):
                y_true = y_true.flatten().astype(np.int32)
            else:
                return _ce_py(y_pred, y_true, reduction=reduction, eps=eps)
            N, C = y_pred.shape
            pred_p, _ = as_double_p(y_pred.ravel())
            lbl_p, _ = as_int_p(y_true)
            loss_p, loss_arr = out_double(1)
            lib.hala_dl_cross_entropy(pred_p, lbl_p, loss_p, N, C)
            val = float(loss_arr[0])
            if reduction == 'mean':
                return val
            elif reduction == 'sum':
                return val * N
            return np.full(N, val)
        except Exception:
            return _ce_py(y_pred, y_true, reduction=reduction, eps=eps)

    _loss_mod.cross_entropy = _ce_c
    globals()['cross_entropy'] = _ce_c

    # ---- cross_entropy (functional) --------------------------------
    _ce_fn_py = _fn_mod.cross_entropy

    def _ce_fn_c(logits, targets):
        try:
            logits = np.asarray(logits, dtype=np.float64)
            targets = np.asarray(targets, dtype=np.int32)
            N, C = logits.shape
            # softmax first (C function expects probabilities)
            probs = _softmax_c(logits, axis=-1)
            pred_p, _ = as_double_p(probs.ravel())
            lbl_p, _ = as_int_p(targets)
            loss_p, loss_arr = out_double(1)
            lib.hala_dl_cross_entropy(pred_p, lbl_p, loss_p, N, C)
            return float(loss_arr[0])
        except Exception:
            return _ce_fn_py(logits, targets)

    _fn_mod.cross_entropy = _ce_fn_c

    # ---- conv2d (functional) ---------------------------------------
    _conv2d_py = _fn_mod.conv2d

    def _conv2d_c(x, W, b=None, stride=1, padding=0):
        try:
            x = np.asarray(x, dtype=np.float64)
            W = np.asarray(W, dtype=np.float64)
            N, C_in, H, W_in = x.shape
            C_out, _, kH, kW = W.shape
            out_h = (H + 2 * padding - kH) // stride + 1
            out_w = (W_in + 2 * padding - kW) // stride + 1
            src_p, _ = as_double_p(x.ravel())
            ker_p, _ = as_double_p(W.ravel())
            dst_p, dst = out_double(N * C_out * out_h * out_w)
            lib.hala_dl_conv2d(src_p, ker_p, dst_p,
                               N, C_in, H, W_in, C_out, kH, kW,
                               stride, padding)
            out = dst.reshape(N, C_out, out_h, out_w)
            if b is not None:
                out = out + np.asarray(b, dtype=np.float64).reshape(1, -1, 1, 1)
            return out
        except Exception:
            return _conv2d_py(x, W, b=b, stride=stride, padding=padding)

    _fn_mod.conv2d = _conv2d_c

    # ---- batch_norm (regularization) -------------------------------
    _bn_py = _reg_mod.batch_norm

    def _bn_c(x, gamma, beta, running_mean=None, running_var=None,
              training=True, momentum=0.1, eps=1e-5):
        try:
            provided_stats = running_mean is not None or running_var is not None
            if running_mean is None:
                running_mean = np.zeros_like(np.asarray(gamma, dtype=np.float64))
            if running_var is None:
                running_var = np.ones_like(np.asarray(gamma, dtype=np.float64))
            x = np.asarray(x, dtype=np.float64)
            if x.ndim != 2:
                # C path handles (N, D) only; fall back for conv
                result = _bn_py(
                    x,
                    gamma,
                    beta,
                    running_mean,
                    running_var,
                    training=training,
                    momentum=momentum,
                    eps=eps,
                )
                if provided_stats:
                    return result
                return result[0] if isinstance(result, tuple) else result
            N, D = x.shape
            src_p, _ = as_double_p(x.ravel())
            dst_p, dst = out_double(N * D)
            g_p, _ = as_double_p(np.asarray(gamma, dtype=np.float64))
            b_p, _ = as_double_p(np.asarray(beta, dtype=np.float64))
            lib.hala_dl_batchnorm(src_p, dst_p, g_p, b_p, N, D)
            out = dst.reshape(N, D)
            if training:
                batch_mean = x.mean(axis=0)
                batch_var = x.var(axis=0)
                running_mean[:] = (1 - momentum) * running_mean + momentum * batch_mean
                running_var[:] = (1 - momentum) * running_var + momentum * batch_var
            if provided_stats:
                return out, running_mean, running_var
            return out
        except Exception:
            result = _bn_py(
                x,
                gamma,
                beta,
                running_mean,
                running_var,
                training=training,
                momentum=momentum,
                eps=eps,
            )
            if provided_stats:
                return result
            return result[0] if isinstance(result, tuple) else result

    _reg_mod.batch_norm = _bn_c
    globals()['batch_norm'] = _bn_c

    # ---- Adam.update (optimizers) ----------------------------------
    _adam_update_py = _optim_mod.Adam.update

    def _adam_update_c(self, params, grads):
        try:
            param_id = id(params)
            if param_id not in self._m:
                self._m[param_id] = {}
                self._v[param_id] = {}
            for key in params:
                if key not in grads:
                    continue
                p = np.asarray(params[key], dtype=np.float64)
                g = np.asarray(grads[key], dtype=np.float64)
                n = p.size
                if key not in self._m[param_id]:
                    self._m[param_id][key] = np.zeros_like(p)
                    self._v[param_id][key] = np.zeros_like(p)
                m = self._m[param_id][key]
                v = self._v[param_id][key]
                p_p, p_arr = as_double_p(p.ravel())
                g_p, _ = as_double_p(g.ravel())
                m_p, m_arr = as_double_p(m.ravel())
                v_p, v_arr = as_double_p(v.ravel())
                lib.hala_dl_adam_step(p_p, g_p, m_p, v_p, n,
                                     self.learning_rate,
                                     self.beta1, self.beta2,
                                     self.epsilon, self._iterations)
                params[key] = p_arr.reshape(params[key].shape)
                self._m[param_id][key] = m_arr.reshape(m.shape)
                self._v[param_id][key] = v_arr.reshape(v.shape)
        except Exception:
            _adam_update_py(self, params, grads)

    _optim_mod.Adam.update = _adam_update_c

    # ---- gemm helper (exposed as hala.dl.gemm) ---------------------
    def _gemm_c(A, B):
        """C = A @ B  via C-accelerated GEMM."""
        A = np.asarray(A, dtype=np.float64)
        B = np.asarray(B, dtype=np.float64)
        M, K = A.shape
        K2, N = B.shape
        assert K == K2, "inner dimensions must match"
        a_p, _ = as_double_p(A.ravel())
        b_p, _ = as_double_p(B.ravel())
        c_p, C_arr = out_double(M * N)
        lib.hala_dl_gemm(a_p, b_p, c_p, M, K, N)
        return C_arr.reshape(M, N)

    globals()['gemm'] = _gemm_c

try:
    _patch_dl_functions()
except Exception:
    pass
