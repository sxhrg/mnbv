"""
HaLa 图论 - 图度量和中心性

提供图的各种度量和中心性计算。
"""

from typing import Union, Optional, List, Dict, Set, Tuple, Any
import numpy as np
from collections import deque

from hala.graph.core import Graph
from hala.graph.algorithms import dijkstra, bfs, connected_components


# ============ 中心性度量 ============

def degree_centrality(G: Graph) -> Dict[Any, float]:
    """
    度中心性

    Args:
        G: 图

    Returns:
        节点度中心性字典
    """
    n = G.number_of_nodes()
    if n <= 1:
        return {node: 0.0 for node in G.nodes()}

    centrality = {}
    for node in G.nodes():
        centrality[node] = G.degree(node) / (n - 1)

    return centrality


def betweenness_centrality(G: Graph, normalized: bool = True) -> Dict[Any, float]:
    """
    介数中心性

    Args:
        G: 图
        normalized: 是否归一化

    Returns:
        节点介数中心性字典
    """
    betweenness = {node: 0.0 for node in G.nodes()}
    nodes = G.nodes()

    for s in nodes:
        # BFS 计算最短路径
        S = []
        P = {node: [] for node in nodes}
        sigma = {node: 0 for node in nodes}
        sigma[s] = 1
        D = {node: -1 for node in nodes}
        D[s] = 0

        Q = deque([s])
        while Q:
            v = Q.popleft()
            S.append(v)
            for w in G.neighbors(v):
                if D[w] < 0:
                    Q.append(w)
                    D[w] = D[v] + 1
                if D[w] == D[v] + 1:
                    sigma[w] += sigma[v]
                    P[w].append(v)

        # 累积
        delta = {node: 0.0 for node in nodes}
        while S:
            w = S.pop()
            for v in P[w]:
                delta[v] += (sigma[v] / sigma[w]) * (1 + delta[w])
            if w != s:
                betweenness[w] += delta[w]

    # 归一化
    if normalized:
        n = len(nodes)
        if n > 2:
            scale = 1.0 / ((n - 1) * (n - 2))
            if not G.directed:
                scale *= 2
            for node in betweenness:
                betweenness[node] *= scale

    return betweenness


def closeness_centrality(G: Graph) -> Dict[Any, float]:
    """
    接近中心性

    Args:
        G: 图

    Returns:
        节点接近中心性字典
    """
    closeness = {}
    nodes = G.nodes()
    n = len(nodes)

    for node in nodes:
        distances = bfs(G, node)
        total_dist = sum(distances.values())

        if total_dist > 0 and len(distances) > 1:
            closeness[node] = (len(distances) - 1) / total_dist
        else:
            closeness[node] = 0.0

    return closeness


def eigenvector_centrality(G: Graph, max_iter: int = 100,
                           tol: float = 1e-6) -> Dict[Any, float]:
    """
    特征向量中心性

    Args:
        G: 图
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        节点特征向量中心性字典
    """
    nodes = G.nodes()
    n = len(nodes)

    if n == 0:
        return {}

    # 初始化
    x = {node: 1.0 / n for node in nodes}

    # 幂迭代
    for _ in range(max_iter):
        x_new = {}
        for node in nodes:
            x_new[node] = sum(x[neighbor] for neighbor in G.neighbors(node))

        # 归一化
        norm = np.sqrt(sum(v ** 2 for v in x_new.values()))
        if norm == 0:
            return {node: 0.0 for node in nodes}

        for node in nodes:
            x_new[node] /= norm

        # 检查收敛
        diff = sum(abs(x_new[node] - x[node]) for node in nodes)
        x = x_new

        if diff < tol:
            break

    return x


def pagerank(G: Graph, alpha: float = 0.85, max_iter: int = 100,
             tol: float = 1e-6) -> Dict[Any, float]:
    """
    PageRank 算法

    Args:
        G: 图
        alpha: 阻尼因子
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        节点 PageRank 值字典
    """
    nodes = G.nodes()
    n = len(nodes)

    if n == 0:
        return {}

    # 初始化
    pr = {node: 1.0 / n for node in nodes}

    # 迭代
    for _ in range(max_iter):
        pr_new = {}

        for node in nodes:
            rank = (1 - alpha) / n

            for neighbor in G.nodes():
                if G.has_edge(neighbor, node):
                    out_degree = G.out_degree(neighbor) if G.directed else G.degree(neighbor)
                    if out_degree > 0:
                        rank += alpha * pr[neighbor] / out_degree

            pr_new[node] = rank

        # 检查收敛
        diff = sum(abs(pr_new[node] - pr[node]) for node in nodes)
        pr = pr_new

        if diff < tol:
            break

    return pr


def katz_centrality(G: Graph, alpha: float = 0.1, beta: float = 1.0,
                    max_iter: int = 100, tol: float = 1e-6) -> Dict[Any, float]:
    """
    Katz 中心性

    Args:
        G: 图
        alpha: 衰减因子
        beta: 初始权重
        max_iter: 最大迭代次数
        tol: 收敛容差

    Returns:
        节点 Katz 中心性字典
    """
    nodes = G.nodes()
    n = len(nodes)

    if n == 0:
        return {}

    x = {node: 0.0 for node in nodes}

    for _ in range(max_iter):
        x_new = {}
        for node in nodes:
            x_new[node] = beta + alpha * sum(x[neighbor] for neighbor in G.neighbors(node))

        # 检查收敛
        diff = sum(abs(x_new[node] - x[node]) for node in nodes)
        x = x_new

        if diff < tol:
            break

    return x


