"""
HaLa 图论 - 图生成器

提供经典图和随机图的生成:
- complete_graph_gen, cycle_graph_gen, path_graph_gen, star_graph_gen, grid_graph_gen
- erdos_renyi, barabasi_albert_gen, watts_strogatz
- random_tree, random_regular_graph
- graph_complement, graph_union, graph_product (笛卡尔积/张量积)
"""

from typing import Any, List, Optional, Tuple
import numpy as np
from collections import defaultdict


# ===================================================================
# 辅助: 轻量图构建
# ===================================================================

def _make_graph(directed=False):
    """创建 Graph 对象 (延迟导入避免循环)."""
    from hala.graph.core import Graph
    return Graph(directed=directed)


# ===================================================================
# 经典图生成器
# ===================================================================

def complete_graph_gen(n: int):
    """
    生成完全图 K_n.

    Parameters
    ----------
    n : int
        节点数.

    Returns
    -------
    G : Graph
        n 个节点的完全图.

    Examples
    --------
    >>> G = complete_graph_gen(5)
    >>> len(list(G.edges()))
    10
    """
    G = _make_graph()
    for i in range(n):
        G.add_node(i)
    for i in range(n):
        for j in range(i + 1, n):
            G.add_edge(i, j)
    return G


def cycle_graph_gen(n: int):
    """
    生成环图 C_n.

    Parameters
    ----------
    n : int
        节点数 (>= 3).

    Returns
    -------
    G : Graph
    """
    if n < 3:
        raise ValueError("环图至少需要 3 个节点")
    G = _make_graph()
    for i in range(n):
        G.add_edge(i, (i + 1) % n)
    return G


def path_graph_gen(n: int):
    """
    生成路径图 P_n.

    Parameters
    ----------
    n : int
        节点数.

    Returns
    -------
    G : Graph
    """
    G = _make_graph()
    for i in range(n):
        G.add_node(i)
    for i in range(n - 1):
        G.add_edge(i, i + 1)
    return G


def star_graph_gen(n: int):
    """
    生成星图 S_n (中心节点 0, 叶节点 1..n).

    Parameters
    ----------
    n : int
        叶节点数.

    Returns
    -------
    G : Graph
    """
    G = _make_graph()
    G.add_node(0)
    for i in range(1, n + 1):
        G.add_edge(0, i)
    return G


def grid_graph_gen(rows: int, cols: int):
    """
    生成二维网格图.

    Parameters
    ----------
    rows, cols : int
        行数和列数.

    Returns
    -------
    G : Graph
        节点编号为 (i, j) 元组.
    """
    G = _make_graph()
    for i in range(rows):
        for j in range(cols):
            G.add_node((i, j))
            if i > 0:
                G.add_edge((i - 1, j), (i, j))
            if j > 0:
                G.add_edge((i, j - 1), (i, j))
    return G


def wheel_graph(n: int):
    """
    生成轮图 W_n (中心 + n 个外围节点).

    Parameters
    ----------
    n : int
        外围节点数 (>= 3).

    Returns
    -------
    G : Graph
    """
    if n < 3:
        raise ValueError("轮图外围至少需要 3 个节点")
    G = _make_graph()
    # 中心节点 0
    G.add_node(0)
    for i in range(1, n + 1):
        G.add_edge(0, i)
        G.add_edge(i, 1 + (i % n))
    return G


def petersen_graph():
    """
    生成 Petersen 图 (10 节点, 15 边).

    Returns
    -------
    G : Graph
    """
    G = _make_graph()
    # 外环 0-4, 内环 5-9
    for i in range(5):
        G.add_edge(i, (i + 1) % 5)
        G.add_edge(i, i + 5)
    G.add_edge(5, 7)
    G.add_edge(5, 8)
    G.add_edge(6, 8)
    G.add_edge(6, 9)
    G.add_edge(7, 9)
    return G


def bipartite_graph(n1: int, n2: int, p: float = 1.0, seed: Optional[int] = None):
    """
    生成随机二部图.

    Parameters
    ----------
    n1, n2 : int
        两部分的节点数.
    p : float
        边存在概率.
    seed : int, optional
        随机种子.

    Returns
    -------
    G : Graph
    """
    rng = np.random.RandomState(seed)
    G = _make_graph()
    left = list(range(n1))
    right = list(range(n1, n1 + n2))
    for u in left:
        G.add_node(u)
    for v in right:
        G.add_node(v)
    for u in left:
        for v in right:
            if rng.random() < p:
                G.add_edge(u, v)
    return G


