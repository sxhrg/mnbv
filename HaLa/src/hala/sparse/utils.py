"""
稀疏矩阵工具函数模块

提供稀疏矩阵的检查、查询、可视化数据等实用工具函数。
对标 MATLAB 的 spy, nnz, find, full, issparse 等函数。

纯 numpy 实现，不依赖 scipy.sparse。
"""

import numpy as np


def nnz(matrix):
    """
    返回稀疏矩阵中非零元素的数量。

    参数:
        matrix: 稀疏矩阵对象（需有 nnz 属性或 data 属性）

    返回:
        int: 非零元素数量

    示例:
        >>> from hala.sparse.formats import CSRMatrix
        >>> A = CSRMatrix(np.array([1,2,3]), np.array([0,1,2]), np.array([0,1,2,3]), shape=(3,3))
        >>> nnz(A)
        3
    """
    if hasattr(matrix, 'nnz'):
        return matrix.nnz
    if hasattr(matrix, 'data'):
        return int(np.count_nonzero(matrix.data))
    # 对密集矩阵
    arr = np.asarray(matrix)
    return int(np.count_nonzero(arr))


def density(matrix):
    """
    计算稀疏矩阵的密度（非零元素占比）。

    密度 = nnz / (行数 * 列数)

    参数:
        matrix: 稀疏矩阵对象（需有 shape 属性）

    返回:
        float: 密度值，范围 [0, 1]

    示例:
        >>> from hala.sparse.formats import CSRMatrix
        >>> A = CSRMatrix(np.array([1,2,3]), np.array([0,1,2]), np.array([0,1,2,3]), shape=(3,3))
        >>> density(A)
        0.3333333333333333
    """
    n = nnz(matrix)
    if hasattr(matrix, 'shape'):
        total = matrix.shape[0] * matrix.shape[1]
    else:
        arr = np.asarray(matrix)
        total = arr.size
    if total == 0:
        return 0.0
    return n / total


def find(matrix):
    """
    返回稀疏矩阵中所有非零元素的行索引、列索引和值。

    对标 MATLAB 的 find 函数。

    参数:
        matrix: 稀疏矩阵对象或密集数组

    返回:
        tuple: (rows, cols, vals)
            - rows: ndarray, 非零元素的行索引
            - cols: ndarray, 非零元素的列索引
            - vals: ndarray, 非零元素的值

    示例:
        >>> import numpy as np
        >>> from hala.sparse.formats import COOMatrix
        >>> A = COOMatrix(np.array([0,1,2]), np.array([0,1,2]), np.array([10,20,30]), shape=(3,3))
        >>> rows, cols, vals = find(A)
        >>> print(vals)
        [10 20 30]
    """
    if hasattr(matrix, 'tocoo'):
        coo = matrix.tocoo()
        mask = coo.data != 0
        return coo.row[mask].copy(), coo.col[mask].copy(), coo.data[mask].copy()
    # 密集矩阵
    arr = np.asarray(matrix)
    rows, cols = np.nonzero(arr)
    vals = arr[rows, cols]
    return rows, cols, vals


def spy(matrix, markersize=1):
    """
    生成稀疏矩阵的非零元素模式可视化数据。

    不直接绘图，而是返回可用于绘图的数据字典。
    对标 MATLAB 的 spy 函数。

    参数:
        matrix: 稀疏矩阵对象或密集数组
        markersize: int, 标记大小（用于绘图时参考），默认 1

    返回:
        dict: 包含以下键:
            - 'rows': ndarray, 非零元素行索引
            - 'cols': ndarray, 非零元素列索引
            - 'shape': tuple, 矩阵形状
            - 'nnz': int, 非零元素数量
            - 'markersize': int, 标记大小

    示例:
        >>> import numpy as np
        >>> data = spy(np.eye(5))
        >>> print(data['nnz'])
        5
    """
    rows, cols, _ = find(matrix)
    if hasattr(matrix, 'shape'):
        shape = matrix.shape
    else:
        shape = np.asarray(matrix).shape
    return {
        'rows': rows,
        'cols': cols,
        'shape': shape,
        'nnz': len(rows),
        'markersize': markersize,
    }


