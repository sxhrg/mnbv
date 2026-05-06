"""
HaLa 矩阵模块

提供矩阵类和矩阵创建函数。
"""

from typing import Union, List, Tuple, Optional, Any, Sequence
import numpy as np
from numpy import ndarray


# 类型别名
ArrayLike = Union[List, Tuple, ndarray, "Matrix"]
Shape = Tuple[int, ...]
DType = Union[type, np.dtype, str]


class Matrix:
    """
    HaLa 矩阵类

    对 NumPy ndarray 的封装，提供更友好的接口和额外功能。
    支持与 NumPy 数组的无缝互操作。

    Examples:
        >>> A = Matrix([[1, 2], [3, 4]])
        >>> B = Matrix([[5, 6], [7, 8]])
        >>> C = A + B
        >>> print(C)
        Matrix([[ 6,  8],
                [10, 12]])

        >>> A @ B  # 矩阵乘法
        Matrix([[19, 22],
                [43, 50]])

        >>> A.T  # 转置
        Matrix([[1, 3],
                [2, 4]])
    """

    def __init__(
        self,
        data: ArrayLike,
        dtype: Optional[DType] = None,
        copy: bool = True
    ):
        """
        创建矩阵

        Args:
            data: 输入数据，可以是列表、元组、NumPy 数组或另一个 Matrix
            dtype: 数据类型，默认自动推断
            copy: 是否复制数据，默认 True
        """
        if isinstance(data, Matrix):
            self._data = data._data.copy() if copy else data._data
        elif isinstance(data, ndarray):
            self._data = data.copy() if copy else data
        else:
            self._data = np.array(data, dtype=dtype)

        if dtype is not None and self._data.dtype != dtype:
            self._data = self._data.astype(dtype)

    @property
    def data(self) -> ndarray:
        """获取底层 NumPy 数组"""
        return self._data

    @property
    def shape(self) -> Shape:
        """矩阵形状"""
        return self._data.shape

    @property
    def size(self) -> int:
        """元素总数"""
        return self._data.size

    @property
    def ndim(self) -> int:
        """维度数"""
        return self._data.ndim

    @property
    def dtype(self) -> np.dtype:
        """数据类型"""
        return self._data.dtype

    @property
    def T(self) -> "Matrix":
        """转置"""
        return Matrix(self._data.T, copy=False)

    @property
    def H(self) -> "Matrix":
        """共轭转置（Hermitian）"""
        return Matrix(self._data.conj().T, copy=False)

    @property
    def real(self) -> "Matrix":
        """实部"""
        return Matrix(self._data.real, copy=False)

    @property
    def imag(self) -> "Matrix":
        """虚部"""
        return Matrix(self._data.imag, copy=False)

    def __repr__(self) -> str:
        return f"Matrix({self._data!r})"

    def __str__(self) -> str:
        return f"Matrix({self._data})"

    def __len__(self) -> int:
        return len(self._data)

    def __iter__(self):
        for row in self._data:
            yield Matrix(row, copy=False) if row.ndim > 0 else row

    def __getitem__(self, key) -> Union["Matrix", Any]:
        result = self._data[key]
        if isinstance(result, ndarray) and result.ndim > 0:
            return Matrix(result, copy=False)
        return result

    def __setitem__(self, key, value):
        if isinstance(value, Matrix):
            self._data[key] = value._data
        else:
            self._data[key] = value

    # 算术运算
    def __add__(self, other: Union["Matrix", ArrayLike, float]) -> "Matrix":
        if isinstance(other, Matrix):
            return Matrix(self._data + other._data, copy=False)
        return Matrix(self._data + other, copy=False)

    def __radd__(self, other: Union[ArrayLike, float]) -> "Matrix":
        return Matrix(other + self._data, copy=False)

    def __sub__(self, other: Union["Matrix", ArrayLike, float]) -> "Matrix":
        if isinstance(other, Matrix):
            return Matrix(self._data - other._data, copy=False)
        return Matrix(self._data - other, copy=False)

    def __rsub__(self, other: Union[ArrayLike, float]) -> "Matrix":
        return Matrix(other - self._data, copy=False)

    def __mul__(self, other: Union["Matrix", ArrayLike, float]) -> "Matrix":
        """元素级乘法"""
        if isinstance(other, Matrix):
            return Matrix(self._data * other._data, copy=False)
        return Matrix(self._data * other, copy=False)

    def __rmul__(self, other: Union[ArrayLike, float]) -> "Matrix":
        return Matrix(other * self._data, copy=False)

    def __matmul__(self, other: Union["Matrix", ArrayLike]) -> "Matrix":
        """矩阵乘法"""
        if isinstance(other, Matrix):
            return Matrix(self._data @ other._data, copy=False)
        return Matrix(self._data @ other, copy=False)

    def __rmatmul__(self, other: ArrayLike) -> "Matrix":
        return Matrix(other @ self._data, copy=False)

    def __truediv__(self, other: Union["Matrix", ArrayLike, float]) -> "Matrix":
        if isinstance(other, Matrix):
            return Matrix(self._data / other._data, copy=False)
        return Matrix(self._data / other, copy=False)

    def __rtruediv__(self, other: Union[ArrayLike, float]) -> "Matrix":
        return Matrix(other / self._data, copy=False)

    def __pow__(self, n: int) -> "Matrix":
        """矩阵幂"""
        return Matrix(np.linalg.matrix_power(self._data, n), copy=False)

    def __neg__(self) -> "Matrix":
        return Matrix(-self._data, copy=False)

    def __pos__(self) -> "Matrix":
        return Matrix(+self._data, copy=False)

    def __abs__(self) -> "Matrix":
        return Matrix(np.abs(self._data), copy=False)

    # 比较运算
    def __eq__(self, other) -> Union["Matrix", bool]:
        if isinstance(other, Matrix):
            return Matrix(self._data == other._data, copy=False)
        return Matrix(self._data == other, copy=False)

    def __ne__(self, other) -> "Matrix":
        if isinstance(other, Matrix):
            return Matrix(self._data != other._data, copy=False)
        return Matrix(self._data != other, copy=False)

    def __lt__(self, other) -> "Matrix":
        if isinstance(other, Matrix):
            return Matrix(self._data < other._data, copy=False)
        return Matrix(self._data < other, copy=False)

    def __le__(self, other) -> "Matrix":
        if isinstance(other, Matrix):
            return Matrix(self._data <= other._data, copy=False)
        return Matrix(self._data <= other, copy=False)

    def __gt__(self, other) -> "Matrix":
        if isinstance(other, Matrix):
            return Matrix(self._data > other._data, copy=False)
        return Matrix(self._data > other, copy=False)

    def __ge__(self, other) -> "Matrix":
        if isinstance(other, Matrix):
            return Matrix(self._data >= other._data, copy=False)
        return Matrix(self._data >= other, copy=False)

    # NumPy 2 要求 __array__ 显式遵守 copy 语义，否则 np.array(..., copy=False)
    # 会在用户侧触发兼容性告警。
    def __array__(self, dtype=None, copy=None) -> ndarray:
        array = self._data
        if dtype is not None:
            target_dtype = np.dtype(dtype)
            if copy is False and array.dtype != target_dtype:
                raise ValueError(
                    "Matrix 无法在 copy=False 下完成 dtype 转换"
                )
            array = array.astype(target_dtype, copy=False)

        if copy is True:
            return array.copy()
        return array

    def __array_ufunc__(self, ufunc, method, *inputs, **kwargs):
        """支持 NumPy ufunc"""
        inputs = tuple(
            x._data if isinstance(x, Matrix) else x for x in inputs
        )
        result = getattr(ufunc, method)(*inputs, **kwargs)
        if isinstance(result, ndarray):
            return Matrix(result, copy=False)
        return result

    def describe(self, *, name=None, device_kind="cpu", device_id=0):
        """Return the shared dense descriptor for this matrix."""
        from hala.core.foundation import describe_dense

        return describe_dense(
            self._data,
            name=name,
            device_kind=device_kind,
            device_id=device_id,
        )

    def to_native_device_buffer(self, *, device_kind="cpu", device_id=0):
        """Materialize this matrix into an explicit native device buffer."""
        from hala.core.foundation import create_native_device_buffer_from_array

        return create_native_device_buffer_from_array(
            self._data,
            device_kind=device_kind,
            device_id=device_id,
        )

    def upload_to_native_device_buffer(self, buffer) -> "Matrix":
        """Upload this matrix into an existing native device buffer in-place."""
        buffer.upload_array(self._data)
        return self

    @classmethod
    def from_native_device_buffer(
        cls,
        buffer,
        *,
        shape: Optional[Shape] = None,
        dtype: DType = float,
    ) -> "Matrix":
        """Build a matrix object from an explicit native device buffer."""
        from hala.core.foundation import native_device_buffer_to_array

        array = native_device_buffer_to_array(buffer, dtype=dtype, shape=shape)
        return cls(array, copy=False)

    def download_from_native_device_buffer(self, buffer) -> "Matrix":
        """Fill this matrix from an existing native device buffer in-place."""
        buffer.download_into(self._data)
        return self

    def describe_view(self, base, *, name=None):
        """Describe this matrix as a view over another dense object."""
        from hala.core.foundation import describe_view

        base_value = base._data if isinstance(base, Matrix) else base
        return describe_view(base_value, self._data, name=name)

    def device_buffer(
        self,
        *,
        name=None,
        device_kind="cpu",
        device_id=0,
        owner="python",
    ):
        """Return a device-buffer handle for this matrix."""
        from hala.core.foundation import describe_device_buffer

        return describe_device_buffer(
            self._data,
            name=name,
            device_kind=device_kind,
            device_id=device_id,
            owner=owner,
        )

    def batch_layout(self, *, batch_dims=1, name=None):
        """Return the shared batch-layout contract for this matrix."""
        from hala.core.foundation import describe_batch_layout

        return describe_batch_layout(self._data, batch_dims=batch_dims, name=name)

    # 常用方法
    def copy(self) -> "Matrix":
        """深拷贝"""
        return Matrix(self._data.copy())

    def astype(self, dtype: DType) -> "Matrix":
        """类型转换"""
        return Matrix(self._data.astype(dtype), copy=False)

    def reshape(self, *shape) -> "Matrix":
        """重塑形状"""
        if len(shape) == 1 and isinstance(shape[0], (tuple, list)):
            shape = shape[0]
        return Matrix(self._data.reshape(shape), copy=False)

    def flatten(self) -> "Matrix":
        """展平为一维"""
        return Matrix(self._data.flatten(), copy=False)

    def ravel(self) -> "Matrix":
        """展平为一维（视图）"""
        return Matrix(self._data.ravel(), copy=False)

    def squeeze(self) -> "Matrix":
        """移除长度为1的维度"""
        return Matrix(self._data.squeeze(), copy=False)

    def sum(self, axis=None, dtype=None, out=None, keepdims=False) -> Union["Matrix", float]:
        """求和"""
        if dtype is None and out is None and self._data.ndim == 1 and axis in (None, 0, -1):
            try:
                from hala import numeric as _numeric
            except ImportError:
                _numeric = None
            if _numeric is not None:
                bridged = _numeric._matrix_sum_via_shared_bridge(
                    self._data,
                    axis=axis,
                    keepdims=keepdims,
                )
                if bridged is not None:
                    return bridged

        result = self._data.sum(axis=axis, dtype=dtype, out=out, keepdims=keepdims)
        if isinstance(result, ndarray):
            return Matrix(result, copy=False)
        return result

    def mean(self, axis=None, dtype=None, out=None, keepdims=False) -> Union["Matrix", float]:
        """均值"""
        if dtype is None and out is None and self._data.ndim == 1 and axis in (None, 0, -1):
            try:
                from hala import numeric as _numeric
            except ImportError:
                _numeric = None
            if _numeric is not None:
                bridged = _numeric._matrix_mean_via_shared_bridge(
                    self._data,
                    axis=axis,
                    keepdims=keepdims,
                )
                if bridged is not None:
                    return bridged

        result = self._data.mean(axis=axis, dtype=dtype, out=out, keepdims=keepdims)
        if isinstance(result, ndarray):
            return Matrix(result, copy=False)
        return result

    def std(self, axis=None, keepdims=False, ddof=0) -> Union["Matrix", float]:
        """标准差"""
        result = self._data.std(axis=axis, keepdims=keepdims, ddof=ddof)
        if isinstance(result, ndarray):
            return Matrix(result, copy=False)
        return result

    def var(self, axis=None, keepdims=False, ddof=0) -> Union["Matrix", float]:
        """方差"""
        result = self._data.var(axis=axis, keepdims=keepdims, ddof=ddof)
        if isinstance(result, ndarray):
            return Matrix(result, copy=False)
        return result

    def min(self, axis=None, keepdims=False) -> Union["Matrix", float]:
        """最小值"""
        result = self._data.min(axis=axis, keepdims=keepdims)
        if isinstance(result, ndarray):
            return Matrix(result, copy=False)
        return result

    def max(self, axis=None, keepdims=False) -> Union["Matrix", float]:
        """最大值"""
        result = self._data.max(axis=axis, keepdims=keepdims)
        if isinstance(result, ndarray):
            return Matrix(result, copy=False)
        return result

    def argmin(self, axis=None) -> Union["Matrix", int]:
        """最小值索引"""
        result = self._data.argmin(axis=axis)
        if isinstance(result, ndarray):
            return Matrix(result, copy=False)
        return result

    def argmax(self, axis=None) -> Union["Matrix", int]:
        """最大值索引"""
        result = self._data.argmax(axis=axis)
        if isinstance(result, ndarray):
            return Matrix(result, copy=False)
        return result

    def conj(self) -> "Matrix":
        """共轭"""
        return Matrix(self._data.conj(), copy=False)

    def dot(self, other: Union["Matrix", ArrayLike]) -> "Matrix":
        """点积"""
        if isinstance(other, Matrix):
            return Matrix(self._data.dot(other._data), copy=False)
        return Matrix(self._data.dot(other), copy=False)

    def tolist(self) -> List:
        """转换为 Python 列表"""
        return self._data.tolist()

    def to_numpy(self) -> ndarray:
        """转换为 NumPy 数组"""
        return self._data.copy()


