"""
稀疏矩阵格式模块

提供多种稀疏矩阵存储格式及其相互转换，对标 MATLAB Sparse Matrix 功能。
支持 CSR, CSC, COO, DIA, BSR, DOK, LIL 格式。
提供稀疏矩阵算术运算、构造函数和拼接操作。

纯 numpy 实现，不依赖 scipy.sparse。
"""

import numpy as np
from copy import deepcopy


# ============================================================================
# 基类
# ============================================================================

class SparseMatrix:
    """
    稀疏矩阵基类。

    所有稀疏矩阵格式的公共接口。子类必须实现 toarray, tocsr, tocsc, tocoo 等方法。

    属性:
        shape: tuple, 矩阵形状 (行数, 列数)
        dtype: numpy dtype, 数据类型
        _is_sparse: bool, 标记为稀疏矩阵
    """

    _is_sparse = True

    def __init__(self, shape, dtype=None):
        """
        初始化稀疏矩阵基类。

        参数:
            shape: tuple, (行数, 列数)
            dtype: numpy dtype, 数据类型，默认 float64
        """
        if len(shape) != 2 or shape[0] < 0 or shape[1] < 0:
            raise ValueError(f"无效的矩阵形状: {shape}")
        self.shape = tuple(shape)
        self.dtype = np.dtype(dtype) if dtype is not None else np.float64

    @property
    def nnz(self):
        """非零元素数量"""
        raise NotImplementedError

    @property
    def T(self):
        """矩阵转置"""
        return self.transpose()

    def transpose(self):
        """返回转置矩阵"""
        raise NotImplementedError

    def toarray(self):
        """转换为密集 numpy 数组"""
        raise NotImplementedError

    def tocsr(self):
        """转换为 CSR 格式"""
        raise NotImplementedError

    def tocsc(self):
        """转换为 CSC 格式"""
        raise NotImplementedError

    def tocoo(self):
        """转换为 COO 格式"""
        raise NotImplementedError

    def todia(self):
        """转换为 DIA 格式"""
        raise NotImplementedError

    def todok(self):
        """转换为 DOK 格式"""
        raise NotImplementedError

    def tolil(self):
        """转换为 LIL 格式"""
        raise NotImplementedError

    def copy(self):
        """深拷贝"""
        return deepcopy(self)

    def describe(self, *, name=None, device_kind="cpu", device_id=0):
        """Return the shared sparse descriptor for this matrix."""
        from hala.core.foundation import describe_sparse

        return describe_sparse(
            self,
            name=name,
            device_kind=device_kind,
            device_id=device_id,
        )

    def device_buffer(
        self,
        *,
        name=None,
        device_kind="cpu",
        device_id=0,
        owner="python",
    ):
        """Return a device-buffer handle for this sparse matrix."""
        from hala.core.foundation import describe_device_buffer

        return describe_device_buffer(
            self,
            name=name,
            device_kind=device_kind,
            device_id=device_id,
            owner=owner,
        )

    def __repr__(self):
        return f"<{type(self).__name__}, shape={self.shape}, nnz={self.nnz}>"

    def __neg__(self):
        coo = self.tocoo()
        return COOMatrix(-coo.data.copy(), coo.row.copy(), coo.col.copy(), shape=self.shape, dtype=self.dtype).tocsr()

    def __add__(self, other):
        """稀疏矩阵加法"""
        if isinstance(other, SparseMatrix):
            if self.shape != other.shape:
                raise ValueError(f"形状不匹配: {self.shape} vs {other.shape}")
            a = self.tocoo()
            b = other.tocoo()
            row = np.concatenate([a.row, b.row])
            col = np.concatenate([a.col, b.col])
            data = np.concatenate([a.data, b.data])
            result = COOMatrix(data, row, col, shape=self.shape)
            return result.tocsr()
        elif np.isscalar(other):
            # 标量加法：转为密集
            return self.toarray() + other
        return NotImplemented

    def __radd__(self, other):
        return self.__add__(other)

    def __sub__(self, other):
        """稀疏矩阵减法"""
        if isinstance(other, SparseMatrix):
            return self.__add__(-other)
        elif np.isscalar(other):
            return self.toarray() - other
        return NotImplemented

    def __rsub__(self, other):
        if np.isscalar(other):
            return other - self.toarray()
        return NotImplemented

    def __mul__(self, other):
        """逐元素乘法 / 标量乘法"""
        if np.isscalar(other):
            coo = self.tocoo()
            return COOMatrix(coo.data * other, coo.row.copy(), coo.col.copy(),
                             shape=self.shape).tocsr()
        elif isinstance(other, SparseMatrix):
            # 逐元素乘法
            a = self.toarray()
            b = other.toarray()
            result = a * b
            return CSRMatrix.from_dense(result)
        return NotImplemented

    def __rmul__(self, other):
        if np.isscalar(other):
            return self.__mul__(other)
        return NotImplemented

    def __truediv__(self, other):
        """标量除法"""
        if np.isscalar(other):
            if other == 0:
                raise ZeroDivisionError("除以零")
            coo = self.tocoo()
            return COOMatrix(coo.data / other, coo.row.copy(), coo.col.copy(),
                             shape=self.shape).tocsr()
        return NotImplemented

    def __matmul__(self, other):
        """矩阵乘法 (A @ B)"""
        if isinstance(other, SparseMatrix):
            return self._spmm(other)
        elif isinstance(other, np.ndarray):
            if other.ndim == 1:
                return self._spmv(other)
            elif other.ndim == 2:
                return self._spmm_dense(other)
        return NotImplemented

    def _spmv(self, x):
        """稀疏矩阵-向量乘法"""
        if x.shape[0] != self.shape[1]:
            raise ValueError(f"维度不匹配: 矩阵列数 {self.shape[1]}, 向量长度 {x.shape[0]}")
        csr = self.tocsr()
        y = np.zeros(self.shape[0], dtype=np.result_type(self.dtype, x.dtype))
        for i in range(self.shape[0]):
            start, end = csr.indptr[i], csr.indptr[i + 1]
            if start < end:
                y[i] = np.dot(csr.data[start:end], x[csr.indices[start:end]])
        return y

    def _spmm(self, other):
        """稀疏矩阵-稀疏矩阵乘法"""
        if self.shape[1] != other.shape[0]:
            raise ValueError(f"维度不匹配: {self.shape} @ {other.shape}")
        A = self.tocsr()
        B = other.tocsc()
        m, n = self.shape[0], other.shape[1]
        rows, cols, vals = [], [], []
        for i in range(m):
            a_start, a_end = A.indptr[i], A.indptr[i + 1]
            if a_start == a_end:
                continue
            a_cols = A.indices[a_start:a_end]
            a_vals = A.data[a_start:a_end]
            for j in range(n):
                b_start, b_end = B.indptr[j], B.indptr[j + 1]
                if b_start == b_end:
                    continue
                b_rows = B.indices[b_start:b_end]
                b_vals = B.data[b_start:b_end]
                # 计算点积
                common = np.intersect1d(a_cols, b_rows, assume_unique=True)
                if len(common) > 0:
                    a_idx = np.searchsorted(a_cols, common)
                    b_idx = np.searchsorted(b_rows, common)
                    val = np.dot(a_vals[a_idx], b_vals[b_idx])
                    if val != 0:
                        rows.append(i)
                        cols.append(j)
                        vals.append(val)
        if len(vals) == 0:
            return CSRMatrix(np.array([], dtype=self.dtype),
                             np.array([], dtype=np.int64),
                             np.zeros(m + 1, dtype=np.int64), shape=(m, n))
        return COOMatrix(np.array(vals), np.array(rows), np.array(cols),
                         shape=(m, n)).tocsr()

    def _spmm_dense(self, B):
        """稀疏矩阵乘密集矩阵"""
        if self.shape[1] != B.shape[0]:
            raise ValueError(f"维度不匹配: {self.shape} @ {B.shape}")
        A = self.tocsr()
        m, n = self.shape[0], B.shape[1]
        C = np.zeros((m, n), dtype=np.result_type(self.dtype, B.dtype))
        for i in range(m):
            start, end = A.indptr[i], A.indptr[i + 1]
            if start < end:
                C[i] = A.data[start:end] @ B[A.indices[start:end]]
        return C

    def __getitem__(self, key):
        """索引访问"""
        arr = self.toarray()
        result = arr[key]
        if isinstance(result, np.ndarray) and result.ndim == 2:
            return CSRMatrix.from_dense(result)
        return result


