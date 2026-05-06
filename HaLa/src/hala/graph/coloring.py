"""
HaLa 图论 - 图着色、社区检测与团问题

提供:
- greedy_coloring_dsatur: DSatur 贪心着色
- welsh_powell_coloring: Welsh-Powell 着色
- louvain_communities: Louvain 社区检测
- bron_kerbosch: 最大团 (Bron-Kerbosch)
- graph_isomorphism: 图同构检测 (VF2 简化)
- modularity_matrix / compute_modularity: 模块度计算
- k_coloring: k-着色可行性检测 (回溯)
- chromatic_polynomial_bound: 色多项式上界
"""

from typing import Any, Dict, List, Optional, Set, Tuple
import numpy as np
from collections import defaultdict


# ===================================================================
# 辅助: 从 Graph 对象提取邻接表
# ===================================================================

def _adj_dict(G) -> Dict[Any, Set[Any]]:
    """从 Graph 对象提取邻接集合字典."""
    adj = defaultdict(set)
    if hasattr(G, '_adj'):
        for u in G._adj:
            for v in G._adj[u]:
                adj[u].add(v)
                if not getattr(G, 'directed', False):
                    adj[v].add(u)
    elif hasattr(G, 'adjacency_matrix'):
        A = G.adjacency_matrix
        n = A.shape[0]
        for i in range(n):
            for j in range(n):
                if A[i, j] != 0:
                    adj[i].add(j)
    return dict(adj)


def _nodes(G) -> List[Any]:
    """获取节点列表."""
    if hasattr(G, 'nodes') and callable(G.nodes):
        return list(G.nodes())
    elif hasattr(G, '_adj'):
        return list(G._adj.keys())
    return []


def _adj_matrix(G) -> np.ndarray:
    """获取邻接矩阵."""
    if hasattr(G, 'adjacency_matrix'):
        return np.asarray(G.adjacency_matrix, dtype=float)
    nodes = _nodes(G)
    n = len(nodes)
    idx = {v: i for i, v in enumerate(nodes)}
    A = np.zeros((n, n))
    adj = _adj_dict(G)
    for u in adj:
        for v in adj[u]:
            if u in idx and v in idx:
                A[idx[u], idx[v]] = 1.0
    return A


# ===================================================================
# DSatur 贪心着色
# ===================================================================

def greedy_coloring_dsatur(G) -> Dict[Any, int]:
    """
    DSatur (Degree of Saturation) 贪心图着色算法.

    每一步选择饱和度最高的未着色节点 (饱和度 = 已着色邻居使用的
    不同颜色数), 平局时选度数最大的节点.

    Parameters
    ----------
    G : Graph
        无向图对象.

    Returns
    -------
    coloring : dict
        节点 -> 颜色 (int, 从 0 开始) 的映射.

    Examples
    --------
    >>> G = Graph()
    >>> G.add_edges_from([(0,1),(1,2),(2,0)])
    >>> c = greedy_coloring_dsatur(G)
    >>> len(set(c.values()))  # 色数
    3
    """
    adj = _adj_dict(G)
    nodes = _nodes(G)
    if not nodes:
        return {}

    color = {}
    saturation = {v: 0 for v in nodes}
    degree = {v: len(adj.get(v, set())) for v in nodes}
    uncolored = set(nodes)

    while uncolored:
        # 选择饱和度最高的节点, 平局选度数最大
        v = max(uncolored, key=lambda x: (saturation[x], degree[x]))
        # 找最小可用颜色
        neighbor_colors = set()
        for u in adj.get(v, set()):
            if u in color:
                neighbor_colors.add(color[u])
        c = 0
        while c in neighbor_colors:
            c += 1
        color[v] = c
        uncolored.remove(v)
        # 更新邻居饱和度
        for u in adj.get(v, set()):
            if u in uncolored:
                used = set()
                for w in adj.get(u, set()):
                    if w in color:
                        used.add(color[w])
                saturation[u] = len(used)

    return color


# ===================================================================
# Welsh-Powell 着色
# ===================================================================

def welsh_powell_coloring(G) -> Dict[Any, int]:
    """
    Welsh-Powell 图着色算法.

    按度数降序排列节点, 依次尝试用最小可用颜色着色.

    Parameters
    ----------
    G : Graph
        无向图对象.

    Returns
    -------
    coloring : dict
        节点 -> 颜色 (int, 从 0 开始) 的映射.
    """
    adj = _adj_dict(G)
    nodes = _nodes(G)
    if not nodes:
        return {}

    # 按度数降序排列
    sorted_nodes = sorted(nodes, key=lambda v: len(adj.get(v, set())),
                          reverse=True)
    color = {}
    for v in sorted_nodes:
        neighbor_colors = set()
        for u in adj.get(v, set()):
            if u in color:
                neighbor_colors.add(color[u])
        c = 0
        while c in neighbor_colors:
            c += 1
        color[v] = c
    return color


