"""
稀疏矩阵格式扩展模块

提供 DIA, DOK, LIL 格式以及构造函数。
"""

import numpy as np
from .formats import SparseMatrix, COOMatrix, CSRMatrix, CSCMatrix


# ============================================================================
# DIA 格式 (Diagonal)
# ============================================================================

class DIAMatrix(SparseMatrix):
    """
    DIA (Diagonal) 格式稀疏矩阵。

    使用对角线偏移量和对角线数据存储。适合带状矩阵。

    属性:
        data: ndarray, 形状 (num_diags, max_dim)，每行是一条对角线
        offsets: ndarray, 对角线偏移量（0=主对角线，正=上方，负=下方）
        shape: tuple, 矩阵形状

    示例:
        >>> import numpy as np
        >>> data = np.array([[1,2,3],[4,5,6]])
        >>> offsets = np.array([0, 1])
        >>> A = DIAMatrix(data, offsets, shape=(3, 3))
        >>> A.toarray()
        array([[1., 4., 0.],
               [0., 2., 5.],
               [0., 0., 3.]])
    """

    def __init__(self, data, offsets, shape=None, dtype=None):
        self.data = np.asarray(data, dtype=dtype if dtype else float)
        self.offsets = np.asarray(offsets, dtype=np.int64)
        if shape is None:
            n = self.data.shape[1] if self.data.ndim == 2 else 0
            shape = (n, n)
        super().__init__(shape, self.data.dtype)

    @property
    def nnz(self):
        count = 0
        m, n = self.shape
        for i, off in enumerate(self.offsets):
            diag_len = min(m, n - off) if off >= 0 else min(m + off, n)
            if diag_len > 0:
                start = max(0, -off)
                count += int(np.count_nonzero(self.data[i, start:start + diag_len]))
        return count

    def toarray(self):
        arr = np.zeros(self.shape, dtype=self.dtype)
        m, n = self.shape
        for i, off in enumerate(self.offsets):
            diag_len = min(m, n - off) if off >= 0 else min(m + off, n)
            if diag_len <= 0:
                continue
            row_start = max(0, -off)
            col_start = max(0, off)
            for k in range(diag_len):
                arr[row_start + k, col_start + k] = self.data[i, row_start + k]
        return arr

    def tocoo(self):
        rows, cols, vals = [], [], []
        m, n = self.shape
        for i, off in enumerate(self.offsets):
            diag_len = min(m, n - off) if off >= 0 else min(m + off, n)
            if diag_len <= 0:
                continue
            row_start = max(0, -off)
            col_start = max(0, off)
            for k in range(diag_len):
                v = self.data[i, row_start + k]
                if v != 0:
                    rows.append(row_start + k)
                    cols.append(col_start + k)
                    vals.append(v)
        if len(vals) == 0:
            return COOMatrix(np.array([], dtype=self.dtype),
                             np.array([], dtype=np.int64),
                             np.array([], dtype=np.int64), shape=self.shape)
        return COOMatrix(np.array(vals, dtype=self.dtype),
                         np.array(rows, dtype=np.int64),
                         np.array(cols, dtype=np.int64), shape=self.shape)

    def tocsr(self):
        return self.tocoo().tocsr()

    def tocsc(self):
        return self.tocoo().tocsc()

    def transpose(self):
        new_offsets = -self.offsets
        m, n = self.shape
        max_dim = max(m, n)
        new_data = np.zeros((len(self.offsets), max_dim), dtype=self.dtype)
        for i, off in enumerate(self.offsets):
            new_off = -off
            diag_len = min(m, n - off) if off >= 0 else min(m + off, n)
            if diag_len <= 0:
                continue
            old_start = max(0, -off)
            new_start = max(0, -new_off)
            for k in range(diag_len):
                new_data[i, new_start + k] = self.data[i, old_start + k]
        return DIAMatrix(new_data, new_offsets, shape=(n, m), dtype=self.dtype)


# ============================================================================
# DOK 格式 (Dictionary of Keys)
# ============================================================================