def complete_bipartite_graph(n1: int, n2: int):
    """
    生成完全二部图 K_{n1,n2}.

    Parameters
    ----------
    n1, n2 : int

    Returns
    -------
    G : Graph
    """
    return bipartite_graph(n1, n2, p=1.0)


# ===================================================================
# 随机图生成器
# ===================================================================

def erdos_renyi(n: int, p: float, seed: Optional[int] = None, directed: bool = False):
    """
    Erdos-Renyi 随机图 G(n, p).

    每条可能的边以概率 p 独立存在.

    Parameters
    ----------
    n : int
        节点数.
    p : float
        边存在概率.
    seed : int, optional
        随机种子.
    directed : bool
        是否有向.

    Returns
    -------
    G : Graph

    Examples
    --------
    >>> G = erdos_renyi(100, 0.1, seed=42)
    """
    rng = np.random.RandomState(seed)
    G = _make_graph(directed=directed)
    for i in range(n):
        G.add_node(i)
    for i in range(n):
        start = 0 if directed else i + 1
        for j in range(start, n):
            if i != j and rng.random() < p:
                G.add_edge(i, j)
    return G


def erdos_renyi_nm(n: int, m: int, seed: Optional[int] = None, directed: bool = False):
    """
    Erdos-Renyi 随机图 G(n, m).

    从所有可能的边中均匀随机选择 m 条.

    Parameters
    ----------
    n : int
        节点数.
    m : int
        边数.
    seed : int, optional
    directed : bool

    Returns
    -------
    G : Graph
    """
    rng = np.random.RandomState(seed)
    G = _make_graph(directed=directed)
    for i in range(n):
        G.add_node(i)

    if directed:
        all_edges = [(i, j) for i in range(n) for j in range(n) if i != j]
    else:
        all_edges = [(i, j) for i in range(n) for j in range(i + 1, n)]

    m = min(m, len(all_edges))
    chosen = rng.choice(len(all_edges), size=m, replace=False)
    for idx in chosen:
        u, v = all_edges[idx]
        G.add_edge(u, v)
    return G


def barabasi_albert_gen(n: int, m: int, seed: Optional[int] = None):
    """
    Barabasi-Albert 优先连接模型.

    从 m 个节点的完全图开始, 每次添加一个新节点并连接 m 条边,
    连接概率正比于目标节点的度数.

    Parameters
    ----------
    n : int
        最终节点数.
    m : int
        每个新节点连接的边数.
    seed : int, optional

    Returns
    -------
    G : Graph

    Examples
    --------
    >>> G = barabasi_albert_gen(100, 3, seed=42)
    """
    if m < 1 or m >= n:
        raise ValueError("需要 1 <= m < n")
    rng = np.random.RandomState(seed)
    G = _make_graph()

    # 初始完全图
    for i in range(m):
        for j in range(i + 1, m):
            G.add_edge(i, j)

    # 度数列表 (重复列表法实现优先连接)
    repeated_nodes = []
    for i in range(m):
        repeated_nodes.extend([i] * (m - 1))

    for new_node in range(m, n):
        # 选择 m 个不同的目标
        targets = set()
        while len(targets) < m:
            idx = rng.randint(0, len(repeated_nodes))
            targets.add(repeated_nodes[idx])

        G.add_node(new_node)
        for t in targets:
            G.add_edge(new_node, t)
            repeated_nodes.append(new_node)
            repeated_nodes.append(t)

    return G