# ============================================================================
# COO 格式 (Coordinate)
# ============================================================================

class COOMatrix(SparseMatrix):
    """
    COO (Coordinate) 格式稀疏矩阵。

    使用三个数组存储非零元素：行索引、列索引、值。
    适合构建稀疏矩阵，不适合算术运算和切片。

    属性:
        data: ndarray, 非零元素值
        row: ndarray, 行索引
        col: ndarray, 列索引
        shape: tuple, 矩阵形状

    示例:
        >>> import numpy as np
        >>> data = np.array([1.0, 2.0, 3.0])
        >>> row = np.array([0, 1, 2])
        >>> col = np.array([0, 1, 2])
        >>> A = COOMatrix(data, row, col, shape=(3, 3))
        >>> A.toarray()
        array([[1., 0., 0.],
               [0., 2., 0.],
               [0., 0., 3.]])
    """

    def __init__(self, data, row, col, shape=None, dtype=None):
        """
        创建 COO 格式稀疏矩阵。

        参数:
            data: array_like, 非零元素值
            row: array_like, 行索引
            col: array_like, 列索引
            shape: tuple, 矩阵形状。若为 None 则自动推断
            dtype: numpy dtype, 数据类型
        """
        self.data = np.asarray(data, dtype=dtype if dtype else None)
        if self.data.dtype == np.int_:
            self.data = self.data.astype(np.float64)
        self.row = np.asarray(row, dtype=np.int64)
        self.col = np.asarray(col, dtype=np.int64)
        if shape is None:
            if len(self.row) == 0:
                shape = (0, 0)
            else:
                shape = (int(self.row.max()) + 1, int(self.col.max()) + 1)
        super().__init__(shape, self.data.dtype)

    @property
    def nnz(self):
        """非零元素数量"""
        return int(np.count_nonzero(self.data))

    def sum_duplicates(self):
        """
        合并重复的坐标项。

        如果同一位置 (i, j) 出现多次，将其值相加。

        返回:
            COOMatrix: 合并后的新矩阵
        """
        if len(self.data) == 0:
            return self.copy()
        # 按 (row, col) 排序
        order = np.lexsort((self.col, self.row))
        row = self.row[order]
        col = self.col[order]
        data = self.data[order]
        # 找到唯一位置
        unique_mask = np.ones(len(data), dtype=bool)
        unique_mask[1:] = (row[1:] != row[:-1]) | (col[1:] != col[:-1])
        # 合并重复项
        unique_indices = np.where(unique_mask)[0]
        new_data = np.zeros(len(unique_indices), dtype=data.dtype)
        for k in range(len(unique_indices)):
            start = unique_indices[k]
            end = unique_indices[k + 1] if k + 1 < len(unique_indices) else len(data)
            new_data[k] = np.sum(data[start:end])
        return COOMatrix(new_data, row[unique_indices], col[unique_indices],
                         shape=self.shape, dtype=self.dtype)

    def toarray(self):
        """转换为密集数组"""
        arr = np.zeros(self.shape, dtype=self.dtype)
        if len(self.data) > 0:
            # 处理重复索引：使用 np.add.at
            np.add.at(arr, (self.row, self.col), self.data)
        return arr

    def tocsr(self):
        """转换为 CSR 格式"""
        if len(self.data) == 0:
            return CSRMatrix(np.array([], dtype=self.dtype),
                             np.array([], dtype=np.int64),
                             np.zeros(self.shape[0] + 1, dtype=np.int64),
                             shape=self.shape, dtype=self.dtype)
        coo = self.sum_duplicates()
        # 按行排序
        order = np.lexsort((coo.col, coo.row))
        row = coo.row[order]
        col = coo.col[order]
        data = coo.data[order]
        # 移除显式零
        mask = data != 0
        row, col, data = row[mask], col[mask], data[mask]
        # 构建 indptr
        indptr = np.zeros(self.shape[0] + 1, dtype=np.int64)
        if len(row) > 0:
            np.add.at(indptr[1:], row, 1)
            np.cumsum(indptr, out=indptr)
        return CSRMatrix(data, col, indptr, shape=self.shape, dtype=self.dtype)

    def tocsc(self):
        """转换为 CSC 格式"""
        if len(self.data) == 0:
            return CSCMatrix(np.array([], dtype=self.dtype),
                             np.array([], dtype=np.int64),
                             np.zeros(self.shape[1] + 1, dtype=np.int64),
                             shape=self.shape, dtype=self.dtype)
        coo = self.sum_duplicates()
        order = np.lexsort((coo.row, coo.col))
        row = coo.row[order]
        col = coo.col[order]
        data = coo.data[order]
        mask = data != 0
        row, col, data = row[mask], col[mask], data[mask]
        indptr = np.zeros(self.shape[1] + 1, dtype=np.int64)
        if len(col) > 0:
            np.add.at(indptr[1:], col, 1)
            np.cumsum(indptr, out=indptr)
        return CSCMatrix(data, row, indptr, shape=self.shape, dtype=self.dtype)

    def tocoo(self):
        """返回自身的拷贝"""
        return COOMatrix(self.data.copy(), self.row.copy(), self.col.copy(),
                         shape=self.shape, dtype=self.dtype)

    def transpose(self):
        """转置"""
        return COOMatrix(self.data.copy(), self.col.copy(), self.row.copy(),
                         shape=(self.shape[1], self.shape[0]), dtype=self.dtype)