class DOKMatrix(SparseMatrix):
    """
    DOK (Dictionary of Keys) 格式稀疏矩阵。

    使用字典 {(i, j): value} 存储非零元素。
    适合逐个构建稀疏矩阵。

    示例:
        >>> A = DOKMatrix(shape=(3, 3))
        >>> A[0, 0] = 1.0
        >>> A[1, 1] = 2.0
        >>> A.toarray()
        array([[1., 0., 0.],
               [0., 2., 0.],
               [0., 0., 0.]])
    """

    def __init__(self, shape, dtype=None, data=None):
        super().__init__(shape, dtype)
        self._dict = {}
        if data is not None:
            self._dict.update(data)

    @property
    def nnz(self):
        return sum(1 for v in self._dict.values() if v != 0)

    def __setitem__(self, key, value):
        i, j = key
        if not (0 <= i < self.shape[0] and 0 <= j < self.shape[1]):
            raise IndexError(f"索引 ({i}, {j}) 超出范围 {self.shape}")
        if value != 0:
            self._dict[(i, j)] = float(value)
        elif (i, j) in self._dict:
            del self._dict[(i, j)]

    def __getitem__(self, key):
        i, j = key
        return self._dict.get((i, j), 0.0)

    def toarray(self):
        arr = np.zeros(self.shape, dtype=self.dtype)
        for (i, j), v in self._dict.items():
            arr[i, j] = v
        return arr

    def tocoo(self):
        if not self._dict:
            return COOMatrix(np.array([], dtype=self.dtype),
                             np.array([], dtype=np.int64),
                             np.array([], dtype=np.int64), shape=self.shape)
        items = [(i, j, v) for (i, j), v in self._dict.items() if v != 0]
        if not items:
            return COOMatrix(np.array([], dtype=self.dtype),
                             np.array([], dtype=np.int64),
                             np.array([], dtype=np.int64), shape=self.shape)
        rows, cols, vals = zip(*items)
        return COOMatrix(np.array(vals, dtype=self.dtype),
                         np.array(rows, dtype=np.int64),
                         np.array(cols, dtype=np.int64), shape=self.shape)

    def tocsr(self):
        return self.tocoo().tocsr()

    def tocsc(self):
        return self.tocoo().tocsc()

    def transpose(self):
        new_dict = {(j, i): v for (i, j), v in self._dict.items()}
        return DOKMatrix(shape=(self.shape[1], self.shape[0]),
                         dtype=self.dtype, data=new_dict)

    def copy(self):
        return DOKMatrix(shape=self.shape, dtype=self.dtype, data=self._dict.copy())


# ============================================================================
# LIL 格式 (List of Lists)
# ============================================================================