# ===================================================================
# 贪心着色 (多种策略)
# ===================================================================

def greedy_coloring_strategy(G, strategy: str = "largest_first") -> Dict[Any, int]:
    """
    通用贪心着色, 支持多种节点排序策略.

    Parameters
    ----------
    G : Graph
        无向图对象.
    strategy : str
        排序策略:
        - 'largest_first': 度数降序 (Welsh-Powell)
        - 'smallest_last': 最小度数优先删除 (反序着色)
        - 'random': 随机顺序
        - 'dsatur': DSatur 策略

    Returns
    -------
    coloring : dict
    """
    if strategy == 'dsatur':
        return greedy_coloring_dsatur(G)
    if strategy == 'largest_first':
        return welsh_powell_coloring(G)

    adj = _adj_dict(G)
    nodes = _nodes(G)
    if not nodes:
        return {}

    if strategy == 'smallest_last':
        # 反复移除最小度数节点, 反序着色
        remaining = set(nodes)
        order = []
        deg = {v: len(adj.get(v, set())) for v in nodes}
        while remaining:
            v = min(remaining, key=lambda x: deg[x])
            order.append(v)
            remaining.remove(v)
            for u in adj.get(v, set()):
                if u in remaining:
                    deg[u] = max(0, deg[u] - 1)
        order.reverse()
    elif strategy == 'random':
        order = list(nodes)
        np.random.shuffle(order)
    else:
        order = list(nodes)

    color = {}
    for v in order:
        neighbor_colors = set()
        for u in adj.get(v, set()):
            if u in color:
                neighbor_colors.add(color[u])
        c = 0
        while c in neighbor_colors:
            c += 1
        color[v] = c
    return color


# ===================================================================
# k-着色 (回溯法)
# ===================================================================

def k_coloring(G, k: int) -> Optional[Dict[Any, int]]:
    """
    判断图是否可以用 k 种颜色着色 (回溯法).

    Parameters
    ----------
    G : Graph
        无向图对象.
    k : int
        颜色数.

    Returns
    -------
    coloring : dict or None
        若可行返回着色方案, 否则返回 None.
    """
    adj = _adj_dict(G)
    nodes = _nodes(G)
    if not nodes:
        return {}

    n = len(nodes)
    color = {}

    def is_safe(v, c):
        for u in adj.get(v, set()):
            if u in color and color[u] == c:
                return False
        return True

    def backtrack(idx):
        if idx == n:
            return True
        v = nodes[idx]
        for c in range(k):
            if is_safe(v, c):
                color[v] = c
                if backtrack(idx + 1):
                    return True
                del color[v]
        return False

    if backtrack(0):
        return dict(color)
    return None


# ===================================================================
# 色多项式上界
# ===================================================================

def chromatic_polynomial_bound(G) -> int:
    """
    色数上界估计.

    使用贪心着色 (DSatur) 给出色数上界.

    Parameters
    ----------
    G : Graph

    Returns
    -------
    upper_bound : int
    """
    coloring = greedy_coloring_dsatur(G)
    if not coloring:
        return 0
    return max(coloring.values()) + 1


# ===================================================================
# Louvain 社区检测
# ===================================================================

def _compute_modularity(adj, communities, m):
    """计算模块度 Q."""
    if m == 0:
        return 0.0
    Q = 0.0
    degree = {}
    for v in adj:
        degree[v] = sum(adj[v].values()) if isinstance(adj[v], dict) else len(adj[v])

    comm_map = {}
    for i, comm in enumerate(communities):
        for v in comm:
            comm_map[v] = i

    for u in adj:
        for v in adj[u]:
            if comm_map.get(u) == comm_map.get(v):
                w = adj[u][v] if isinstance(adj[u], dict) and isinstance(adj[u][v], (int, float)) else 1.0
                if isinstance(w, dict):
                    w = w.get('weight', 1.0)
                Q += w - degree[u] * degree[v] / (2.0 * m)
    return Q / (2.0 * m)


def _get_weighted_adj(G) -> Tuple[Dict, float]:
    """获取加权邻接表和总边权."""
    adj = defaultdict(dict)
    m = 0.0
    if hasattr(G, '_adj'):
        for u in G._adj:
            for v in G._adj[u]:
                w = G._adj[u][v].get('weight', 1.0) if isinstance(G._adj[u][v], dict) else 1.0
                adj[u][v] = w
                if not getattr(G, 'directed', False):
                    adj[v][u] = w
                m += w
        if not getattr(G, 'directed', False):
            m /= 2.0
    return dict(adj), m


