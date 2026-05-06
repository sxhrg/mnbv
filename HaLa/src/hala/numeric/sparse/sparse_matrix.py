"""
HaLa 稀疏矩阵系统

完整的稀疏矩阵实现，对标 MATLAB 的 sparse 和 SciPy.sparse。

支持格式：
- CSR (Compressed Sparse Row) - 行压缩格式，适合行切片和矩阵-向量乘法
- CSC (Compressed Sparse Column) - 列压缩格式，适合列切片
- COO (Coordinate) - 坐标格式，适合构建稀疏矩阵
- LIL (List of Lists) - 列表格式，适合逐元素构建
- DIA (Diagonal) - 对角格式，适合带状矩阵
- BSR (Block Sparse Row) - 块稀疏格式

算法参考：
- Saad (2003): "Iterative Methods for Sparse Linear Systems"
- Davis (2006): "Direct Methods for Sparse Linear Systems"
- Barrett et al. (1994): "Templates for the Solution of Linear Systems"
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable
import math


class SparseMatrix:
    """
    稀疏矩阵基类

    稀疏矩阵是大部分元素为零的矩阵。
    当非零元素比例 < 10% 时，使用稀疏格式可以显著节省内存和计算时间。

    存储效率对比（n×n 矩阵，nnz 个非零元素）：
    - 密集矩阵：O(n²) 内存
    - CSR/CSC：O(nnz + n) 内存
    - COO：O(3·nnz) 内存
    """

    def __init__(self, shape: Tuple[int, int]):
        self.shape = shape
        self._format = 'base'

    @property
    def nnz(self) -> int:
        """非零元素数量"""
        raise NotImplementedError

    @property
    def density(self) -> float:
        """稀疏度（非零元素比例）"""
        return self.nnz / (self.shape[0] * self.shape[1])

    def toarray(self) -> np.ndarray:
        """转换为密集数组"""
        raise NotImplementedError

    def tocsr(self) -> 'CSRMatrix':
        """转换为 CSR 格式"""
        raise NotImplementedError

    def tocsc(self) -> 'CSCMatrix':
        """转换为 CSC 格式"""
        raise NotImplementedError


class CSRMatrix(SparseMatrix):
    """
    压缩稀疏行格式 (Compressed Sparse Row)

    存储方式：
    - data[]: 非零元素值，按行顺序存储
    - indices[]: 每个非零元素的列索引
    - indptr[]: 行指针，indptr[i]:indptr[i+1] 是第 i 行的元素范围

    优点：
    - 高效的行切片 O(1)
    - 高效的矩阵-向量乘法 O(nnz)
    - 高效的行迭代

    缺点：
    - 列切片较慢 O(nnz)
    - 结构修改代价高

    示例：
    矩阵 [[1, 0, 2],
          [0, 3, 0],
          [4, 0, 5]]

    data = [1, 2, 3, 4, 5]
    indices = [0, 2, 1, 0, 2]
    indptr = [0, 2, 3, 5]

    第 0 行：data[0:2] = [1, 2]，列索引 indices[0:2] = [0, 2]
    第 1 行：data[2:3] = [3]，列索引 indices[2:3] = [1]
    第 2 行：data[3:5] = [4, 5]，列索引 indices[3:5] = [0, 2]
    """

    def __init__(self, data: np.ndarray, indices: np.ndarray,
                 indptr: np.ndarray, shape: Tuple[int, int]):
        super().__init__(shape)
        self.data = np.asarray(data, dtype=np.float64)
        self.indices = np.asarray(indices, dtype=np.int32)
        self.indptr = np.asarray(indptr, dtype=np.int32)
        self._format = 'csr'

        # 验证
        assert len(self.indptr) == shape[0] + 1
        assert self.indptr[-1] == len(self.data)
        assert len(self.data) == len(self.indices)

    @property
    def nnz(self) -> int:
        return len(self.data)

    @classmethod
    def from_dense(cls, A: np.ndarray) -> 'CSRMatrix':
        """从密集矩阵创建 CSR"""
        m, n = A.shape
        data = []
        indices = []
        indptr = [0]

        for i in range(m):
            for j in range(n):
                if A[i, j] != 0:
                    data.append(A[i, j])
                    indices.append(j)
            indptr.append(len(data))

        return cls(np.array(data), np.array(indices),
                   np.array(indptr), (m, n))

    @classmethod
    def from_coo(cls, row: np.ndarray, col: np.ndarray,
                 data: np.ndarray, shape: Tuple[int, int]) -> 'CSRMatrix':
        """从 COO 格式创建 CSR"""
        m, n = shape

        # 按行排序
        order = np.lexsort((col, row))
        row = row[order]
        col = col[order]
        data = data[order]

        # 构建 indptr
        indptr = np.zeros(m + 1, dtype=np.int32)
        for r in row:
            indptr[r + 1] += 1
        indptr = np.cumsum(indptr)

        return cls(data.copy(), col.copy(), indptr, shape)

    def toarray(self) -> np.ndarray:
        """转换为密集数组"""
        A = np.zeros(self.shape, dtype=self.data.dtype)
        for i in range(self.shape[0]):
            start, end = self.indptr[i], self.indptr[i + 1]
            for k in range(start, end):
                A[i, self.indices[k]] = self.data[k]
        return A

    def tocsr(self) -> 'CSRMatrix':
        return self

    def tocsc(self) -> 'CSCMatrix':
        """转换为 CSC 格式"""
        # 转置的 CSR 就是 CSC
        m, n = self.shape

        # 计算每列的非零元素数
        col_counts = np.zeros(n, dtype=np.int32)
        for j in self.indices:
            col_counts[j] += 1

        # 构建 CSC 的 indptr
        indptr = np.zeros(n + 1, dtype=np.int32)
        indptr[1:] = np.cumsum(col_counts)

        # 分配数组
        data = np.zeros(self.nnz, dtype=self.data.dtype)
        indices = np.zeros(self.nnz, dtype=np.int32)

        # 填充
        col_ptr = indptr.copy()
        for i in range(m):
            for k in range(self.indptr[i], self.indptr[i + 1]):
                j = self.indices[k]
                dest = col_ptr[j]
                data[dest] = self.data[k]
                indices[dest] = i
                col_ptr[j] += 1

        return CSCMatrix(data, indices, indptr, (m, n))

    def __getitem__(self, key):
        """支持切片访问"""
        if isinstance(key, int):
            # 获取一行
            start, end = self.indptr[key], self.indptr[key + 1]
            row = np.zeros(self.shape[1])
            for k in range(start, end):
                row[self.indices[k]] = self.data[k]
            return row
        raise NotImplementedError("仅支持整数行索引")

    def matvec(self, x: np.ndarray) -> np.ndarray:
        """
        矩阵-向量乘法 y = A @ x

        这是 CSR 格式最高效的操作，O(nnz) 时间复杂度。

        算法：
        for i in range(m):
            y[i] = sum(data[k] * x[indices[k]] for k in range(indptr[i], indptr[i+1]))
        """
        m, n = self.shape
        assert len(x) == n, f"向量长度 {len(x)} 与矩阵列数 {n} 不匹配"

        y = np.zeros(m, dtype=self.data.dtype)
        for i in range(m):
            start, end = self.indptr[i], self.indptr[i + 1]
            for k in range(start, end):
                y[i] += self.data[k] * x[self.indices[k]]
        return y

    def rmatvec(self, x: np.ndarray) -> np.ndarray:
        """
        转置矩阵-向量乘法 y = A.T @ x
        """
        m, n = self.shape
        assert len(x) == m

        y = np.zeros(n, dtype=self.data.dtype)
        for i in range(m):
            start, end = self.indptr[i], self.indptr[i + 1]
            for k in range(start, end):
                y[self.indices[k]] += self.data[k] * x[i]
        return y

    def __matmul__(self, other):
        if isinstance(other, np.ndarray) and other.ndim == 1:
            return self.matvec(other)
        raise NotImplementedError

    def __add__(self, other: 'CSRMatrix') -> 'CSRMatrix':
        """稀疏矩阵加法"""
        assert self.shape == other.shape

        # 转换为密集再相加（简化实现）
        # 生产环境应使用符号加法
        result = self.toarray() + other.toarray()
        return CSRMatrix.from_dense(result)

    def __mul__(self, scalar: float) -> 'CSRMatrix':
        """标量乘法"""
        return CSRMatrix(self.data * scalar, self.indices.copy(),
                        self.indptr.copy(), self.shape)

    def transpose(self) -> 'CSRMatrix':
        """转置"""
        return self.tocsc().tocsr_transposed()

    @property
    def T(self) -> 'CSRMatrix':
        return self.transpose()

    def diagonal(self) -> np.ndarray:
        """提取对角线"""
        n = min(self.shape)
        diag = np.zeros(n, dtype=self.data.dtype)

        for i in range(n):
            start, end = self.indptr[i], self.indptr[i + 1]
            for k in range(start, end):
                if self.indices[k] == i:
                    diag[i] = self.data[k]
                    break
        return diag


class CSCMatrix(SparseMatrix):
    """
    压缩稀疏列格式 (Compressed Sparse Column)

    与 CSR 类似，但按列压缩。

    存储方式：
    - data[]: 非零元素值，按列顺序存储
    - indices[]: 每个非零元素的行索引
    - indptr[]: 列指针

    优点：
    - 高效的列切片 O(1)
    - 高效的 A.T @ x 操作
    - 适合直接求解器（LU 分解）
    """

    def __init__(self, data: np.ndarray, indices: np.ndarray,
                 indptr: np.ndarray, shape: Tuple[int, int]):
        super().__init__(shape)
        self.data = np.asarray(data, dtype=np.float64)
        self.indices = np.asarray(indices, dtype=np.int32)
        self.indptr = np.asarray(indptr, dtype=np.int32)
        self._format = 'csc'

    @property
    def nnz(self) -> int:
        return len(self.data)

    def toarray(self) -> np.ndarray:
        A = np.zeros(self.shape, dtype=self.data.dtype)
        m, n = self.shape
        for j in range(n):
            start, end = self.indptr[j], self.indptr[j + 1]
            for k in range(start, end):
                A[self.indices[k], j] = self.data[k]
        return A

    def tocsr(self) -> CSRMatrix:
        """转换为 CSR"""
        # CSC 的转置就是 CSR
        m, n = self.shape

        row_counts = np.zeros(m, dtype=np.int32)
        for i in self.indices:
            row_counts[i] += 1

        indptr = np.zeros(m + 1, dtype=np.int32)
        indptr[1:] = np.cumsum(row_counts)

        data = np.zeros(self.nnz, dtype=self.data.dtype)
        indices = np.zeros(self.nnz, dtype=np.int32)

        row_ptr = indptr.copy()
        for j in range(n):
            for k in range(self.indptr[j], self.indptr[j + 1]):
                i = self.indices[k]
                dest = row_ptr[i]
                data[dest] = self.data[k]
                indices[dest] = j
                row_ptr[i] += 1

        return CSRMatrix(data, indices, indptr, (m, n))

    def tocsc(self) -> 'CSCMatrix':
        return self

    def tocsr_transposed(self) -> CSRMatrix:
        """返回转置的 CSR 格式"""
        return CSRMatrix(self.data.copy(), self.indices.copy(),
                        self.indptr.copy(), (self.shape[1], self.shape[0]))


class COOMatrix(SparseMatrix):
    """
    坐标格式 (Coordinate Format)

    最简单的稀疏格式，直接存储 (行, 列, 值) 三元组。

    存储方式：
    - row[]: 行索引
    - col[]: 列索引
    - data[]: 值

    优点：
    - 构建简单直观
    - 支持重复索引（自动求和）
    - 格式转换的中间格式

    缺点：
    - 不适合算术运算
    - 访问单个元素 O(nnz)
    """

    def __init__(self, row: np.ndarray, col: np.ndarray,
                 data: np.ndarray, shape: Tuple[int, int]):
        super().__init__(shape)
        self.row = np.asarray(row, dtype=np.int32)
        self.col = np.asarray(col, dtype=np.int32)
        self.data = np.asarray(data, dtype=np.float64)
        self._format = 'coo'

    @property
    def nnz(self) -> int:
        return len(self.data)

    def tocsr(self) -> CSRMatrix:
        return CSRMatrix.from_coo(self.row, self.col, self.data, self.shape)

    def tocsc(self) -> CSCMatrix:
        return self.tocsr().tocsc()

    def toarray(self) -> np.ndarray:
        A = np.zeros(self.shape, dtype=self.data.dtype)
        for i, j, v in zip(self.row, self.col, self.data):
            A[i, j] += v  # 支持重复索引
        return A


class DIAMatrix(SparseMatrix):
    """
    对角格式 (Diagonal Format)

    专门用于带状矩阵和对角矩阵。

    存储方式：
    - data: 二维数组，每行是一条对角线
    - offsets: 对角线偏移量（0=主对角线，正=上方，负=下方）

    示例：
    三对角矩阵：
    [[2, -1,  0,  0],
     [-1, 2, -1,  0],
     [0, -1,  2, -1],
     [0,  0, -1,  2]]

    offsets = [-1, 0, 1]
    data = [[-1, -1, -1, 0],    # 下对角线
            [2, 2, 2, 2],       # 主对角线
            [0, -1, -1, -1]]    # 上对角线

    优点：
    - 非常节省内存 O(n·k)，k 是对角线数
    - 矩阵-向量乘法极快
    - 适合 PDE 离散化产生的矩阵
    """

    def __init__(self, data: np.ndarray, offsets: np.ndarray,
                 shape: Tuple[int, int]):
        super().__init__(shape)
        self.data = np.asarray(data, dtype=np.float64)
        self.offsets = np.asarray(offsets, dtype=np.int32)
        self._format = 'dia'

    @property
    def nnz(self) -> int:
        count = 0
        m, n = self.shape
        for k, offset in enumerate(self.offsets):
            if offset >= 0:
                diag_len = min(m, n - offset)
            else:
                diag_len = min(m + offset, n)
            count += diag_len
        return count

    def matvec(self, x: np.ndarray) -> np.ndarray:
        """
        对角矩阵-向量乘法

        这是 DIA 格式最高效的操作。
        """
        m, n = self.shape
        y = np.zeros(m, dtype=self.data.dtype)

        for k, offset in enumerate(self.offsets):
            if offset >= 0:
                # 上对角线
                i_start, i_end = 0, min(m, n - offset)
                j_start = offset
            else:
                # 下对角线
                i_start, i_end = -offset, min(m, n - offset)
                j_start = 0

            for i in range(i_start, i_end):
                j = j_start + (i - i_start)
                if 0 <= j < n:
                    y[i] += self.data[k, i] * x[j]

        return y

    def toarray(self) -> np.ndarray:
        A = np.zeros(self.shape, dtype=self.data.dtype)
        m, n = self.shape

        for k, offset in enumerate(self.offsets):
            if offset >= 0:
                for i in range(min(m, n - offset)):
                    A[i, i + offset] = self.data[k, i]
            else:
                for i in range(-offset, min(m, n - offset)):
                    A[i, i + offset] = self.data[k, i]

        return A


# ==================== 稀疏矩阵构建函数 ====================

def sparse_eye(n: int, format: str = 'csr') -> SparseMatrix:
    """
    创建稀疏单位矩阵

    Args:
        n: 矩阵大小
        format: 输出格式 ('csr', 'csc', 'coo', 'dia')

    Returns:
        n×n 稀疏单位矩阵
    """
    if format == 'dia':
        return DIAMatrix(np.ones((1, n)), np.array([0]), (n, n))

    data = np.ones(n)
    indices = np.arange(n)

    if format == 'csr':
        indptr = np.arange(n + 1)
        return CSRMatrix(data, indices, indptr, (n, n))
    elif format == 'csc':
        indptr = np.arange(n + 1)
        return CSCMatrix(data, indices, indptr, (n, n))
    elif format == 'coo':
        return COOMatrix(indices, indices, data, (n, n))
    else:
        raise ValueError(f"未知格式: {format}")


def sparse_diags(diagonals: List[np.ndarray], offsets: List[int],
                 shape: Tuple[int, int], format: str = 'csr') -> SparseMatrix:
    """
    从对角线创建稀疏矩阵

    Args:
        diagonals: 对角线值列表
        offsets: 对角线偏移量列表（0=主对角线）
        shape: 矩阵形状
        format: 输出格式

    Returns:
        稀疏对角矩阵

    Examples:
        >>> # 三对角矩阵
        >>> A = sparse_diags([[-1]*3, [2]*4, [-1]*3], [-1, 0, 1], (4, 4))
    """
    m, n = shape

    if format == 'dia':
        max_len = max(m, n)
        data = np.zeros((len(offsets), max_len))
        for k, (diag, offset) in enumerate(zip(diagonals, offsets)):
            if offset >= 0:
                data[k, :len(diag)] = diag
            else:
                data[k, -offset:len(diag)-offset] = diag
        return DIAMatrix(data, np.array(offsets), shape)

    # COO 格式作为中间格式
    row = []
    col = []
    data = []

    for diag, offset in zip(diagonals, offsets):
        if offset >= 0:
            for i, v in enumerate(diag):
                if i < m and i + offset < n:
                    row.append(i)
                    col.append(i + offset)
                    data.append(v)
        else:
            for i, v in enumerate(diag):
                if i - offset < m and i < n:
                    row.append(i - offset)
                    col.append(i)
                    data.append(v)

    coo = COOMatrix(np.array(row), np.array(col), np.array(data), shape)

    if format == 'csr':
        return coo.tocsr()
    elif format == 'csc':
        return coo.tocsc()
    else:
        return coo


def sparse_random(m: int, n: int, density: float = 0.01,
                  format: str = 'csr') -> SparseMatrix:
    """
    创建随机稀疏矩阵

    Args:
        m, n: 矩阵形状
        density: 非零元素比例
        format: 输出格式

    Returns:
        随机稀疏矩阵
    """
    nnz = int(m * n * density)
    row = np.random.randint(0, m, nnz)
    col = np.random.randint(0, n, nnz)
    data = np.random.randn(nnz)

    coo = COOMatrix(row, col, data, (m, n))

    if format == 'csr':
        return coo.tocsr()
    elif format == 'csc':
        return coo.tocsc()
    else:
        return coo


# ==================== 稀疏矩阵工具函数 ====================

def sparse_kron(A: SparseMatrix, B: SparseMatrix) -> CSRMatrix:
    """
    稀疏 Kronecker 积

    C = A ⊗ B，其中 C[i*p+k, j*q+l] = A[i,j] * B[k,l]

    应用：PDE 离散化、量子力学
    """
    A_csr = A.tocsr()
    B_csr = B.tocsr()

    ma, na = A_csr.shape
    mb, nb = B_csr.shape

    # 结果矩阵大小
    mc, nc = ma * mb, na * nb

    # 预估非零元素数
    nnz_est = A_csr.nnz * B_csr.nnz

    row = []
    col = []
    data = []

    for ia in range(ma):
        for ka in range(A_csr.indptr[ia], A_csr.indptr[ia + 1]):
            ja = A_csr.indices[ka]
            va = A_csr.data[ka]

            for ib in range(mb):
                for kb in range(B_csr.indptr[ib], B_csr.indptr[ib + 1]):
                    jb = B_csr.indices[kb]
                    vb = B_csr.data[kb]

                    row.append(ia * mb + ib)
                    col.append(ja * nb + jb)
                    data.append(va * vb)

    coo = COOMatrix(np.array(row), np.array(col), np.array(data), (mc, nc))
    return coo.tocsr()


def sparse_hstack(blocks: List[SparseMatrix]) -> CSRMatrix:
    """水平拼接稀疏矩阵 [A, B, C, ...]"""
    # 检查行数一致
    m = blocks[0].shape[0]
    for B in blocks[1:]:
        assert B.shape[0] == m

    # 计算总列数
    n_total = sum(B.shape[1] for B in blocks)

    # 转换为 COO 并拼接
    row = []
    col = []
    data = []
    col_offset = 0

    for B in blocks:
        csr = B.tocsr()
        for i in range(csr.shape[0]):
            for k in range(csr.indptr[i], csr.indptr[i + 1]):
                row.append(i)
                col.append(csr.indices[k] + col_offset)
                data.append(csr.data[k])
        col_offset += csr.shape[1]

    coo = COOMatrix(np.array(row), np.array(col), np.array(data), (m, n_total))
    return coo.tocsr()


def sparse_vstack(blocks: List[SparseMatrix]) -> CSRMatrix:
    """垂直拼接稀疏矩阵"""
    n = blocks[0].shape[1]
    for B in blocks[1:]:
        assert B.shape[1] == n

    m_total = sum(B.shape[0] for B in blocks)

    row = []
    col = []
    data = []
    row_offset = 0

    for B in blocks:
        csr = B.tocsr()
        for i in range(csr.shape[0]):
            for k in range(csr.indptr[i], csr.indptr[i + 1]):
                row.append(i + row_offset)
                col.append(csr.indices[k])
                data.append(csr.data[k])
        row_offset += csr.shape[0]

    coo = COOMatrix(np.array(row), np.array(col), np.array(data), (m_total, n))
    return coo.tocsr()