class LILMatrix(SparseMatrix):
    """
    LIL (List of Lists) 格式稀疏矩阵。

    每行用两个列表存储：列索引列表和值列表。
    适合逐行构建稀疏矩阵。

    示例:
        >>> A = LILMatrix(shape=(3, 3))
        >>> A[0, 0] = 1.0
        >>> A[1, 2] = 5.0
        >>> A.toarray()
        array([[1., 0., 0.],
               [0., 0., 5.],
               [0., 0., 0.]])
    """

    def __init__(self, shape, dtype=None):
        super().__init__(shape, dtype)
        self.rows = [[] for _ in range(shape[0])]
        self.data = [[] for _ in range(shape[0])]

    @property
    def nnz(self):
        count = 0
        for row_data in self.data:
            count += sum(1 for v in row_data if v != 0)
        return count

    def __setitem__(self, key, value):
        i, j = key
        if not (0 <= i < self.shape[0] and 0 <= j < self.shape[1]):
            raise IndexError(f"索引 ({i}, {j}) 超出范围 {self.shape}")
        try:
            pos = self.rows[i].index(j)
            if value != 0:
                self.data[i][pos] = float(value)
            else:
                del self.rows[i][pos]
                del self.data[i][pos]
        except ValueError:
            if value != 0:
                # 插入保持有序
                import bisect
                pos = bisect.bisect_left(self.rows[i], j)
                self.rows[i].insert(pos, j)
                self.data[i].insert(pos, float(value))

    def __getitem__(self, key):
        i, j = key
        try:
            pos = self.rows[i].index(j)
            return self.data[i][pos]
        except ValueError:
            return 0.0

    def toarray(self):
        arr = np.zeros(self.shape, dtype=self.dtype)
        for i in range(self.shape[0]):
            for j, v in zip(self.rows[i], self.data[i]):
                arr[i, j] = v
        return arr

    def tocoo(self):
        all_rows, all_cols, all_vals = [], [], []
        for i in range(self.shape[0]):
            for j, v in zip(self.rows[i], self.data[i]):
                if v != 0:
                    all_rows.append(i)
                    all_cols.append(j)
                    all_vals.append(v)
        if not all_vals:
            return COOMatrix(np.array([], dtype=self.dtype),
                             np.array([], dtype=np.int64),
                             np.array([], dtype=np.int64), shape=self.shape)
        return COOMatrix(np.array(all_vals, dtype=self.dtype),
                         np.array(all_rows, dtype=np.int64),
                         np.array(all_cols, dtype=np.int64), shape=self.shape)

    def tocsr(self):
        return self.tocoo().tocsr()

    def tocsc(self):
        return self.tocoo().tocsc()

    def transpose(self):
        result = LILMatrix(shape=(self.shape[1], self.shape[0]), dtype=self.dtype)
        for i in range(self.shape[0]):
            for j, v in zip(self.rows[i], self.data[i]):
                result[j, i] = v
        return result

    def getrow(self, i):
        return list(self.rows[i]), list(self.data[i])


# ============================================================================
# 构造函数
# ============================================================================

def speye(n, m=None, k=0, dtype=None, format='csr'):
    """
    创建稀疏单位矩阵（或对角线为1的矩阵）。

    对标 MATLAB 的 speye 函数。

    参数:
        n: int, 行数
        m: int, 列数，默认等于 n
        k: int, 对角线偏移，默认 0（主对角线）
        dtype: numpy dtype, 数据类型
        format: str, 输出格式 ('csr', 'csc', 'coo')

    返回:
        SparseMatrix: 稀疏单位矩阵

    示例:
        >>> I = speye(3)
        >>> I.toarray()
        array([[1., 0., 0.],
               [0., 1., 0.],
               [0., 0., 1.]])
    """
    if m is None:
        m = n
    if dtype is None:
        dtype = np.float64
    diag_len = min(n, m - k) if k >= 0 else min(n + k, m)
    if diag_len <= 0:
        coo = COOMatrix(np.array([], dtype=dtype),
                        np.array([], dtype=np.int64),
                        np.array([], dtype=np.int64), shape=(n, m))
    else:
        row_start = max(0, -k)
        col_start = max(0, k)
        rows = np.arange(row_start, row_start + diag_len, dtype=np.int64)
        cols = np.arange(col_start, col_start + diag_len, dtype=np.int64)
        data = np.ones(diag_len, dtype=dtype)
        coo = COOMatrix(data, rows, cols, shape=(n, m))
    if format == 'csr':
        return coo.tocsr()
    elif format == 'csc':
        return coo.tocsc()
    return coo


