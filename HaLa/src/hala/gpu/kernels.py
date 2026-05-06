"""
GPU 自定义核函数

提供自定义 CUDA 核函数的封装和管理，支持 ElementwiseKernel、
ReductionKernel 和 RawKernel。在无 GPU 环境下自动回退到
NumPy 实现。

主要功能:
    - ElementwiseKernel: 逐元素核函数
    - ReductionKernel: 归约核函数
    - RawKernel: 原始 CUDA 核函数
    - 预定义核函数: fast_sigmoid, fast_relu, fused_add_relu 等

使用示例:
    >>> from hala.gpu.kernels import fast_sigmoid, fused_add_relu
    >>> y = fast_sigmoid(x)
    >>> z = fused_add_relu(a, b)
"""

from typing import Optional, Callable, Dict, Any
import numpy as np

from .backend import get_backend, get_array_module, GPUBackend, CUPY_AVAILABLE
from .array import GPUArray

try:
    import cupy as cp
    CUPY_AVAILABLE = True
except ImportError:
    cp = None
    CUPY_AVAILABLE = False


# ============================================================
# 核函数注册表
# ============================================================

class KernelRegistry:
    """
    核函数注册表。

    管理自定义核函数的注册、缓存和调用。

    使用示例:
        >>> registry = KernelRegistry()
        >>> registry.register("my_kernel", cuda_code, fallback_fn)
        >>> result = registry.call("my_kernel", x)
    """

    def __init__(self):
        self._kernels: Dict[str, Dict[str, Any]] = {}
        self._compiled_cache: Dict[str, Any] = {}

    def register(self, name: str, cuda_code: Optional[str] = None,
                 fallback: Optional[Callable] = None,
                 kernel_type: str = "elementwise",
                 in_params: str = "", out_params: str = ""):
        """
        注册自定义核函数。

        参数:
            name: 核函数名称
            cuda_code: CUDA 核函数代码
            fallback: NumPy 回退实现
            kernel_type: 核函数类型 ("elementwise", "reduction", "raw")
            in_params: 输入参数声明
            out_params: 输出参数声明
        """
        self._kernels[name] = {
            "cuda_code": cuda_code,
            "fallback": fallback,
            "kernel_type": kernel_type,
            "in_params": in_params,
            "out_params": out_params,
        }

    def get_kernel(self, name: str):
        """
        获取编译后的核函数。

        参数:
            name: 核函数名称

        返回:
            编译后的 CuPy 核函数或回退函数
        """
        if name not in self._kernels:
            raise KeyError(f"核函数 '{name}' 未注册")

        if not CUPY_AVAILABLE:
            return self._kernels[name]["fallback"]

        if name in self._compiled_cache:
            return self._compiled_cache[name]

        info = self._kernels[name]
        if info["kernel_type"] == "elementwise" and info["cuda_code"]:
            kernel = cp.ElementwiseKernel(
                info["in_params"], info["out_params"],
                info["cuda_code"], name
            )
        elif info["kernel_type"] == "reduction" and info["cuda_code"]:
            kernel = cp.ReductionKernel(
                info["in_params"], info["out_params"],
                info["cuda_code"], "a + b", "0", name
            )
        elif info["kernel_type"] == "raw" and info["cuda_code"]:
            kernel = cp.RawKernel(info["cuda_code"], name)
        else:
            kernel = info["fallback"]

        self._compiled_cache[name] = kernel
        return kernel

    def call(self, name: str, *args, **kwargs):
        """
        调用已注册的核函数。

        参数:
            name: 核函数名称
            *args: 输入参数
            **kwargs: 额外参数

        返回:
            核函数执行结果
        """
        kernel = self.get_kernel(name)
        if kernel is None:
            raise RuntimeError(f"核函数 '{name}' 无可用实现")
        return kernel(*args, **kwargs)

    @property
    def registered_kernels(self):
        """已注册的核函数名称列表"""
        return list(self._kernels.keys())


# 全局注册表
_registry = KernelRegistry()


def register_kernel(name: str, cuda_code: Optional[str] = None,
                    fallback: Optional[Callable] = None, **kwargs):
    """
    注册自定义核函数到全局注册表。

    参数:
        name: 核函数名称
        cuda_code: CUDA 代码
        fallback: NumPy 回退函数
        **kwargs: 其他参数
    """
    _registry.register(name, cuda_code=cuda_code, fallback=fallback, **kwargs)


def get_kernel(name: str):
    """获取已注册的核函数"""
    return _registry.get_kernel(name)


# ============================================================
# 预定义核函数
# ============================================================

def fast_sigmoid(x) -> GPUArray:
    """
    快速 Sigmoid 核函数。

    GPU 上使用融合的 CUDA 核函数，CPU 上使用 NumPy。

    参数:
        x: 输入数组

    返回:
        GPUArray: sigmoid(x)
    """
    if isinstance(x, GPUArray):
        xp, x_data, backend = get_array_module(x.data), x.data, x.backend
    else:
        xp, x_data, backend = get_array_module(x), x, get_backend()

    if CUPY_AVAILABLE and xp is cp:
        kernel = cp.ElementwiseKernel(
            "float32 x", "float32 y",
            "y = 1.0f / (1.0f + expf(-x))",
            "fast_sigmoid"
        )
        result = kernel(x_data.astype(cp.float32))
    else:
        result = 1.0 / (1.0 + xp.exp(-x_data))

    return GPUArray(result, backend=backend)