def louvain_communities(G, resolution: float = 1.0) -> List[Set[Any]]:
    """
    Louvain 社区检测算法.

    通过最大化模块度来发现社区结构. 算法分两阶段迭代:
    1. 局部移动: 将节点移到使模块度增益最大的邻居社区
    2. 聚合: 将社区缩为超节点, 重复

    Parameters
    ----------
    G : Graph
        无向图对象.
    resolution : float
        分辨率参数, >1 产生更多社区, <1 产生更少社区.

    Returns
    -------
    communities : list of sets
        社区列表, 每个社区是节点集合.

    Examples
    --------
    >>> G = Graph()
    >>> for i in range(4): G.add_edge(i, (i+1)%4)
    >>> comms = louvain_communities(G)
    """
    adj, m = _get_weighted_adj(G)
    if m == 0:
        return [set(_nodes(G))]

    nodes = list(adj.keys())
    # 初始: 每个节点一个社区
    node2comm = {v: i for i, v in enumerate(nodes)}
    comm_nodes = {i: {v} for i, v in enumerate(nodes)}

    # 度数
    degree = {}
    for v in nodes:
        degree[v] = sum(adj[v].values())

    # 社区内部边权和, 社区总度数
    sigma_in = defaultdict(float)
    sigma_tot = defaultdict(float)
    for v in nodes:
        sigma_tot[node2comm[v]] = degree[v]

    improved = True
    while improved:
        improved = False
        for v in nodes:
            best_comm = node2comm[v]
            best_gain = 0.0
            old_comm = node2comm[v]

            # 从当前社区移除 v
            ki = degree[v]
            # v 与当前社区的连接权重
            ki_in_old = 0.0
            for u in adj[v]:
                if node2comm[u] == old_comm and u != v:
                    ki_in_old += adj[v][u]

            sigma_tot[old_comm] -= ki
            sigma_in[old_comm] -= 2.0 * ki_in_old

            # 尝试移到邻居社区
            neighbor_comms = set()
            for u in adj[v]:
                neighbor_comms.add(node2comm[u])

            for c in neighbor_comms:
                ki_in_c = 0.0
                for u in adj[v]:
                    if node2comm[u] == c:
                        ki_in_c += adj[v][u]

                delta_q = (ki_in_c / m
                           - resolution * sigma_tot[c] * ki / (2.0 * m * m))
                delta_q -= (-ki_in_old / m
                            + resolution * sigma_tot[old_comm] * ki / (2.0 * m * m))

                if delta_q > best_gain:
                    best_gain = delta_q
                    best_comm = c

            # 移动到最佳社区
            node2comm[v] = best_comm
            sigma_tot[best_comm] += ki
            ki_in_new = 0.0
            for u in adj[v]:
                if node2comm[u] == best_comm and u != v:
                    ki_in_new += adj[v][u]
            sigma_in[best_comm] += 2.0 * ki_in_new

            if best_comm != old_comm:
                improved = True
                if old_comm in comm_nodes:
                    comm_nodes[old_comm].discard(v)
                    if not comm_nodes[old_comm]:
                        del comm_nodes[old_comm]
                if best_comm not in comm_nodes:
                    comm_nodes[best_comm] = set()
                comm_nodes[best_comm].add(v)

    # 收集社区
    result_comms = defaultdict(set)
    for v, c in node2comm.items():
        result_comms[c].add(v)
    return list(result_comms.values())


# ===================================================================
# 模块度计算
# ===================================================================

def modularity_matrix(G) -> np.ndarray:
    """
    计算模块度矩阵 B = A - k*k^T / (2m).

    Parameters
    ----------
    G : Graph

    Returns
    -------
    B : ndarray, shape (n, n)
    """
    A = _adj_matrix(G)
    k = A.sum(axis=1)
    m = k.sum() / 2.0
    if m == 0:
        return np.zeros_like(A)
    B = A - np.outer(k, k) / (2.0 * m)
    return B