def spdiags(data, diags, m, n, dtype=None):
    """
    从对角线数据创建稀疏矩阵。

    对标 MATLAB 的 spdiags 函数。

    参数:
        data: ndarray, 形状 (num_diags, max_len)，每行是一条对角线的数据
        diags: array_like, 对角线偏移量
        m: int, 行数
        n: int, 列数
        dtype: numpy dtype, 数据类型

    返回:
        CSRMatrix: 稀疏矩阵

    示例:
        >>> import numpy as np
        >>> data = np.array([[1,2,3],[4,5,6],[7,8,9]])
        >>> A = spdiags(data, [-1, 0, 1], 3, 3)
        >>> A.toarray()
        array([[5., 9., 0.],
               [1., 6., 0.],
               [0., 2., 0.]])
    """
    data = np.asarray(data, dtype=dtype if dtype else float)
    diags = np.asarray(diags, dtype=np.int64)
    if data.ndim == 1:
        data = data.reshape(1, -1)
    rows, cols, vals = [], [], []
    for i, d in enumerate(diags):
        diag_len = min(m, n - d) if d >= 0 else min(m + d, n)
        if diag_len <= 0:
            continue
        row_start = max(0, -d)
        col_start = max(0, d)
        for k in range(diag_len):
            idx = col_start + k if d >= 0 else row_start + k
            if idx < data.shape[1]:
                v = data[i, idx]
                if v != 0:
                    rows.append(row_start + k)
                    cols.append(col_start + k)
                    vals.append(v)
    if not vals:
        return CSRMatrix(np.array([], dtype=data.dtype),
                         np.array([], dtype=np.int64),
                         np.zeros(m + 1, dtype=np.int64), shape=(m, n))
    return COOMatrix(np.array(vals), np.array(rows), np.array(cols),
                     shape=(m, n)).tocsr()


def sprand(m, n, density=0.01, dtype=None, random_state=None):
    """
    创建随机稀疏矩阵。

    对标 MATLAB 的 sprand 函数。

    参数:
        m: int, 行数
        n: int, 列数
        density: float, 非零元素密度，范围 [0, 1]
        dtype: numpy dtype, 数据类型
        random_state: int 或 RandomState, 随机种子

    返回:
        CSRMatrix: 随机稀疏矩阵

    示例:
        >>> A = sprand(5, 5, density=0.3, random_state=42)
        >>> 0 < A.nnz <= 25
        True
    """
    if dtype is None:
        dtype = np.float64
    rng = np.random.RandomState(random_state) if isinstance(random_state, int) else (
        random_state if random_state is not None else np.random.RandomState())
    nnz = int(m * n * density)
    if nnz == 0:
        return CSRMatrix(np.array([], dtype=dtype),
                         np.array([], dtype=np.int64),
                         np.zeros(m + 1, dtype=np.int64), shape=(m, n))
    rows = rng.randint(0, m, size=nnz)
    cols = rng.randint(0, n, size=nnz)
    data = rng.rand(nnz).astype(dtype)
    return COOMatrix(data, rows, cols, shape=(m, n)).tocsr()


def sprandn(m, n, density=0.01, dtype=None, random_state=None):
    """
    创建正态分布随机稀疏矩阵。

    参数:
        m: int, 行数
        n: int, 列数
        density: float, 非零元素密度
        dtype: numpy dtype, 数据类型
        random_state: int 或 RandomState, 随机种子

    返回:
        CSRMatrix: 随机稀疏矩阵
    """
    if dtype is None:
        dtype = np.float64
    rng = np.random.RandomState(random_state) if isinstance(random_state, int) else (
        random_state if random_state is not None else np.random.RandomState())
    nnz = int(m * n * density)
    if nnz == 0:
        return CSRMatrix(np.array([], dtype=dtype),
                         np.array([], dtype=np.int64),
                         np.zeros(m + 1, dtype=np.int64), shape=(m, n))
    rows = rng.randint(0, m, size=nnz)
    cols = rng.randint(0, n, size=nnz)
    data = rng.randn(nnz).astype(dtype)
    return COOMatrix(data, rows, cols, shape=(m, n)).tocsr()


def spzeros(m, n, dtype=None):
    """
    创建全零稀疏矩阵。

    参数:
        m: int, 行数
        n: int, 列数
        dtype: numpy dtype, 数据类型

    返回:
        CSRMatrix: 全零稀疏矩阵
    """
    if dtype is None:
        dtype = np.float64
    return CSRMatrix(np.array([], dtype=dtype),
                     np.array([], dtype=np.int64),
                     np.zeros(m + 1, dtype=np.int64), shape=(m, n))