# 矩阵创建函数

def array(
    data: ArrayLike,
    dtype: Optional[DType] = None
) -> Matrix:
    """
    创建矩阵

    Args:
        data: 输入数据
        dtype: 数据类型

    Returns:
        Matrix 对象

    Examples:
        >>> array([[1, 2], [3, 4]])
        Matrix([[1, 2],
                [3, 4]])
    """
    return Matrix(data, dtype=dtype)


def zeros(
    shape: Union[int, Shape],
    dtype: DType = float
) -> Matrix:
    """
    创建全零矩阵

    Args:
        shape: 形状
        dtype: 数据类型

    Returns:
        全零 Matrix

    Examples:
        >>> zeros((2, 3))
        Matrix([[0., 0., 0.],
                [0., 0., 0.]])
    """
    if isinstance(shape, int):
        shape = (shape,)
    return Matrix(np.zeros(shape, dtype=dtype), copy=False)


def ones(
    shape: Union[int, Shape],
    dtype: DType = float
) -> Matrix:
    """
    创建全一矩阵

    Args:
        shape: 形状
        dtype: 数据类型

    Returns:
        全一 Matrix

    Examples:
        >>> ones((2, 3))
        Matrix([[1., 1., 1.],
                [1., 1., 1.]])
    """
    if isinstance(shape, int):
        shape = (shape,)
    return Matrix(np.ones(shape, dtype=dtype), copy=False)