def issparse(x):
    """
    判断对象是否为稀疏矩阵。

    参数:
        x: 任意对象

    返回:
        bool: 如果是稀疏矩阵返回 True

    示例:
        >>> from hala.sparse.formats import CSRMatrix
        >>> import numpy as np
        >>> issparse(CSRMatrix(np.array([]), np.array([]), np.array([0]), shape=(1,1)))
        True
        >>> issparse(np.array([1,2,3]))
        False
    """
    # 检查是否有稀疏矩阵的典型属性
    type_name = type(x).__name__
    sparse_types = (
        'CSRMatrix', 'CSCMatrix', 'COOMatrix', 'DIAMatrix',
        'BSRMatrix', 'DOKMatrix', 'LILMatrix', 'SparseMatrix',
    )
    if type_name in sparse_types:
        return True
    if hasattr(x, '_is_sparse') and x._is_sparse:
        return True
    return False


def issymmetric(matrix, tol=1e-10):
    """
    判断稀疏矩阵是否对称。

    参数:
        matrix: 稀疏矩阵对象或密集数组
        tol: float, 判断对称的容差，默认 1e-10

    返回:
        bool: 如果矩阵对称返回 True

    示例:
        >>> import numpy as np
        >>> issymmetric(np.array([[1,2],[2,1]]))
        True
        >>> issymmetric(np.array([[1,2],[3,1]]))
        False
    """
    if hasattr(matrix, 'toarray'):
        arr = matrix.toarray()
    else:
        arr = np.asarray(matrix, dtype=float)
    if arr.shape[0] != arr.shape[1]:
        return False
    return np.allclose(arr, arr.T, atol=tol)


def isdiag(matrix, tol=1e-10):
    """
    判断矩阵是否为对角矩阵。

    参数:
        matrix: 稀疏矩阵对象或密集数组
        tol: float, 容差，默认 1e-10

    返回:
        bool: 如果是对角矩阵返回 True

    示例:
        >>> import numpy as np
        >>> isdiag(np.diag([1,2,3]))
        True
        >>> isdiag(np.array([[1,1],[0,1]]))
        False
    """
    if hasattr(matrix, 'toarray'):
        arr = matrix.toarray()
    else:
        arr = np.asarray(matrix, dtype=float)
    if arr.ndim != 2:
        return False
    # 检查非对角线元素是否全为零
    diag_vals = np.diag(np.diag(arr))
    return np.allclose(arr, diag_vals, atol=tol)


def istriu(matrix, tol=1e-10):
    """
    判断矩阵是否为上三角矩阵。

    参数:
        matrix: 稀疏矩阵对象或密集数组
        tol: float, 容差，默认 1e-10

    返回:
        bool: 如果是上三角矩阵返回 True

    示例:
        >>> import numpy as np
        >>> istriu(np.array([[1,2],[0,1]]))
        True
    """
    if hasattr(matrix, 'toarray'):
        arr = matrix.toarray()
    else:
        arr = np.asarray(matrix, dtype=float)
    if arr.ndim != 2:
        return False
    return np.allclose(arr, np.triu(arr), atol=tol)


def istril(matrix, tol=1e-10):
    """
    判断矩阵是否为下三角矩阵。

    参数:
        matrix: 稀疏矩阵对象或密集数组
        tol: float, 容差，默认 1e-10

    返回:
        bool: 如果是下三角矩阵返回 True

    示例:
        >>> import numpy as np
        >>> istril(np.array([[1,0],[2,1]]))
        True
    """
    if hasattr(matrix, 'toarray'):
        arr = matrix.toarray()
    else:
        arr = np.asarray(matrix, dtype=float)
    if arr.ndim != 2:
        return False
    return np.allclose(arr, np.tril(arr), atol=tol)


def full(matrix):
    """
    将稀疏矩阵转换为密集 numpy 数组。

    对标 MATLAB 的 full 函数。

    参数:
        matrix: 稀疏矩阵对象

    返回:
        ndarray: 密集矩阵

    示例:
        >>> from hala.sparse.formats import CSRMatrix
        >>> import numpy as np
        >>> A = CSRMatrix(np.array([1.0]), np.array([0]), np.array([0,1,1,1]), shape=(3,3))
        >>> full(A)
        array([[1., 0., 0.],
               [0., 0., 0.],
               [0., 0., 0.]])
    """
    if hasattr(matrix, 'toarray'):
        return matrix.toarray()
    return np.asarray(matrix)


