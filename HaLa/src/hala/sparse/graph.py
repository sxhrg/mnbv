"""
稀疏图工具模块

提供基于稀疏矩阵的图算法，包括连通分量、最短路径、生成树等。
对标 MATLAB 的 graph/digraph 相关功能。

纯 numpy 实现，不依赖 scipy。
"""

import numpy as np
from collections import deque
import heapq


def adjacency_to_sparse(adj_matrix):
    """
    将邻接矩阵转换为稀疏矩阵。

    参数:
        adj_matrix: ndarray, 邻接矩阵

    返回:
        CSRMatrix: 稀疏邻接矩阵
    """
    from .formats import CSRMatrix
    return CSRMatrix.from_dense(np.asarray(adj_matrix, dtype=float))


def sparse_to_adjacency(A):
    """
    将稀疏矩阵转换为邻接列表。

    参数:
        A: SparseMatrix, 稀疏矩阵

    返回:
        list of list: 邻接列表
    """
    arr = A.toarray() if hasattr(A, 'toarray') else np.asarray(A, dtype=float)
    n = arr.shape[0]
    adj = []
    for i in range(n):
        neighbors = []
        for j in range(arr.shape[1]):
            if arr[i, j] != 0:
                neighbors.append((j, arr[i, j]))
        adj.append(neighbors)
    return adj


def connected_components(A):
    """
    计算无向图的连通分量。

    对标 MATLAB 的 conncomp 函数。

    参数:
        A: SparseMatrix, 邻接矩阵（视为无向图）

    返回:
        tuple: (n_components, labels)
            - n_components: int, 连通分量数
            - labels: ndarray, 每个节点的分量标签

    示例:
        >>> import numpy as np
        >>> from hala.sparse.formats import CSRMatrix
        >>> A = CSRMatrix.from_dense(np.array([
        ...     [0,1,0,0],
        ...     [1,0,0,0],
        ...     [0,0,0,1],
        ...     [0,0,1,0]
        ... ], dtype=float))
        >>> nc, labels = connected_components(A)
        >>> nc
        2
    """
    arr = A.toarray() if hasattr(A, 'toarray') else np.asarray(A, dtype=float)
    n = arr.shape[0]
    # 对称化
    sym = np.maximum(arr, arr.T)

    labels = -np.ones(n, dtype=np.int64)
    component = 0

    for start in range(n):
        if labels[start] >= 0:
            continue
        # BFS
        queue = deque([start])
        labels[start] = component
        while queue:
            node = queue.popleft()
            for nb in range(n):
                if sym[node, nb] != 0 and labels[nb] < 0:
                    labels[nb] = component
                    queue.append(nb)
        component += 1

    return component, labels


def bfs(A, source):
    """
    广度优先搜索。

    参数:
        A: SparseMatrix, 邻接矩阵
        source: int, 起始节点

    返回:
        tuple: (distances, predecessors)
            - distances: ndarray, 从源到各节点的距离（跳数），不可达为 -1
            - predecessors: ndarray, 前驱节点，源节点和不可达节点为 -1

    示例:
        >>> import numpy as np
        >>> from hala.sparse.formats import CSRMatrix
        >>> A = CSRMatrix.from_dense(np.array([
        ...     [0,1,0],
        ...     [0,0,1],
        ...     [0,0,0]
        ... ], dtype=float))
        >>> dist, pred = bfs(A, 0)
        >>> dist
        array([0, 1, 2])
    """
    arr = A.toarray() if hasattr(A, 'toarray') else np.asarray(A, dtype=float)
    n = arr.shape[0]
    distances = -np.ones(n, dtype=np.int64)
    predecessors = -np.ones(n, dtype=np.int64)
    distances[source] = 0

    queue = deque([source])
    while queue:
        node = queue.popleft()
        for nb in range(n):
            if arr[node, nb] != 0 and distances[nb] < 0:
                distances[nb] = distances[node] + 1
                predecessors[nb] = node
                queue.append(nb)

    return distances, predecessors


def dijkstra(A, source):
    """
    Dijkstra 最短路径算法。

    参数:
        A: SparseMatrix, 加权邻接矩阵（权重必须非负）
        source: int, 起始节点

    返回:
        tuple: (distances, predecessors)
            - distances: ndarray, 最短距离，不可达为 inf
            - predecessors: ndarray, 前驱节点

    示例:
        >>> import numpy as np
        >>> from hala.sparse.formats import CSRMatrix
        >>> A = CSRMatrix.from_dense(np.array([
        ...     [0,1,4],
        ...     [0,0,2],
        ...     [0,0,0]
        ... ], dtype=float))
        >>> dist, pred = dijkstra(A, 0)
        >>> dist
        array([0., 1., 3.])
    """
    arr = A.toarray() if hasattr(A, 'toarray') else np.asarray(A, dtype=float)
    n = arr.shape[0]
    distances = np.full(n, np.inf)
    predecessors = -np.ones(n, dtype=np.int64)
    distances[source] = 0.0

    # 优先队列: (距离, 节点)
    pq = [(0.0, source)]
    visited = np.zeros(n, dtype=bool)

    while pq:
        d, u = heapq.heappop(pq)
        if visited[u]:
            continue
        visited[u] = True

        for v in range(n):
            if arr[u, v] != 0 and not visited[v]:
                new_dist = d + arr[u, v]
                if new_dist < distances[v]:
                    distances[v] = new_dist
                    predecessors[v] = u
                    heapq.heappush(pq, (new_dist, v))

    return distances, predecessors