def sparse(row, col, data, m=None, n=None, dtype=None):
    """
    从坐标数据创建稀疏矩阵。

    对标 MATLAB 的 sparse(i, j, v, m, n) 函数。

    参数:
        row: array_like, 行索引
        col: array_like, 列索引
        data: array_like, 非零元素值
        m: int, 行数（可选，自动推断）
        n: int, 列数（可选，自动推断）
        dtype: numpy dtype, 数据类型

    返回:
        CSRMatrix: 稀疏矩阵

    示例:
        >>> import numpy as np
        >>> A = sparse([0,1,2], [0,1,2], [1,2,3], 3, 3)
        >>> A.toarray()
        array([[1., 0., 0.],
               [0., 2., 0.],
               [0., 0., 3.]])
    """
    row = np.asarray(row, dtype=np.int64)
    col = np.asarray(col, dtype=np.int64)
    data = np.asarray(data, dtype=dtype if dtype else float)
    if m is None:
        m = int(row.max()) + 1 if len(row) > 0 else 0
    if n is None:
        n = int(col.max()) + 1 if len(col) > 0 else 0
    return COOMatrix(data, row, col, shape=(m, n)).tocsr()


# ============================================================================
# 拼接操作
# ============================================================================

def hstack(blocks):
    """
    水平拼接稀疏矩阵。

    对标 MATLAB 的 [A, B] 操作。

    参数:
        blocks: list, 稀疏矩阵列表

    返回:
        CSRMatrix: 拼接后的稀疏矩阵
    """
    if not blocks:
        raise ValueError("空的矩阵列表")
    m = blocks[0].shape[0]
    for b in blocks:
        if b.shape[0] != m:
            raise ValueError("所有矩阵的行数必须相同")
    col_offset = 0
    all_rows, all_cols, all_data = [], [], []
    total_n = 0
    for b in blocks:
        coo = b.tocoo()
        all_rows.append(coo.row)
        all_cols.append(coo.col + col_offset)
        all_data.append(coo.data)
        col_offset += b.shape[1]
        total_n += b.shape[1]
    rows = np.concatenate(all_rows) if all_rows else np.array([], dtype=np.int64)
    cols = np.concatenate(all_cols) if all_cols else np.array([], dtype=np.int64)
    data = np.concatenate(all_data) if all_data else np.array([], dtype=np.float64)
    return COOMatrix(data, rows, cols, shape=(m, total_n)).tocsr()


def vstack(blocks):
    """
    垂直拼接稀疏矩阵。

    对标 MATLAB 的 [A; B] 操作。

    参数:
        blocks: list, 稀疏矩阵列表

    返回:
        CSRMatrix: 拼接后的稀疏矩阵
    """
    if not blocks:
        raise ValueError("空的矩阵列表")
    n = blocks[0].shape[1]
    for b in blocks:
        if b.shape[1] != n:
            raise ValueError("所有矩阵的列数必须相同")
    row_offset = 0
    all_rows, all_cols, all_data = [], [], []
    total_m = 0
    for b in blocks:
        coo = b.tocoo()
        all_rows.append(coo.row + row_offset)
        all_cols.append(coo.col)
        all_data.append(coo.data)
        row_offset += b.shape[0]
        total_m += b.shape[0]
    rows = np.concatenate(all_rows) if all_rows else np.array([], dtype=np.int64)
    cols = np.concatenate(all_cols) if all_cols else np.array([], dtype=np.int64)
    data = np.concatenate(all_data) if all_data else np.array([], dtype=np.float64)
    return COOMatrix(data, rows, cols, shape=(total_m, n)).tocsr()