# ============================================================================
# CSR 格式 (Compressed Sparse Row)
# ============================================================================

class CSRMatrix(SparseMatrix):
    """
    CSR (Compressed Sparse Row) 格式稀疏矩阵。

    使用三个数组：data (非零值), indices (列索引), indptr (行指针)。
    适合行切片和矩阵-向量乘法。

    属性:
        data: ndarray, 非零元素值
        indices: ndarray, 列索引
        indptr: ndarray, 行指针数组，长度为 行数+1

    示例:
        >>> import numpy as np
        >>> data = np.array([1.0, 2.0, 3.0])
        >>> indices = np.array([0, 1, 2])
        >>> indptr = np.array([0, 1, 2, 3])
        >>> A = CSRMatrix(data, indices, indptr, shape=(3, 3))
        >>> A.toarray()
        array([[1., 0., 0.],
               [0., 2., 0.],
               [0., 0., 3.]])
    """

    def __init__(self, data, indices, indptr, shape=None, dtype=None):
        """
        创建 CSR 格式稀疏矩阵。

        参数:
            data: array_like, 非零元素值
            indices: array_like, 列索引
            indptr: array_like, 行指针
            shape: tuple, 矩阵形状
            dtype: numpy dtype, 数据类型
        """
        self.data = np.asarray(data, dtype=dtype if dtype else None)
        if self.data.dtype == np.int_:
            self.data = self.data.astype(np.float64)
        self.indices = np.asarray(indices, dtype=np.int64)
        self.indptr = np.asarray(indptr, dtype=np.int64)
        if shape is None:
            nrow = len(self.indptr) - 1
            ncol = int(self.indices.max()) + 1 if len(self.indices) > 0 else 0
            shape = (nrow, ncol)
        super().__init__(shape, self.data.dtype)

    @classmethod
    def from_dense(cls, arr):
        """
        从密集数组创建 CSR 矩阵。

        参数:
            arr: ndarray, 二维密集数组

        返回:
            CSRMatrix: CSR 格式稀疏矩阵

        示例:
            >>> import numpy as np
            >>> A = CSRMatrix.from_dense(np.eye(3))
            >>> A.nnz
            3
        """
        arr = np.asarray(arr, dtype=float)
        if arr.ndim != 2:
            raise ValueError("输入必须是二维数组")
        rows, cols = np.nonzero(arr)
        data = arr[rows, cols]
        indptr = np.zeros(arr.shape[0] + 1, dtype=np.int64)
        if len(rows) > 0:
            np.add.at(indptr[1:], rows, 1)
            np.cumsum(indptr, out=indptr)
        return cls(data, cols, indptr, shape=arr.shape)

    @property
    def nnz(self):
        """非零元素数量"""
        return int(np.count_nonzero(self.data))

    def toarray(self):
        """转换为密集数组"""
        arr = np.zeros(self.shape, dtype=self.dtype)
        for i in range(self.shape[0]):
            start, end = self.indptr[i], self.indptr[i + 1]
            if start < end:
                arr[i, self.indices[start:end]] = self.data[start:end]
        return arr

    def tocsr(self):
        """返回自身的拷贝"""
        return CSRMatrix(self.data.copy(), self.indices.copy(), self.indptr.copy(),
                         shape=self.shape, dtype=self.dtype)

    def tocsc(self):
        """转换为 CSC 格式"""
        return self.tocoo().tocsc()

    def tocoo(self):
        """转换为 COO 格式"""
        if len(self.data) == 0:
            return COOMatrix(np.array([], dtype=self.dtype),
                             np.array([], dtype=np.int64),
                             np.array([], dtype=np.int64),
                             shape=self.shape, dtype=self.dtype)
        rows = np.zeros(len(self.data), dtype=np.int64)
        for i in range(self.shape[0]):
            start, end = self.indptr[i], self.indptr[i + 1]
            rows[start:end] = i
        return COOMatrix(self.data.copy(), rows, self.indices.copy(),
                         shape=self.shape, dtype=self.dtype)

    def transpose(self):
        """转置：CSR 转置变 CSC，再转回 CSR"""
        csc = CSCMatrix(self.data.copy(), self.indices.copy(), self.indptr.copy(),
                        shape=(self.shape[1], self.shape[0]), dtype=self.dtype)
        return csc.tocsr()

    def getrow(self, i):
        """
        获取第 i 行的非零元素。

        参数:
            i: int, 行索引

        返回:
            tuple: (indices, data) 列索引和对应值
        """
        start, end = self.indptr[i], self.indptr[i + 1]
        return self.indices[start:end].copy(), self.data[start:end].copy()

    def diagonal(self):
        """
        提取对角线元素。

        返回:
            ndarray: 对角线元素数组
        """
        n = min(self.shape[0], self.shape[1])
        diag = np.zeros(n, dtype=self.dtype)
        for i in range(n):
            start, end = self.indptr[i], self.indptr[i + 1]
            if start < end:
                idx = np.searchsorted(self.indices[start:end], i)
                if idx < end - start and self.indices[start + idx] == i:
                    diag[i] = self.data[start + idx]
        return diag