def compute_modularity(G, communities: List[Set[Any]]) -> float:
    """
    计算给定社区划分的模块度 Q.

    Q = (1/2m) * sum_{ij} [A_{ij} - k_i*k_j/(2m)] * delta(c_i, c_j)

    Parameters
    ----------
    G : Graph
    communities : list of sets

    Returns
    -------
    Q : float
        模块度值, 范围 [-0.5, 1).
    """
    A = _adj_matrix(G)
    nodes = _nodes(G)
    n = len(nodes)
    idx = {v: i for i, v in enumerate(nodes)}
    k = A.sum(axis=1)
    m = k.sum() / 2.0
    if m == 0:
        return 0.0

    Q = 0.0
    for comm in communities:
        for u in comm:
            for v in comm:
                i, j = idx.get(u), idx.get(v)
                if i is not None and j is not None:
                    Q += A[i, j] - k[i] * k[j] / (2.0 * m)
    return Q / (2.0 * m)


# ===================================================================
# Bron-Kerbosch 最大团
# ===================================================================

def bron_kerbosch_all(G) -> List[Set[Any]]:
    """
    Bron-Kerbosch 算法 (带 pivot) 枚举所有极大团.

    Parameters
    ----------
    G : Graph

    Returns
    -------
    cliques : list of sets
        所有极大团.
    """
    adj = _adj_dict(G)
    nodes = set(_nodes(G))
    cliques = []

    def _bk(R, P, X):
        if not P and not X:
            cliques.append(set(R))
            return
        # 选 pivot: P ∪ X 中邻居最多的
        union = P | X
        pivot = max(union, key=lambda v: len(adj.get(v, set()) & P))
        for v in list(P - adj.get(pivot, set())):
            neighbors = adj.get(v, set())
            _bk(R | {v}, P & neighbors, X & neighbors)
            P.remove(v)
            X.add(v)

    _bk(set(), nodes, set())
    return cliques


def maximum_clique(G) -> Set[Any]:
    """
    找最大团 (节点数最多的团).

    Parameters
    ----------
    G : Graph

    Returns
    -------
    clique : set
        最大团的节点集合.
    """
    cliques = bron_kerbosch_all(G)
    if not cliques:
        return set()
    return max(cliques, key=len)


def clique_number(G) -> int:
    """
    图的团数 (最大团的大小).

    Parameters
    ----------
    G : Graph

    Returns
    -------
    omega : int
    """
    mc = maximum_clique(G)
    return len(mc)


# ===================================================================
# 图同构 (简化 VF2)
# ===================================================================

def _degree_sequence(adj, nodes):
    """计算度序列."""
    return sorted([len(adj.get(v, set())) for v in nodes])


def graph_isomorphism(G1, G2) -> Optional[Dict[Any, Any]]:
    """
    图同构检测 (简化 VF2 算法).

    判断两个图是否同构, 若同构返回节点映射.

    Parameters
    ----------
    G1, G2 : Graph

    Returns
    -------
    mapping : dict or None
        G1 节点 -> G2 节点的映射, 若不同构返回 None.
    """
    adj1 = _adj_dict(G1)
    adj2 = _adj_dict(G2)
    nodes1 = _nodes(G1)
    nodes2 = _nodes(G2)

    if len(nodes1) != len(nodes2):
        return None

    # 快速检查: 度序列
    if _degree_sequence(adj1, nodes1) != _degree_sequence(adj2, nodes2):
        return None

    n = len(nodes1)
    if n == 0:
        return {}

    # 按度数分组
    deg1 = {v: len(adj1.get(v, set())) for v in nodes1}
    deg2 = {v: len(adj2.get(v, set())) for v in nodes2}

    # 排序节点 (度数降序, 减少搜索空间)
    sorted1 = sorted(nodes1, key=lambda v: deg1[v], reverse=True)
    sorted2_by_deg = defaultdict(list)
    for v in nodes2:
        sorted2_by_deg[deg2[v]].append(v)

    mapping = {}
    reverse_mapping = {}

    def is_consistent(u1, u2):
        """检查将 u1 映射到 u2 是否一致."""
        for v1 in adj1.get(u1, set()):
            if v1 in mapping:
                v2 = mapping[v1]
                if v2 not in adj2.get(u2, set()):
                    return False
        for v2 in adj2.get(u2, set()):
            if v2 in reverse_mapping:
                v1 = reverse_mapping[v2]
                if v1 not in adj1.get(u1, set()):
                    return False
        return True

    def backtrack(idx):
        if idx == n:
            return True
        u1 = sorted1[idx]
        candidates = sorted2_by_deg.get(deg1[u1], [])
        for u2 in candidates:
            if u2 not in reverse_mapping and is_consistent(u1, u2):
                mapping[u1] = u2
                reverse_mapping[u2] = u1
                if backtrack(idx + 1):
                    return True
                del mapping[u1]
                del reverse_mapping[u2]
        return False

    if backtrack(0):
        return dict(mapping)
    return None