# ============ 图度量 ============

def density(G: Graph) -> float:
    """
    图密度

    Args:
        G: 图

    Returns:
        密度值 [0, 1]
    """
    n = G.number_of_nodes()
    m = G.number_of_edges()

    if n <= 1:
        return 0.0

    if G.directed:
        return m / (n * (n - 1))
    else:
        return 2 * m / (n * (n - 1))


def diameter(G: Graph) -> int:
    """
    图直径（最长最短路径）

    Args:
        G: 连通图

    Returns:
        直径
    """
    max_dist = 0

    for node in G.nodes():
        distances = bfs(G, node)
        if distances:
            max_dist = max(max_dist, max(distances.values()))

    return max_dist


def radius(G: Graph) -> int:
    """
    图半径

    Args:
        G: 连通图

    Returns:
        半径
    """
    eccentricities = []

    for node in G.nodes():
        distances = bfs(G, node)
        if distances:
            eccentricities.append(max(distances.values()))

    return min(eccentricities) if eccentricities else 0


def eccentricity(G: Graph, node: Any = None) -> Union[int, Dict[Any, int]]:
    """
    节点离心率

    Args:
        G: 图
        node: 节点（可选）

    Returns:
        离心率或离心率字典
    """
    if node is not None:
        distances = bfs(G, node)
        return max(distances.values()) if distances else 0

    return {n: eccentricity(G, n) for n in G.nodes()}


def center(G: Graph) -> List[Any]:
    """
    图中心（离心率最小的节点）

    Args:
        G: 图

    Returns:
        中心节点列表
    """
    ecc = eccentricity(G)
    min_ecc = min(ecc.values())
    return [node for node, e in ecc.items() if e == min_ecc]


def periphery(G: Graph) -> List[Any]:
    """
    图外围（离心率最大的节点）

    Args:
        G: 图

    Returns:
        外围节点列表
    """
    ecc = eccentricity(G)
    max_ecc = max(ecc.values())
    return [node for node, e in ecc.items() if e == max_ecc]


def average_shortest_path_length(G: Graph) -> float:
    """
    平均最短路径长度

    Args:
        G: 连通图

    Returns:
        平均最短路径长度
    """
    n = G.number_of_nodes()
    if n <= 1:
        return 0.0

    total = 0
    count = 0

    for node in G.nodes():
        distances = bfs(G, node)
        total += sum(distances.values())
        count += len(distances) - 1

    return total / count if count > 0 else 0.0


def clustering_coefficient(G: Graph, node: Any = None) -> Union[float, Dict[Any, float]]:
    """
    聚类系数

    Args:
        G: 图
        node: 节点（可选）

    Returns:
        聚类系数或聚类系数字典
    """
    if node is not None:
        neighbors = G.neighbors(node)
        k = len(neighbors)

        if k < 2:
            return 0.0

        # 计算邻居之间的边数
        edges = 0
        for i, u in enumerate(neighbors):
            for v in neighbors[i+1:]:
                if G.has_edge(u, v):
                    edges += 1

        return 2 * edges / (k * (k - 1))

    return {n: clustering_coefficient(G, n) for n in G.nodes()}


def average_clustering(G: Graph) -> float:
    """
    平均聚类系数

    Args:
        G: 图

    Returns:
        平均聚类系数
    """
    cc = clustering_coefficient(G)
    return sum(cc.values()) / len(cc) if cc else 0.0


def transitivity(G: Graph) -> float:
    """
    传递性（全局聚类系数）

    Args:
        G: 图

    Returns:
        传递性
    """
    triangles = 0
    triples = 0

    for node in G.nodes():
        neighbors = G.neighbors(node)
        k = len(neighbors)
        triples += k * (k - 1) // 2

        for i, u in enumerate(neighbors):
            for v in neighbors[i+1:]:
                if G.has_edge(u, v):
                    triangles += 1

    return 3 * triangles / triples if triples > 0 else 0.0


def degree_histogram(G: Graph) -> Dict[int, int]:
    """
    度分布直方图

    Args:
        G: 图

    Returns:
        度 -> 节点数 字典
    """
    hist = {}
    for node in G.nodes():
        d = G.degree(node)
        hist[d] = hist.get(d, 0) + 1
    return hist


def degree_assortativity(G: Graph) -> float:
    """
    度相关性（同配性）

    Args:
        G: 图

    Returns:
        度相关系数 [-1, 1]
    """
    edges = G.edges()
    if not edges:
        return 0.0

    x = []
    y = []

    for u, v in edges:
        x.append(G.degree(u))
        y.append(G.degree(v))

    x = np.array(x)
    y = np.array(y)

    # 皮尔逊相关系数
    if np.std(x) == 0 or np.std(y) == 0:
        return 0.0

    return np.corrcoef(x, y)[0, 1]