# ============================================================================
# CSC 格式 (Compressed Sparse Column)
# ============================================================================

class CSCMatrix(SparseMatrix):
    """
    CSC (Compressed Sparse Column) 格式稀疏矩阵。

    使用三个数组：data (非零值), indices (行索引), indptr (列指针)。
    适合列切片和稀疏直接求解器。

    属性:
        data: ndarray, 非零元素值
        indices: ndarray, 行索引
        indptr: ndarray, 列指针数组，长度为 列数+1

    示例:
        >>> import numpy as np
        >>> data = np.array([1.0, 2.0, 3.0])
        >>> indices = np.array([0, 1, 2])
        >>> indptr = np.array([0, 1, 2, 3])
        >>> A = CSCMatrix(data, indices, indptr, shape=(3, 3))
        >>> A.toarray()
        array([[1., 0., 0.],
               [0., 2., 0.],
               [0., 0., 3.]])
    """

    def __init__(self, data, indices, indptr, shape=None, dtype=None):
        """
        创建 CSC 格式稀疏矩阵。

        参数:
            data: array_like, 非零元素值
            indices: array_like, 行索引
            indptr: array_like, 列指针
            shape: tuple, 矩阵形状
            dtype: numpy dtype, 数据类型
        """
        self.data = np.asarray(data, dtype=dtype if dtype else None)
        if self.data.dtype == np.int_:
            self.data = self.data.astype(np.float64)
        self.indices = np.asarray(indices, dtype=np.int64)
        self.indptr = np.asarray(indptr, dtype=np.int64)
        if shape is None:
            ncol = len(self.indptr) - 1
            nrow = int(self.indices.max()) + 1 if len(self.indices) > 0 else 0
            shape = (nrow, ncol)
        super().__init__(shape, self.data.dtype)

    @property
    def nnz(self):
        return int(np.count_nonzero(self.data))

    def toarray(self):
        """转换为密集数组"""
        arr = np.zeros(self.shape, dtype=self.dtype)
        for j in range(self.shape[1]):
            start, end = self.indptr[j], self.indptr[j + 1]
            if start < end:
                arr[self.indices[start:end], j] = self.data[start:end]
        return arr

    def tocsr(self):
        """转换为 CSR 格式"""
        return self.tocoo().tocsr()

    def tocsc(self):
        """返回自身的拷贝"""
        return CSCMatrix(self.data.copy(), self.indices.copy(), self.indptr.copy(),
                         shape=self.shape, dtype=self.dtype)

    def tocoo(self):
        """转换为 COO 格式"""
        if len(self.data) == 0:
            return COOMatrix(np.array([], dtype=self.dtype),
                             np.array([], dtype=np.int64),
                             np.array([], dtype=np.int64),
                             shape=self.shape, dtype=self.dtype)
        cols = np.zeros(len(self.data), dtype=np.int64)
        for j in range(self.shape[1]):
            start, end = self.indptr[j], self.indptr[j + 1]
            cols[start:end] = j
        return COOMatrix(self.data.copy(), self.indices.copy(), cols,
                         shape=self.shape, dtype=self.dtype)

    def transpose(self):
        """转置"""
        csr = CSRMatrix(self.data.copy(), self.indices.copy(), self.indptr.copy(),
                        shape=(self.shape[1], self.shape[0]), dtype=self.dtype)
        return csr.tocsc()

    def getcol(self, j):
        """
        获取第 j 列的非零元素。

        参数:
            j: int, 列索引

        返回:
            tuple: (indices, data) 行索引和对应值
        """
        start, end = self.indptr[j], self.indptr[j + 1]
        return self.indices[start:end].copy(), self.data[start:end].copy()