def is_isomorphic(G1, G2) -> bool:
    """
    判断两个图是否同构.

    Parameters
    ----------
    G1, G2 : Graph

    Returns
    -------
    result : bool
    """
    return graph_isomorphism(G1, G2) is not None


# ===================================================================
# 独立集
# ===================================================================

def maximum_independent_set(G) -> Set[Any]:
    """
    贪心最大独立集.

    Parameters
    ----------
    G : Graph

    Returns
    -------
    independent_set : set
    """
    adj = _adj_dict(G)
    nodes = _nodes(G)
    # 按度数升序
    sorted_nodes = sorted(nodes, key=lambda v: len(adj.get(v, set())))
    independent = set()
    excluded = set()
    for v in sorted_nodes:
        if v not in excluded:
            independent.add(v)
            excluded.update(adj.get(v, set()))
    return independent


# ===================================================================
# 顶点覆盖
# ===================================================================

def minimum_vertex_cover(G) -> Set[Any]:
    """
    贪心最小顶点覆盖 (2-近似).

    Parameters
    ----------
    G : Graph

    Returns
    -------
    cover : set
    """
    adj = _adj_dict(G)
    nodes = _nodes(G)
    cover = set()
    covered_edges = set()

    edges = []
    for u in adj:
        for v in adj[u]:
            if (min(u, v), max(u, v)) not in covered_edges:
                edges.append((u, v))
                covered_edges.add((min(u, v), max(u, v)))

    covered_edges.clear()
    for u, v in edges:
        key = (min(u, v), max(u, v))
        if key not in covered_edges:
            cover.add(u)
            cover.add(v)
            for w in adj.get(u, set()):
                covered_edges.add((min(u, w), max(u, w)))
            for w in adj.get(v, set()):
                covered_edges.add((min(v, w), max(v, w)))
    return cover


# ===================================================================
# 边着色 (Vizing 定理)
# ===================================================================

def edge_coloring(G) -> Dict[Tuple[Any, Any], int]:
    """
    贪心边着色.

    根据 Vizing 定理, 简单图的边色数为 Delta 或 Delta+1.

    Parameters
    ----------
    G : Graph

    Returns
    -------
    coloring : dict
        (u, v) -> 颜色 的映射.
    """
    adj = _adj_dict(G)
    nodes = _nodes(G)

    edges = []
    seen = set()
    for u in adj:
        for v in adj[u]:
            key = (min(u, v), max(u, v))
            if key not in seen:
                edges.append(key)
                seen.add(key)

    # 节点已使用的颜色
    node_colors = defaultdict(set)
    edge_color = {}

    for u, v in edges:
        used = node_colors[u] | node_colors[v]
        c = 0
        while c in used:
            c += 1
        edge_color[(u, v)] = c
        node_colors[u].add(c)
        node_colors[v].add(c)

    return edge_color


# ===================================================================
# 图着色验证
# ===================================================================

def is_valid_coloring(G, coloring: Dict[Any, int]) -> bool:
    """
    验证着色方案是否合法 (相邻节点颜色不同).

    Parameters
    ----------
    G : Graph
    coloring : dict

    Returns
    -------
    valid : bool
    """
    adj = _adj_dict(G)
    for u in adj:
        for v in adj[u]:
            if u in coloring and v in coloring:
                if coloring[u] == coloring[v]:
                    return False
    return True


def chromatic_number_bounds(G) -> Tuple[int, int]:
    """
    色数的上下界.

    下界: max(clique_number, ceil(n / independence_number))
    上界: greedy coloring 使用的颜色数

    Parameters
    ----------
    G : Graph

    Returns
    -------
    lower, upper : int, int
    """
    nodes = _nodes(G)
    n = len(nodes)
    if n == 0:
        return (0, 0)

    # 上界
    coloring = greedy_coloring_dsatur(G)
    upper = max(coloring.values()) + 1 if coloring else 1

    # 下界: 团数
    omega = clique_number(G)
    indep = maximum_independent_set(G)
    alpha = len(indep) if indep else 1
    lower = max(omega, int(np.ceil(n / alpha)))

    return (lower, upper)


# ===================================================================
# 导出
# ===================================================================

__all__ = [
    "greedy_coloring_dsatur",
    "welsh_powell_coloring",
    "greedy_coloring_strategy",
    "k_coloring",
    "chromatic_polynomial_bound",
    "louvain_communities",
    "modularity_matrix",
    "compute_modularity",
    "bron_kerbosch_all",
    "maximum_clique",
    "clique_number",
    "graph_isomorphism",
    "is_isomorphic",
    "maximum_independent_set",
    "minimum_vertex_cover",
    "edge_coloring",
    "is_valid_coloring",
    "chromatic_number_bounds",
]