def bmat(blocks):
    """
    从块矩阵构建稀疏矩阵。

    对标 MATLAB 的块矩阵拼接。

    参数:
        blocks: list of list, 二维块矩阵列表，None 表示零块

    返回:
        CSRMatrix: 拼接后的稀疏矩阵

    示例:
        >>> import numpy as np
        >>> A = speye(2)
        >>> B = spzeros(2, 2)
        >>> C = bmat([[A, B], [B, A]])
        >>> C.shape
        (4, 4)
    """
    if not blocks or not blocks[0]:
        raise ValueError("空的块矩阵")
    brow = len(blocks)
    bcol = len(blocks[0])
    # 确定每个块行/列的尺寸
    row_sizes = [0] * brow
    col_sizes = [0] * bcol
    for i in range(brow):
        for j in range(bcol):
            if blocks[i][j] is not None:
                if row_sizes[i] == 0:
                    row_sizes[i] = blocks[i][j].shape[0]
                if col_sizes[j] == 0:
                    col_sizes[j] = blocks[i][j].shape[1]
    all_rows, all_cols, all_data = [], [], []
    row_offset = 0
    for i in range(brow):
        col_offset = 0
        for j in range(bcol):
            if blocks[i][j] is not None:
                coo = blocks[i][j].tocoo()
                all_rows.append(coo.row + row_offset)
                all_cols.append(coo.col + col_offset)
                all_data.append(coo.data)
            col_offset += col_sizes[j]
        row_offset += row_sizes[i]
    total_m = sum(row_sizes)
    total_n = sum(col_sizes)
    rows = np.concatenate(all_rows) if all_rows else np.array([], dtype=np.int64)
    cols = np.concatenate(all_cols) if all_cols else np.array([], dtype=np.int64)
    data = np.concatenate(all_data) if all_data else np.array([], dtype=np.float64)
    return COOMatrix(data, rows, cols, shape=(total_m, total_n)).tocsr()


def kron(A, B):
    """
    稀疏矩阵的 Kronecker 积。

    对标 MATLAB 的 kron 函数。

    参数:
        A: SparseMatrix, 左矩阵
        B: SparseMatrix, 右矩阵

    返回:
        CSRMatrix: Kronecker 积

    示例:
        >>> import numpy as np
        >>> A = speye(2)
        >>> B = speye(2)
        >>> C = kron(A, B)
        >>> C.shape
        (4, 4)
    """
    a_coo = A.tocoo()
    b_coo = B.tocoo()
    ma, na = A.shape
    mb, nb = B.shape
    rows, cols, vals = [], [], []
    for k in range(len(a_coo.data)):
        if a_coo.data[k] == 0:
            continue
        ai, aj, av = a_coo.row[k], a_coo.col[k], a_coo.data[k]
        for l in range(len(b_coo.data)):
            if b_coo.data[l] == 0:
                continue
            bi, bj, bv = b_coo.row[l], b_coo.col[l], b_coo.data[l]
            rows.append(ai * mb + bi)
            cols.append(aj * nb + bj)
            vals.append(av * bv)
    shape = (ma * mb, na * nb)
    if not vals:
        return spzeros(shape[0], shape[1])
    return COOMatrix(np.array(vals), np.array(rows, dtype=np.int64),
                     np.array(cols, dtype=np.int64), shape=shape).tocsr()


def triu(matrix, k=0):
    """
    提取稀疏矩阵的上三角部分。

    参数:
        matrix: SparseMatrix, 输入矩阵
        k: int, 对角线偏移，默认 0

    返回:
        CSRMatrix: 上三角稀疏矩阵
    """
    coo = matrix.tocoo()
    mask = coo.col >= coo.row + k
    return COOMatrix(coo.data[mask], coo.row[mask], coo.col[mask],
                     shape=matrix.shape).tocsr()


def tril(matrix, k=0):
    """
    提取稀疏矩阵的下三角部分。

    参数:
        matrix: SparseMatrix, 输入矩阵
        k: int, 对角线偏移，默认 0

    返回:
        CSRMatrix: 下三角稀疏矩阵
    """
    coo = matrix.tocoo()
    mask = coo.col <= coo.row + k
    return COOMatrix(coo.data[mask], coo.row[mask], coo.col[mask],
                     shape=matrix.shape).tocsr()
