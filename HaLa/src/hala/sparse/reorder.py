"""
稀疏矩阵重排序模块

提供稀疏矩阵的行列重排序算法，用于减少带宽、改善填充等。
对标 MATLAB 的 symrcm, symamd, colamd 等函数。

纯 numpy 实现，不依赖 scipy。
"""

import numpy as np
from collections import deque


def symrcm(A):
    """
    对称逆 Cuthill-McKee 排序。

    用于减少对称稀疏矩阵的带宽。对标 MATLAB 的 symrcm 函数。

    参数:
        A: SparseMatrix, 对称稀疏矩阵

    返回:
        ndarray: 排列向量（整数数组）

    示例:
        >>> import numpy as np
        >>> from hala.sparse.formats import CSRMatrix
        >>> A = CSRMatrix.from_dense(np.array([
        ...     [1,0,0,1],
        ...     [0,1,1,0],
        ...     [0,1,1,1],
        ...     [1,0,1,1]
        ... ], dtype=float))
        >>> perm = symrcm(A)
        >>> len(perm) == 4
        True
    """
    arr = A.toarray() if hasattr(A, 'toarray') else np.asarray(A, dtype=float)
    n = arr.shape[0]
    if n == 0:
        return np.array([], dtype=np.int64)

    # 构建邻接表
    adj = [[] for _ in range(n)]
    for i in range(n):
        for j in range(n):
            if i != j and arr[i, j] != 0:
                adj[i].append(j)

    # 计算度数
    degree = np.array([len(adj[i]) for i in range(n)])

    # 找起始节点（度数最小的未访问节点）
    visited = np.zeros(n, dtype=bool)
    result = []

    while len(result) < n:
        # 找未访问的最小度数节点
        unvisited = np.where(~visited)[0]
        if len(unvisited) == 0:
            break
        start = unvisited[np.argmin(degree[unvisited])]

        # BFS (Cuthill-McKee)
        queue = deque([start])
        visited[start] = True
        cm_order = []

        while queue:
            node = queue.popleft()
            cm_order.append(node)
            # 按度数排序邻居
            neighbors = [nb for nb in adj[node] if not visited[nb]]
            neighbors.sort(key=lambda x: degree[x])
            for nb in neighbors:
                if not visited[nb]:
                    visited[nb] = True
                    queue.append(nb)

        result.extend(cm_order)

    # 逆序 (Reverse Cuthill-McKee)
    return np.array(result[::-1], dtype=np.int64)


def symamd(A):
    """
    对称近似最小度排序。

    用于减少 Cholesky 分解的填充。对标 MATLAB 的 symamd 函数。
    简化实现：使用最小度数贪心算法。

    参数:
        A: SparseMatrix, 对称稀疏矩阵

    返回:
        ndarray: 排列向量

    示例:
        >>> import numpy as np
        >>> from hala.sparse.formats import CSRMatrix
        >>> A = CSRMatrix.from_dense(np.eye(4))
        >>> perm = symamd(A)
        >>> sorted(perm) == [0, 1, 2, 3]
        True
    """
    arr = A.toarray() if hasattr(A, 'toarray') else np.asarray(A, dtype=float)
    n = arr.shape[0]
    if n == 0:
        return np.array([], dtype=np.int64)

    # 构建邻接表
    adj = [set() for _ in range(n)]
    for i in range(n):
        for j in range(n):
            if i != j and arr[i, j] != 0:
                adj[i].add(j)

    eliminated = np.zeros(n, dtype=bool)
    perm = []

    for _ in range(n):
        # 找最小度数的未消除节点
        min_deg = n + 1
        min_node = -1
        for i in range(n):
            if not eliminated[i]:
                deg = sum(1 for nb in adj[i] if not eliminated[nb])
                if deg < min_deg:
                    min_deg = deg
                    min_node = i
        if min_node == -1:
            break

        perm.append(min_node)
        eliminated[min_node] = True

        # 更新邻接关系（添加填充边）
        active_neighbors = [nb for nb in adj[min_node] if not eliminated[nb]]
        for i in range(len(active_neighbors)):
            for j in range(i + 1, len(active_neighbors)):
                adj[active_neighbors[i]].add(active_neighbors[j])
                adj[active_neighbors[j]].add(active_neighbors[i])

    return np.array(perm, dtype=np.int64)


def colamd(A):
    """
    列近似最小度排序。

    用于非对称矩阵的 LU 分解。对标 MATLAB 的 colamd 函数。
    简化实现：对 A^T @ A 的结构使用最小度排序。

    参数:
        A: SparseMatrix, 输入矩阵

    返回:
        ndarray: 列排列向量
    """
    arr = A.toarray() if hasattr(A, 'toarray') else np.asarray(A, dtype=float)
    # 计算 A^T @ A 的结构
    AtA = (arr.T @ arr != 0).astype(float)
    np.fill_diagonal(AtA, 1.0)
    from .formats import CSRMatrix
    return symamd(CSRMatrix.from_dense(AtA))


def permute_matrix(A, perm, symmetric=True):
    """
    按排列向量重排稀疏矩阵。

    参数:
        A: SparseMatrix, 输入矩阵
        perm: ndarray, 排列向量
        symmetric: bool, 是否同时重排行和列

    返回:
        CSRMatrix: 重排后的矩阵

    示例:
        >>> import numpy as np
        >>> from hala.sparse.formats import CSRMatrix
        >>> A = CSRMatrix.from_dense(np.array([[1,2],[3,4]], dtype=float))
        >>> perm = np.array([1, 0])
        >>> B = permute_matrix(A, perm)
        >>> B.toarray()
        array([[4., 3.],
               [2., 1.]])
    """
    arr = A.toarray() if hasattr(A, 'toarray') else np.asarray(A, dtype=float)
    perm = np.asarray(perm, dtype=np.int64)
    if symmetric:
        result = arr[np.ix_(perm, perm)]
    else:
        result = arr[perm, :]
    from .formats import CSRMatrix
    return CSRMatrix.from_dense(result)


def bandwidth_after_reorder(A, perm):
    """
    计算重排后矩阵的带宽。

    参数:
        A: SparseMatrix, 输入矩阵
        perm: ndarray, 排列向量

    返回:
        int: 重排后的带宽
    """
    from .utils import estimate_bandwidth
    B = permute_matrix(A, perm)
    return estimate_bandwidth(B)