def spfun(func, matrix):
    """
    对稀疏矩阵的非零元素应用函数。

    只对非零元素执行函数，零元素保持为零。
    对标 MATLAB 的 spfun 函数。

    参数:
        func: callable, 要应用的函数，接受数组返回数组
        matrix: 稀疏矩阵对象（需有 copy 和 data 属性）

    返回:
        稀疏矩阵: 与输入同类型的新稀疏矩阵

    示例:
        >>> import numpy as np
        >>> from hala.sparse.formats import CSRMatrix
        >>> A = CSRMatrix(np.array([1.0, 4.0, 9.0]), np.array([0,1,2]), np.array([0,1,2,3]), shape=(3,3))
        >>> B = spfun(np.sqrt, A)
        >>> B.data
        array([1., 2., 3.])
    """
    if hasattr(matrix, 'copy') and hasattr(matrix, 'data'):
        result = matrix.copy()
        mask = result.data != 0
        result.data[mask] = func(result.data[mask])
        return result
    # 密集矩阵回退
    arr = np.asarray(matrix, dtype=float)
    result = np.zeros_like(arr)
    mask = arr != 0
    result[mask] = func(arr[mask])
    return result


def sparse_repr(matrix, max_entries=20):
    """
    生成稀疏矩阵的字符串表示。

    参数:
        matrix: 稀疏矩阵对象
        max_entries: int, 最多显示的非零元素数量，默认 20

    返回:
        str: 矩阵的字符串表示

    示例:
        >>> import numpy as np
        >>> from hala.sparse.formats import COOMatrix
        >>> A = COOMatrix(np.array([0,1]), np.array([0,1]), np.array([3.0,4.0]), shape=(2,2))
        >>> print(sparse_repr(A))  # doctest: +NORMALIZE_WHITESPACE
        COOMatrix, shape=(2, 2), nnz=2
          (0, 0)    3.0
          (1, 1)    4.0
    """
    rows, cols, vals = find(matrix)
    type_name = type(matrix).__name__
    if hasattr(matrix, 'shape'):
        shape = matrix.shape
    else:
        shape = np.asarray(matrix).shape
    n = len(vals)
    lines = [f"{type_name}, shape={shape}, nnz={n}"]
    show = min(n, max_entries)
    for i in range(show):
        lines.append(f"  ({rows[i]}, {cols[i]})\t{vals[i]}")
    if n > max_entries:
        lines.append(f"  ... ({n - max_entries} more entries)")
    return "\n".join(lines)


def estimate_bandwidth(matrix):
    """
    估算稀疏矩阵的带宽。

    带宽定义为 max(|i - j|)，其中 (i, j) 是非零元素的位置。

    参数:
        matrix: 稀疏矩阵对象或密集数组

    返回:
        int: 矩阵带宽

    示例:
        >>> import numpy as np
        >>> estimate_bandwidth(np.diag([1,2,3]))
        0
        >>> estimate_bandwidth(np.array([[1,0,1],[0,1,0],[1,0,1]]))
        2
    """
    rows, cols, _ = find(matrix)
    if len(rows) == 0:
        return 0
    return int(np.max(np.abs(rows - cols)))


def count_diagonals(matrix):
    """
    统计稀疏矩阵中有非零元素的对角线数量。

    参数:
        matrix: 稀疏矩阵对象或密集数组

    返回:
        int: 含非零元素的对角线数量

    示例:
        >>> import numpy as np
        >>> count_diagonals(np.eye(3))
        1
        >>> count_diagonals(np.ones((3,3)))
        5
    """
    rows, cols, _ = find(matrix)
    if len(rows) == 0:
        return 0
    diags = np.unique(cols - rows)
    return len(diags)


def sparse_equal(A, B, tol=1e-10):
    """
    判断两个稀疏矩阵是否相等（在给定容差内）。

    参数:
        A: 稀疏矩阵或密集数组
        B: 稀疏矩阵或密集数组
        tol: float, 容差，默认 1e-10

    返回:
        bool: 如果两矩阵在容差内相等返回 True

    示例:
        >>> import numpy as np
        >>> sparse_equal(np.eye(3), np.eye(3))
        True
    """
    if hasattr(A, 'toarray'):
        A_arr = A.toarray()
    else:
        A_arr = np.asarray(A, dtype=float)
    if hasattr(B, 'toarray'):
        B_arr = B.toarray()
    else:
        B_arr = np.asarray(B, dtype=float)
    if A_arr.shape != B_arr.shape:
        return False
    return np.allclose(A_arr, B_arr, atol=tol)
