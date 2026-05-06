"""
GPU 加速数组

提供 GPUArray 类，封装 CuPy/NumPy 数组，提供统一的数组操作接口。
支持自动设备管理、惰性传输、与 NumPy 的无缝互操作。

主要组件:
    - GPUArray: GPU 加速数组类
    - to_gpu / to_cpu: 设备间数据传输
    - gpu_array: 快捷创建函数

使用示例:
    >>> from hala.gpu.array import GPUArray, gpu_array
    >>> x = gpu_array([1.0, 2.0, 3.0])
    >>> y = x + 1
    >>> print(y.to_cpu())
"""

from typing import Optional, Tuple, Union, Any, List
import numpy as np

from .backend import get_backend, get_array_module, GPUBackend

try:
    import cupy as cp
    CUPY_AVAILABLE = True
except ImportError:
    cp = None
    CUPY_AVAILABLE = False


class GPUArray:
    """
    GPU 加速数组类。

    封装底层 CuPy 或 NumPy 数组，提供统一的操作接口。
    支持算术运算、索引、切片、形状变换等常用操作。

    参数:
        data: 输入数据，可以是列表、numpy 数组或 cupy 数组
        dtype: 数据类型
        backend: GPU 后端实例，默认使用全局后端

    使用示例:
        >>> arr = GPUArray([1.0, 2.0, 3.0])
        >>> print(arr.shape)
        (3,)
        >>> print(arr + 1)
    """

    def __init__(self, data, dtype=None, backend: Optional[GPUBackend] = None):
        self._backend = backend or get_backend()
        if isinstance(data, GPUArray):
            self._data = data._data.copy()
        elif CUPY_AVAILABLE and isinstance(data, cp.ndarray):
            self._data = data if dtype is None else data.astype(dtype)
        elif isinstance(data, np.ndarray):
            self._data = self._backend.to_gpu(data if dtype is None else data.astype(dtype))
        else:
            self._data = self._backend.array(data, dtype=dtype)

    # ---- 属性 ----

    @property
    def data(self):
        """底层数组数据"""
        return self._data

    @property
    def shape(self) -> Tuple[int, ...]:
        """数组形状"""
        return self._data.shape

    @property
    def ndim(self) -> int:
        """数组维度数"""
        return self._data.ndim

    @property
    def size(self) -> int:
        """数组元素总数"""
        return self._data.size

    @property
    def dtype(self):
        """数据类型"""
        return self._data.dtype

    @property
    def T(self) -> "GPUArray":
        """转置"""
        return GPUArray(self._data.T, backend=self._backend)

    @property
    def is_gpu(self) -> bool:
        """数据是否在 GPU 上"""
        return self._backend.is_gpu

    @property
    def backend(self) -> GPUBackend:
        """当前后端"""
        return self._backend

    # ---- 设备传输 ----

    def to_cpu(self) -> np.ndarray:
        """
        将数据传输到 CPU。

        返回:
            numpy.ndarray
        """
        return self._backend.to_cpu(self._data)

    def to_gpu(self, backend: Optional[GPUBackend] = None) -> "GPUArray":
        """
        将数据传输到 GPU。

        参数:
            backend: 目标后端，默认使用当前后端

        返回:
            GPUArray: GPU 上的数组
        """
        target = backend or self._backend
        return GPUArray(target.to_gpu(self._data), backend=target)

    def numpy(self) -> np.ndarray:
        """转为 numpy 数组（to_cpu 的别名）"""
        return self.to_cpu()

    # ---- 形状操作 ----

    def reshape(self, *shape) -> "GPUArray":
        """
        改变数组形状。

        参数:
            *shape: 新形状

        返回:
            GPUArray: 新形状的数组
        """
        if len(shape) == 1 and isinstance(shape[0], (tuple, list)):
            shape = tuple(shape[0])
        return GPUArray(self._data.reshape(shape), backend=self._backend)

    def flatten(self) -> "GPUArray":
        """展平为一维数组"""
        return GPUArray(self._data.flatten(), backend=self._backend)

    def squeeze(self, axis=None) -> "GPUArray":
        """移除长度为 1 的维度"""
        return GPUArray(self._data.squeeze(axis=axis), backend=self._backend)

    def unsqueeze(self, axis: int) -> "GPUArray":
        """
        在指定位置插入长度为 1 的维度。

        参数:
            axis: 插入位置

        返回:
            GPUArray
        """
        xp = get_array_module(self._data)
        return GPUArray(xp.expand_dims(self._data, axis=axis), backend=self._backend)

    def transpose(self, *axes) -> "GPUArray":
        """
        转置数组。

        参数:
            *axes: 轴的排列顺序

        返回:
            GPUArray
        """
        if len(axes) == 0:
            return GPUArray(self._data.T, backend=self._backend)
        if len(axes) == 1 and isinstance(axes[0], (tuple, list)):
            axes = tuple(axes[0])
        return GPUArray(self._data.transpose(axes), backend=self._backend)

    # ---- 数学运算 ----

    def sum(self, axis=None, keepdims=False) -> "GPUArray":
        """求和"""
        result = self._data.sum(axis=axis, keepdims=keepdims)
        return GPUArray(result, backend=self._backend)

    def mean(self, axis=None, keepdims=False) -> "GPUArray":
        """均值"""
        result = self._data.mean(axis=axis, keepdims=keepdims)
        return GPUArray(result, backend=self._backend)

    def std(self, axis=None, keepdims=False) -> "GPUArray":
        """标准差"""
        result = self._data.std(axis=axis, keepdims=keepdims)
        return GPUArray(result, backend=self._backend)

    def var(self, axis=None, keepdims=False) -> "GPUArray":
        """方差"""
        result = self._data.var(axis=axis, keepdims=keepdims)
        return GPUArray(result, backend=self._backend)

    def min(self, axis=None, keepdims=False) -> "GPUArray":
        """最小值"""
        result = self._data.min(axis=axis, keepdims=keepdims)
        return GPUArray(result, backend=self._backend)

    def max(self, axis=None, keepdims=False) -> "GPUArray":
        """最大值"""
        result = self._data.max(axis=axis, keepdims=keepdims)
        return GPUArray(result, backend=self._backend)

    def argmin(self, axis=None) -> "GPUArray":
        """最小值索引"""
        return GPUArray(self._data.argmin(axis=axis), backend=self._backend)

    def argmax(self, axis=None) -> "GPUArray":
        """最大值索引"""
        return GPUArray(self._data.argmax(axis=axis), backend=self._backend)

    def abs(self) -> "GPUArray":
        """绝对值"""
        xp = get_array_module(self._data)
        return GPUArray(xp.abs(self._data), backend=self._backend)

    def sqrt(self) -> "GPUArray":
        """平方根"""
        xp = get_array_module(self._data)
        return GPUArray(xp.sqrt(self._data), backend=self._backend)

    def exp(self) -> "GPUArray":
        """指数"""
        xp = get_array_module(self._data)
        return GPUArray(xp.exp(self._data), backend=self._backend)

    def log(self) -> "GPUArray":
        """自然对数"""
        xp = get_array_module(self._data)
        return GPUArray(xp.log(self._data), backend=self._backend)

    def clip(self, a_min=None, a_max=None) -> "GPUArray":
        """裁剪到指定范围"""
        xp = get_array_module(self._data)
        return GPUArray(xp.clip(self._data, a_min, a_max), backend=self._backend)

    def dot(self, other: "GPUArray") -> "GPUArray":
        """点积"""
        xp = get_array_module(self._data)
        other_data = other._data if isinstance(other, GPUArray) else other
        return GPUArray(xp.dot(self._data, other_data), backend=self._backend)

    def matmul(self, other: "GPUArray") -> "GPUArray":
        """矩阵乘法"""
        xp = get_array_module(self._data)
        other_data = other._data if isinstance(other, GPUArray) else other
        return GPUArray(xp.matmul(self._data, other_data), backend=self._backend)

    def copy(self) -> "GPUArray":
        """深拷贝"""
        return GPUArray(self._data.copy(), backend=self._backend)

    def astype(self, dtype) -> "GPUArray":
        """类型转换"""
        return GPUArray(self._data.astype(dtype), backend=self._backend)

    # ---- 运算符重载 ----

    def _wrap(self, result):
        """包装运算结果"""
        if isinstance(result, (np.ndarray,)):
            return GPUArray(result, backend=self._backend)
        if CUPY_AVAILABLE and isinstance(result, cp.ndarray):
            return GPUArray(result, backend=self._backend)
        return result

    def _get_data(self, other):
        """获取运算对象的底层数据"""
        if isinstance(other, GPUArray):
            return other._data
        return other

    def __add__(self, other):
        return self._wrap(self._data + self._get_data(other))

    def __radd__(self, other):
        return self._wrap(self._get_data(other) + self._data)

    def __sub__(self, other):
        return self._wrap(self._data - self._get_data(other))

    def __rsub__(self, other):
        return self._wrap(self._get_data(other) - self._data)

    def __mul__(self, other):
        return self._wrap(self._data * self._get_data(other))

    def __rmul__(self, other):
        return self._wrap(self._get_data(other) * self._data)

    def __truediv__(self, other):
        return self._wrap(self._data / self._get_data(other))

    def __rtruediv__(self, other):
        return self._wrap(self._get_data(other) / self._data)

    def __floordiv__(self, other):
        return self._wrap(self._data // self._get_data(other))

    def __pow__(self, other):
        return self._wrap(self._data ** self._get_data(other))

    def __neg__(self):
        return self._wrap(-self._data)

    def __matmul__(self, other):
        return self.matmul(other)

    # ---- 比较运算 ----

    def __eq__(self, other):
        return self._wrap(self._data == self._get_data(other))

    def __ne__(self, other):
        return self._wrap(self._data != self._get_data(other))

    def __lt__(self, other):
        return self._wrap(self._data < self._get_data(other))

    def __le__(self, other):
        return self._wrap(self._data <= self._get_data(other))

    def __gt__(self, other):
        return self._wrap(self._data > self._get_data(other))

    def __ge__(self, other):
        return self._wrap(self._data >= self._get_data(other))

    # ---- 索引和切片 ----

    def __getitem__(self, key):
        result = self._data[key]
        if isinstance(result, (np.ndarray,)):
            return GPUArray(result, backend=self._backend)
        if CUPY_AVAILABLE and isinstance(result, cp.ndarray):
            return GPUArray(result, backend=self._backend)
        return result

    def __setitem__(self, key, value):
        if isinstance(value, GPUArray):
            self._data[key] = value._data
        else:
            self._data[key] = value

    def __len__(self):
        return len(self._data)

    def __iter__(self):
        for i in range(len(self._data)):
            yield self[i]

    # ---- 表示 ----

    def __repr__(self):
        cpu_data = self.to_cpu()
        device = "GPU" if self.is_gpu else "CPU"
        return f"GPUArray({cpu_data}, dtype={self.dtype}, device={device})"

    def __str__(self):
        return str(self.to_cpu())

    def __array__(self, dtype=None):
        """支持 numpy 转换协议"""
        result = self.to_cpu()
        if dtype is not None:
            result = result.astype(dtype)
        return result


# ============================================================
# 工厂函数
# ============================================================

def gpu_array(data, dtype=None, backend=None) -> GPUArray:
    """
    创建 GPU 数组的快捷函数。

    参数:
        data: 输入数据
        dtype: 数据类型
        backend: GPU 后端

    返回:
        GPUArray

    使用示例:
        >>> x = gpu_array([1.0, 2.0, 3.0])
        >>> y = gpu_array(np.random.randn(3, 3), dtype=np.float32)
    """
    return GPUArray(data, dtype=dtype, backend=backend)


def zeros(shape, dtype=np.float32, backend=None) -> GPUArray:
    """创建全零 GPU 数组"""
    b = backend or get_backend()
    return GPUArray(b.zeros(shape, dtype=dtype), backend=b)


def ones(shape, dtype=np.float32, backend=None) -> GPUArray:
    """创建全一 GPU 数组"""
    b = backend or get_backend()
    return GPUArray(b.ones(shape, dtype=dtype), backend=b)


def empty(shape, dtype=np.float32, backend=None) -> GPUArray:
    """创建未初始化 GPU 数组"""
    b = backend or get_backend()
    return GPUArray(b.empty(shape, dtype=dtype), backend=b)


def eye(n, m=None, dtype=np.float32, backend=None) -> GPUArray:
    """创建 GPU 单位矩阵"""
    b = backend or get_backend()
    return GPUArray(b.eye(n, m=m, dtype=dtype), backend=b)


def arange(*args, backend=None, **kwargs) -> GPUArray:
    """创建 GPU 等差数组"""
    b = backend or get_backend()
    return GPUArray(b.arange(*args, **kwargs), backend=b)


def linspace(start, stop, num=50, dtype=None, backend=None) -> GPUArray:
    """创建 GPU 等间距数组"""
    b = backend or get_backend()
    return GPUArray(b.linspace(start, stop, num=num, dtype=dtype), backend=b)


def rand(*shape, backend=None) -> GPUArray:
    """创建 GPU 均匀分布随机数组"""
    b = backend or get_backend()
    return GPUArray(b.random_rand(*shape), backend=b)


def randn(*shape, backend=None) -> GPUArray:
    """创建 GPU 正态分布随机数组"""
    b = backend or get_backend()
    return GPUArray(b.random_randn(*shape), backend=b)


def from_numpy(array: np.ndarray, dtype=None, backend=None) -> GPUArray:
    """
    从 numpy 数组创建 GPU 数组。

    参数:
        array: numpy 数组
        dtype: 目标数据类型
        backend: GPU 后端

    返回:
        GPUArray
    """
    return GPUArray(array, dtype=dtype, backend=backend)


def concatenate(arrays: List[GPUArray], axis=0) -> GPUArray:
    """
    沿指定轴拼接多个 GPU 数组。

    参数:
        arrays: GPUArray 列表
        axis: 拼接轴

    返回:
        GPUArray
    """
    if not arrays:
        raise ValueError("arrays 不能为空")
    backend = arrays[0]._backend
    xp = get_array_module(arrays[0]._data)
    data_list = [a._data if isinstance(a, GPUArray) else a for a in arrays]
    return GPUArray(xp.concatenate(data_list, axis=axis), backend=backend)


def stack(arrays: List[GPUArray], axis=0) -> GPUArray:
    """
    沿新轴堆叠多个 GPU 数组。

    参数:
        arrays: GPUArray 列表
        axis: 堆叠轴

    返回:
        GPUArray
    """
    if not arrays:
        raise ValueError("arrays 不能为空")
    backend = arrays[0]._backend
    xp = get_array_module(arrays[0]._data)
    data_list = [a._data if isinstance(a, GPUArray) else a for a in arrays]
    return GPUArray(xp.stack(data_list, axis=axis), backend=backend)