def watts_strogatz(n: int, k: int, p: float, seed: Optional[int] = None):
    """
    Watts-Strogatz 小世界模型.

    从 k-正则环格开始, 以概率 p 重连每条边.

    Parameters
    ----------
    n : int
        节点数.
    k : int
        每个节点的邻居数 (偶数).
    p : float
        重连概率.
    seed : int, optional

    Returns
    -------
    G : Graph

    Examples
    --------
    >>> G = watts_strogatz(100, 4, 0.3, seed=42)
    """
    if k % 2 != 0:
        raise ValueError("k 必须为偶数")
    rng = np.random.RandomState(seed)
    G = _make_graph()
    for i in range(n):
        G.add_node(i)

    # 构建 k-正则环格
    edges = set()
    for i in range(n):
        for j in range(1, k // 2 + 1):
            target = (i + j) % n
            edges.add((min(i, target), max(i, target)))
            G.add_edge(i, target)

    # 重连
    for i in range(n):
        for j in range(1, k // 2 + 1):
            if rng.random() < p:
                target = (i + j) % n
                old_edge = (min(i, target), max(i, target))
                # 选择新目标
                new_target = rng.randint(0, n)
                attempts = 0
                while (new_target == i or
                       (min(i, new_target), max(i, new_target)) in edges):
                    new_target = rng.randint(0, n)
                    attempts += 1
                    if attempts > n:
                        break
                if attempts <= n:
                    # 移除旧边, 添加新边
                    edges.discard(old_edge)
                    new_edge = (min(i, new_target), max(i, new_target))
                    edges.add(new_edge)
                    # 重建图
    # 重建图以反映重连
    G2 = _make_graph()
    for i in range(n):
        G2.add_node(i)
    for u, v in edges:
        G2.add_edge(u, v)
    return G2


def random_tree(n: int, seed: Optional[int] = None):
    """
    生成随机树 (Prufer 序列法).

    Parameters
    ----------
    n : int
        节点数.
    seed : int, optional

    Returns
    -------
    G : Graph
    """
    if n <= 0:
        return _make_graph()
    if n == 1:
        G = _make_graph()
        G.add_node(0)
        return G
    if n == 2:
        G = _make_graph()
        G.add_edge(0, 1)
        return G

    rng = np.random.RandomState(seed)
    # Prufer 序列
    prufer = rng.randint(0, n, size=n - 2)

    G = _make_graph()
    for i in range(n):
        G.add_node(i)

    degree = np.ones(n, dtype=int)
    for v in prufer:
        degree[v] += 1

    for v in prufer:
        for u in range(n):
            if degree[u] == 1:
                G.add_edge(u, v)
                degree[u] -= 1
                degree[v] -= 1
                break

    # 最后两个度为 1 的节点
    last = [i for i in range(n) if degree[i] == 1]
    if len(last) == 2:
        G.add_edge(last[0], last[1])

    return G


def random_regular_graph(n: int, d: int, seed: Optional[int] = None):
    """
    生成随机 d-正则图 (配对模型).

    Parameters
    ----------
    n : int
        节点数.
    d : int
        每个节点的度数.
    seed : int, optional

    Returns
    -------
    G : Graph
    """
    if n * d % 2 != 0:
        raise ValueError("n * d 必须为偶数")
    rng = np.random.RandomState(seed)

    max_attempts = 100
    for _ in range(max_attempts):
        stubs = []
        for i in range(n):
            stubs.extend([i] * d)
        rng.shuffle(stubs)

        G = _make_graph()
        for i in range(n):
            G.add_node(i)

        valid = True
        edges = set()
        for i in range(0, len(stubs), 2):
            u, v = stubs[i], stubs[i + 1]
            if u == v or (min(u, v), max(u, v)) in edges:
                valid = False
                break
            edges.add((min(u, v), max(u, v)))
            G.add_edge(u, v)

        if valid:
            return G

    raise RuntimeError(f"无法在 {max_attempts} 次尝试内生成 {d}-正则图")


# ===================================================================
# 图运算
# ===================================================================

def graph_complement(G):
    """
    图的补图.

    Parameters
    ----------
    G : Graph

    Returns
    -------
    Gc : Graph
    """
    from hala.graph.core import Graph
    nodes = list(G._adj.keys()) if hasattr(G, '_adj') else []
    adj = defaultdict(set)
    if hasattr(G, '_adj'):
        for u in G._adj:
            for v in G._adj[u]:
                adj[u].add(v)

    Gc = Graph(directed=getattr(G, 'directed', False))
    for v in nodes:
        Gc.add_node(v)
    for i, u in enumerate(nodes):
        for j, v in enumerate(nodes):
            if u != v and v not in adj.get(u, set()):
                if getattr(G, 'directed', False) or j > i:
                    Gc.add_edge(u, v)
    return Gc


def graph_union(G1, G2, rename: bool = True):
    """
    图的并 (不相交并).

    Parameters
    ----------
    G1, G2 : Graph
    rename : bool
        若 True, G2 的节点加前缀避免冲突.

    Returns
    -------
    G : Graph
    """
    from hala.graph.core import Graph
    G = Graph()

    # 添加 G1
    if hasattr(G1, '_adj'):
        for u in G1._adj:
            G.add_node(u)
        for u in G1._adj:
            for v in G1._adj[u]:
                G.add_edge(u, v)

    # 添加 G2
    nodes1 = set(G1._adj.keys()) if hasattr(G1, '_adj') else set()
    if hasattr(G2, '_adj'):
        for u in G2._adj:
            label = f"b_{u}" if rename and u in nodes1 else u
            G.add_node(label)
        for u in G2._adj:
            for v in G2._adj[u]:
                lu = f"b_{u}" if rename and u in nodes1 else u
                lv = f"b_{v}" if rename and v in nodes1 else v
                G.add_edge(lu, lv)
    return G


def graph_cartesian_product(G1, G2):
    """
    图的笛卡尔积 G1 □ G2.

    节点为 (u, v), u in G1, v in G2.
    (u1,v1)-(u2,v2) 当且仅当:
      u1=u2 且 v1-v2 在 G2 中相邻, 或
      v1=v2 且 u1-u2 在 G1 中相邻.

    Parameters
    ----------
    G1, G2 : Graph

    Returns
    -------
    G : Graph
    """
    from hala.graph.core import Graph
    G = Graph()
    nodes1 = list(G1._adj.keys()) if hasattr(G1, '_adj') else []
    nodes2 = list(G2._adj.keys()) if hasattr(G2, '_adj') else []

    for u in nodes1:
        for v in nodes2:
            G.add_node((u, v))

    adj1 = defaultdict(set)
    adj2 = defaultdict(set)
    if hasattr(G1, '_adj'):
        for u in G1._adj:
            for w in G1._adj[u]:
                adj1[u].add(w)
    if hasattr(G2, '_adj'):
        for v in G2._adj:
            for w in G2._adj[v]:
                adj2[v].add(w)

    for u in nodes1:
        for v in nodes2:
            # G2 方向的边
            for w in adj2[v]:
                G.add_edge((u, v), (u, w))
            # G1 方向的边
            for w in adj1[u]:
                G.add_edge((u, v), (w, v))
    return G


def graph_tensor_product(G1, G2):
    """
    图的张量积 (直积) G1 × G2.

    (u1,v1)-(u2,v2) 当且仅当 u1-u2 在 G1 中相邻 且 v1-v2 在 G2 中相邻.

    Parameters
    ----------
    G1, G2 : Graph

    Returns
    -------
    G : Graph
    """
    from hala.graph.core import Graph
    G = Graph()
    nodes1 = list(G1._adj.keys()) if hasattr(G1, '_adj') else []
    nodes2 = list(G2._adj.keys()) if hasattr(G2, '_adj') else []

    for u in nodes1:
        for v in nodes2:
            G.add_node((u, v))

    adj1 = defaultdict(set)
    adj2 = defaultdict(set)
    if hasattr(G1, '_adj'):
        for u in G1._adj:
            for w in G1._adj[u]:
                adj1[u].add(w)
    if hasattr(G2, '_adj'):
        for v in G2._adj:
            for w in G2._adj[v]:
                adj2[v].add(w)

    for u1 in nodes1:
        for v1 in nodes2:
            for u2 in adj1[u1]:
                for v2 in adj2[v1]:
                    G.add_edge((u1, v1), (u2, v2))
    return G


def line_graph(G):
    """
    线图 L(G).

    L(G) 的节点是 G 的边, 两个节点相邻当且仅当对应的边共享端点.

    Parameters
    ----------
    G : Graph

    Returns
    -------
    LG : Graph
    """
    from hala.graph.core import Graph
    LG = Graph()
    edges = []
    seen = set()
    if hasattr(G, '_adj'):
        for u in G._adj:
            for v in G._adj[u]:
                key = (min(u, v), max(u, v))
                if key not in seen:
                    edges.append(key)
                    seen.add(key)

    for e in edges:
        LG.add_node(e)

    for i in range(len(edges)):
        for j in range(i + 1, len(edges)):
            e1, e2 = edges[i], edges[j]
            if (e1[0] in e2 or e1[1] in e2):
                LG.add_edge(e1, e2)
    return LG


# ===================================================================
# 导出
# ===================================================================

__all__ = [
    "complete_graph_gen",
    "cycle_graph_gen",
    "path_graph_gen",
    "star_graph_gen",
    "grid_graph_gen",
    "wheel_graph",
    "petersen_graph",
    "bipartite_graph",
    "complete_bipartite_graph",
    "erdos_renyi",
    "erdos_renyi_nm",
    "barabasi_albert_gen",
    "watts_strogatz",
    "random_tree",
    "random_regular_graph",
    "graph_complement",
    "graph_union",
    "graph_cartesian_product",
    "graph_tensor_product",
    "line_graph",
]