def eye(
    n: int,
    m: Optional[int] = None,
    k: int = 0,
    dtype: DType = float
) -> Matrix:
    """
    创建单位矩阵

    Args:
        n: 行数
        m: 列数，默认等于 n
        k: 对角线偏移，0 为主对角线
        dtype: 数据类型

    Returns:
        单位 Matrix

    Examples:
        >>> eye(3)
        Matrix([[1., 0., 0.],
                [0., 1., 0.],
                [0., 0., 1.]])
    """
    return Matrix(np.eye(n, m, k, dtype=dtype), copy=False)


def diag(
    v: ArrayLike,
    k: int = 0
) -> Matrix:
    """
    创建对角矩阵或提取对角线

    Args:
        v: 对角线元素（一维）或矩阵（二维）
        k: 对角线偏移

    Returns:
        对角 Matrix 或对角线元素

    Examples:
        >>> diag([1, 2, 3])
        Matrix([[1, 0, 0],
                [0, 2, 0],
                [0, 0, 3]])

        >>> diag(array([[1, 2], [3, 4]]))
        Matrix([1, 4])
    """
    if isinstance(v, Matrix):
        v = v._data
    return Matrix(np.diag(v, k), copy=False)


def linspace(
    start: float,
    stop: float,
    num: int = 50,
    endpoint: bool = True,
    dtype: Optional[DType] = None
) -> Matrix:
    """
    创建等间距数组

    Args:
        start: 起始值
        stop: 结束值
        num: 元素数量
        endpoint: 是否包含结束值
        dtype: 数据类型

    Returns:
        等间距 Matrix
    """
    return Matrix(np.linspace(start, stop, num, endpoint=endpoint, dtype=dtype), copy=False)


def arange(
    start: float,
    stop: Optional[float] = None,
    step: float = 1,
    dtype: Optional[DType] = None
) -> Matrix:
    """
    创建等差数组

    Args:
        start: 起始值（如果只有一个参数则为结束值）
        stop: 结束值
        step: 步长
        dtype: 数据类型

    Returns:
        等差 Matrix
    """
    if stop is None:
        return Matrix(np.arange(start, dtype=dtype), copy=False)
    return Matrix(np.arange(start, stop, step, dtype=dtype), copy=False)


def rand(*shape) -> Matrix:
    """
    创建随机矩阵（均匀分布 [0, 1)）

    Args:
        *shape: 形状

    Returns:
        随机 Matrix
    """
    return Matrix(np.random.rand(*shape), copy=False)


def randn(*shape) -> Matrix:
    """
    创建随机矩阵（标准正态分布）

    Args:
        *shape: 形状

    Returns:
        随机 Matrix
    """
    return Matrix(np.random.randn(*shape), copy=False)