def fast_relu(x) -> GPUArray:
    """
    快速 ReLU 核函数。

    参数:
        x: 输入数组

    返回:
        GPUArray: relu(x)
    """
    if isinstance(x, GPUArray):
        xp, x_data, backend = get_array_module(x.data), x.data, x.backend
    else:
        xp, x_data, backend = get_array_module(x), x, get_backend()

    if CUPY_AVAILABLE and xp is cp:
        kernel = cp.ElementwiseKernel(
            "float32 x", "float32 y",
            "y = fmaxf(x, 0.0f)",
            "fast_relu"
        )
        result = kernel(x_data.astype(cp.float32))
    else:
        result = xp.maximum(x_data, 0)

    return GPUArray(result, backend=backend)


def fused_add_relu(a, b) -> GPUArray:
    """
    融合的加法 + ReLU 核函数。

    将 relu(a + b) 融合为单个核函数调用，减少显存访问。

    参数:
        a: 输入数组 a
        b: 输入数组 b

    返回:
        GPUArray: relu(a + b)
    """
    if isinstance(a, GPUArray):
        xp, a_data, backend = get_array_module(a.data), a.data, a.backend
    else:
        xp, a_data, backend = get_array_module(a), a, get_backend()
    b_data = b.data if isinstance(b, GPUArray) else b

    if CUPY_AVAILABLE and xp is cp:
        kernel = cp.ElementwiseKernel(
            "float32 a, float32 b", "float32 y",
            "y = fmaxf(a + b, 0.0f)",
            "fused_add_relu"
        )
        result = kernel(a_data.astype(cp.float32), b_data.astype(cp.float32))
    else:
        result = xp.maximum(a_data + b_data, 0)

    return GPUArray(result, backend=backend)


def fused_multiply_add(a, b, c) -> GPUArray:
    """
    融合的乘加运算: a * b + c

    参数:
        a, b, c: 输入数组

    返回:
        GPUArray: a * b + c
    """
    if isinstance(a, GPUArray):
        xp, a_data, backend = get_array_module(a.data), a.data, a.backend
    else:
        xp, a_data, backend = get_array_module(a), a, get_backend()
    b_data = b.data if isinstance(b, GPUArray) else b
    c_data = c.data if isinstance(c, GPUArray) else c

    if CUPY_AVAILABLE and xp is cp:
        kernel = cp.ElementwiseKernel(
            "float32 a, float32 b, float32 c", "float32 y",
            "y = __fmaf_rn(a, b, c)",
            "fused_multiply_add"
        )
        result = kernel(
            a_data.astype(cp.float32),
            b_data.astype(cp.float32),
            c_data.astype(cp.float32),
        )
    else:
        result = a_data * b_data + c_data

    return GPUArray(result, backend=backend)


def fast_exp(x) -> GPUArray:
    """
    快速指数函数核。

    参数:
        x: 输入数组

    返回:
        GPUArray: exp(x)
    """
    if isinstance(x, GPUArray):
        xp, x_data, backend = get_array_module(x.data), x.data, x.backend
    else:
        xp, x_data, backend = get_array_module(x), x, get_backend()

    if CUPY_AVAILABLE and xp is cp:
        kernel = cp.ElementwiseKernel(
            "float32 x", "float32 y",
            "y = __expf(x)",
            "fast_exp"
        )
        result = kernel(x_data.astype(cp.float32))
    else:
        result = xp.exp(x_data)

    return GPUArray(result, backend=backend)


def fast_tanh(x) -> GPUArray:
    """
    快速 tanh 核函数。

    参数:
        x: 输入数组

    返回:
        GPUArray: tanh(x)
    """
    if isinstance(x, GPUArray):
        xp, x_data, backend = get_array_module(x.data), x.data, x.backend
    else:
        xp, x_data, backend = get_array_module(x), x, get_backend()

    if CUPY_AVAILABLE and xp is cp:
        kernel = cp.ElementwiseKernel(
            "float32 x", "float32 y",
            "y = tanhf(x)",
            "fast_tanh"
        )
        result = kernel(x_data.astype(cp.float32))
    else:
        result = xp.tanh(x_data)

    return GPUArray(result, backend=backend)


def elementwise_binary(a, b, cuda_op: str, numpy_op: Callable) -> GPUArray:
    """
    通用逐元素二元运算。

    参数:
        a: 输入数组 a
        b: 输入数组 b
        cuda_op: CUDA 运算表达式 (使用 a, b 作为变量名)
        numpy_op: NumPy 回退函数

    返回:
        GPUArray

    使用示例:
        >>> result = elementwise_binary(x, y, "a * a + b * b", lambda a, b: a**2 + b**2)
    """
    if isinstance(a, GPUArray):
        xp, a_data, backend = get_array_module(a.data), a.data, a.backend
    else:
        xp, a_data, backend = get_array_module(a), a, get_backend()
    b_data = b.data if isinstance(b, GPUArray) else b

    if CUPY_AVAILABLE and xp is cp:
        kernel = cp.ElementwiseKernel(
            "float32 a, float32 b", "float32 y",
            f"y = {cuda_op}",
            "custom_binary"
        )
        result = kernel(a_data.astype(cp.float32), b_data.astype(cp.float32))
    else:
        result = numpy_op(a_data, b_data)

    return GPUArray(result, backend=backend)