def bellman_ford(A, source):
    """
    Bellman-Ford 最短路径算法。

    支持负权边，可检测负权环。

    参数:
        A: SparseMatrix, 加权邻接矩阵
        source: int, 起始节点

    返回:
        tuple: (distances, predecessors, has_negative_cycle)
            - distances: ndarray, 最短距离
            - predecessors: ndarray, 前驱节点
            - has_negative_cycle: bool, 是否存在负权环
    """
    arr = A.toarray() if hasattr(A, 'toarray') else np.asarray(A, dtype=float)
    n = arr.shape[0]
    distances = np.full(n, np.inf)
    predecessors = -np.ones(n, dtype=np.int64)
    distances[source] = 0.0

    # 收集所有边
    edges = []
    for i in range(n):
        for j in range(n):
            if arr[i, j] != 0:
                edges.append((i, j, arr[i, j]))

    # 松弛 n-1 次
    for _ in range(n - 1):
        updated = False
        for u, v, w in edges:
            if distances[u] + w < distances[v]:
                distances[v] = distances[u] + w
                predecessors[v] = u
                updated = True
        if not updated:
            break

    # 检测负权环
    has_negative_cycle = False
    for u, v, w in edges:
        if distances[u] + w < distances[v]:
            has_negative_cycle = True
            break

    return distances, predecessors, has_negative_cycle


def minimum_spanning_tree(A):
    """
    最小生成树 (Kruskal 算法)。

    参数:
        A: SparseMatrix, 加权邻接矩阵（无向图）

    返回:
        CSRMatrix: 最小生成树的邻接矩阵

    示例:
        >>> import numpy as np
        >>> from hala.sparse.formats import CSRMatrix
        >>> A = CSRMatrix.from_dense(np.array([
        ...     [0,1,4],
        ...     [1,0,2],
        ...     [4,2,0]
        ... ], dtype=float))
        >>> mst = minimum_spanning_tree(A)
        >>> mst.nnz
        4
    """
    arr = A.toarray() if hasattr(A, 'toarray') else np.asarray(A, dtype=float)
    n = arr.shape[0]

    # 收集边（无向图只取上三角）
    edges = []
    for i in range(n):
        for j in range(i + 1, n):
            w = arr[i, j] if arr[i, j] != 0 else arr[j, i]
            if w != 0:
                edges.append((w, i, j))
    edges.sort()

    # Union-Find
    parent = list(range(n))
    rank_uf = [0] * n

    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    def union(x, y):
        rx, ry = find(x), find(y)
        if rx == ry:
            return False
        if rank_uf[rx] < rank_uf[ry]:
            rx, ry = ry, rx
        parent[ry] = rx
        if rank_uf[rx] == rank_uf[ry]:
            rank_uf[rx] += 1
        return True

    mst = np.zeros((n, n), dtype=float)
    for w, u, v in edges:
        if union(u, v):
            mst[u, v] = w
            mst[v, u] = w

    from .formats import CSRMatrix
    return CSRMatrix.from_dense(mst)


def pagerank(A, damping=0.85, tol=1e-8, maxiter=100):
    """
    PageRank 算法。

    参数:
        A: SparseMatrix, 邻接矩阵
        damping: float, 阻尼因子，默认 0.85
        tol: float, 收敛容差
        maxiter: int, 最大迭代次数

    返回:
        ndarray: PageRank 值

    示例:
        >>> import numpy as np
        >>> from hala.sparse.formats import CSRMatrix
        >>> A = CSRMatrix.from_dense(np.array([
        ...     [0,1,1],
        ...     [1,0,0],
        ...     [0,1,0]
        ... ], dtype=float))
        >>> pr = pagerank(A)
        >>> np.allclose(pr.sum(), 1.0)
        True
    """
    arr = A.toarray() if hasattr(A, 'toarray') else np.asarray(A, dtype=float)
    n = arr.shape[0]

    # 构建转移矩阵
    out_degree = arr.sum(axis=1)
    out_degree[out_degree == 0] = 1  # 避免除零
    M = arr / out_degree[:, np.newaxis]

    pr = np.ones(n) / n
    for _ in range(maxiter):
        pr_new = (1 - damping) / n + damping * M.T @ pr
        if np.linalg.norm(pr_new - pr, 1) < tol:
            return pr_new
        pr = pr_new

    return pr


def graph_laplacian(A, normalized=False):
    """
    计算图的拉普拉斯矩阵。

    参数:
        A: SparseMatrix, 邻接矩阵
        normalized: bool, 是否计算归一化拉普拉斯

    返回:
        CSRMatrix: 拉普拉斯矩阵

    示例:
        >>> import numpy as np
        >>> from hala.sparse.formats import CSRMatrix
        >>> A = CSRMatrix.from_dense(np.array([
        ...     [0,1,1],
        ...     [1,0,1],
        ...     [1,1,0]
        ... ], dtype=float))
        >>> L = graph_laplacian(A)
        >>> L.toarray()
        array([[ 2., -1., -1.],
               [-1.,  2., -1.],
               [-1., -1.,  2.]])
    """
    arr = A.toarray() if hasattr(A, 'toarray') else np.asarray(A, dtype=float)
    n = arr.shape[0]
    degree = arr.sum(axis=1)

    if normalized:
        # L_norm = I - D^{-1/2} A D^{-1/2}
        d_inv_sqrt = np.zeros(n)
        mask = degree > 0
        d_inv_sqrt[mask] = 1.0 / np.sqrt(degree[mask])
        D_inv_sqrt = np.diag(d_inv_sqrt)
        L = np.eye(n) - D_inv_sqrt @ arr @ D_inv_sqrt
    else:
        L = np.diag(degree) - arr

    from .formats import CSRMatrix
    return CSRMatrix.from_dense(L)
