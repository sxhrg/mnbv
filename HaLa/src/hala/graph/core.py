"""
HaLa 图论 - 图数据结构

提供图的基本数据结构。
"""

from typing import Union, Optional, List, Dict, Set, Tuple, Iterator, Any, Sequence
import random
from collections import defaultdict


class Graph:
    """
    图数据结构

    支持有向图和无向图，带权重和属性。

    Examples:
        >>> G = Graph()
        >>> G.add_edge(1, 2, weight=1.5)
        >>> G.add_edge(2, 3)
        >>> print(G.nodes())
        [1, 2, 3]
    """

    def __init__(self, directed: bool = False):
        """
        Args:
            directed: 是否为有向图
        """
        self.directed = directed
        self._adj: Dict[Any, Dict[Any, Dict]] = defaultdict(dict)
        self._node_attr: Dict[Any, Dict] = {}
        self._graph_attr: Dict = {}

    def add_node(self, node: Any, **attr) -> None:
        """添加节点"""
        if node not in self._adj:
            self._adj[node] = {}
        self._node_attr[node] = attr

    def add_nodes_from(self, nodes: List, **attr) -> None:
        """批量添加节点"""
        for node in nodes:
            self.add_node(node, **attr)

    def remove_node(self, node: Any) -> None:
        """删除节点"""
        if node in self._adj:
            # 删除所有相关边
            neighbors = list(self._adj[node].keys())
            for neighbor in neighbors:
                del self._adj[neighbor][node]
            del self._adj[node]

        if node in self._node_attr:
            del self._node_attr[node]

    def add_edge(self, u: Any, v: Any, **attr) -> None:
        """添加边"""
        if u not in self._adj:
            self.add_node(u)
        if v not in self._adj:
            self.add_node(v)

        self._adj[u][v] = attr

        if not self.directed:
            self._adj[v][u] = attr

    def add_edges_from(self, edges: List[Tuple], **attr) -> None:
        """批量添加边"""
        for edge in edges:
            if len(edge) == 2:
                u, v = edge
                self.add_edge(u, v, **attr)
            elif len(edge) == 3:
                u, v, data = edge
                if isinstance(data, dict):
                    self.add_edge(u, v, **data)
                else:
                    self.add_edge(u, v, weight=data)

    def remove_edge(self, u: Any, v: Any) -> None:
        """删除边"""
        if u in self._adj and v in self._adj[u]:
            del self._adj[u][v]

        if not self.directed:
            if v in self._adj and u in self._adj[v]:
                del self._adj[v][u]

    def has_node(self, node: Any) -> bool:
        """检查节点是否存在"""
        return node in self._adj

    def has_edge(self, u: Any, v: Any) -> bool:
        """检查边是否存在"""
        return u in self._adj and v in self._adj[u]

    def nodes(self) -> List:
        """返回所有节点"""
        return list(self._adj.keys())

    def edges(self) -> List[Tuple]:
        """返回所有边"""
        edges = []
        seen = set()
        for u in self._adj:
            for v in self._adj[u]:
                if self.directed or (v, u) not in seen:
                    edges.append((u, v))
                    seen.add((u, v))
        return edges

    def neighbors(self, node: Any) -> List:
        """返回节点的邻居"""
        return list(self._adj.get(node, {}).keys())

    def degree(self, node: Any = None) -> Union[int, Dict]:
        """返回节点的度"""
        if node is not None:
            if self.directed:
                return self.in_degree(node) + self.out_degree(node)
            return len(self._adj.get(node, {}))

        return {n: self.degree(n) for n in self.nodes()}

    def in_degree(self, node: Any = None) -> Union[int, Dict]:
        """返回入度（有向图）"""
        if node is not None:
            count = 0
            for u in self._adj:
                if node in self._adj[u]:
                    count += 1
            return count

        return {n: self.in_degree(n) for n in self.nodes()}

    def out_degree(self, node: Any = None) -> Union[int, Dict]:
        """返回出度（有向图）"""
        if node is not None:
            return len(self._adj.get(node, {}))

        return {n: self.out_degree(n) for n in self.nodes()}

    def number_of_nodes(self) -> int:
        """返回节点数"""
        return len(self._adj)

    def number_of_edges(self) -> int:
        """返回边数"""
        count = sum(len(neighbors) for neighbors in self._adj.values())
        if not self.directed:
            count //= 2
        return count

    def get_edge_data(self, u: Any, v: Any) -> Optional[Dict]:
        """获取边的属性"""
        if u in self._adj and v in self._adj[u]:
            return self._adj[u][v]
        return None

    def get_node_attr(self, node: Any) -> Dict:
        """获取节点属性"""
        return self._node_attr.get(node, {})

    def set_node_attr(self, node: Any, **attr) -> None:
        """设置节点属性"""
        if node in self._node_attr:
            self._node_attr[node].update(attr)
        else:
            self._node_attr[node] = attr

    def adjacency_matrix(self) -> List[List[float]]:
        """返回邻接矩阵"""
        nodes = self.nodes()
        n = len(nodes)
        node_idx = {node: i for i, node in enumerate(nodes)}

        matrix = [[0.0 for _ in range(n)] for _ in range(n)]
        for u in self._adj:
            for v, data in self._adj[u].items():
                weight = data.get('weight', 1)
                matrix[node_idx[u]][node_idx[v]] = weight

        return matrix

    def to_directed(self) -> 'Graph':
        """转换为有向图"""
        if self.directed:
            return self.copy()

        G = Graph(directed=True)
        for node in self.nodes():
            G.add_node(node, **self.get_node_attr(node))

        for u, v in self.edges():
            data = self.get_edge_data(u, v)
            G.add_edge(u, v, **data)
            G.add_edge(v, u, **data)

        return G

    def to_undirected(self) -> 'Graph':
        """转换为无向图"""
        if not self.directed:
            return self.copy()

        G = Graph(directed=False)
        for node in self.nodes():
            G.add_node(node, **self.get_node_attr(node))

        for u, v in self.edges():
            data = self.get_edge_data(u, v)
            G.add_edge(u, v, **data)

        return G

    def copy(self) -> 'Graph':
        """复制图"""
        G = Graph(directed=self.directed)
        for node in self.nodes():
            G.add_node(node, **self.get_node_attr(node))

        for u, v in self.edges():
            data = self.get_edge_data(u, v)
            G.add_edge(u, v, **data)

        return G

    def subgraph(self, nodes: List) -> 'Graph':
        """返回子图"""
        G = Graph(directed=self.directed)
        node_set = set(nodes)

        for node in nodes:
            if self.has_node(node):
                G.add_node(node, **self.get_node_attr(node))

        for u, v in self.edges():
            if u in node_set and v in node_set:
                data = self.get_edge_data(u, v)
                G.add_edge(u, v, **data)

        return G

    def __len__(self) -> int:
        return self.number_of_nodes()

    def __iter__(self) -> Iterator:
        return iter(self._adj)

    def __contains__(self, node: Any) -> bool:
        return node in self._adj

    def __getitem__(self, node: Any) -> Dict:
        return self._adj[node]


class DiGraph(Graph):
    """有向图"""

    def __init__(self):
        super().__init__(directed=True)


class WeightedGraph(Graph):
    """带权图"""

    def add_edge(self, u: Any, v: Any, weight: float = 1.0, **attr) -> None:
        """添加带权边"""
        attr['weight'] = weight
        super().add_edge(u, v, **attr)

    def get_weight(self, u: Any, v: Any) -> float:
        """获取边权重"""
        data = self.get_edge_data(u, v)
        return data.get('weight', 1.0) if data else float('inf')


def from_adjacency_matrix(matrix: Sequence[Sequence[float]], directed: bool = False,
                          nodes: Optional[List] = None) -> Graph:
    """
    从邻接矩阵创建图

    Args:
        matrix: 邻接矩阵
        directed: 是否为有向图
        nodes: 节点标签列表

    Returns:
        图对象
    """
    n = len(matrix)
    if nodes is None:
        nodes = list(range(n))

    G = Graph(directed=directed)
    G.add_nodes_from(nodes)

    for i in range(n):
        for j in range(n):
            if matrix[i][j] != 0:
                if directed or i <= j:
                    G.add_edge(nodes[i], nodes[j], weight=matrix[i][j])

    return G


def from_edge_list(edges: List[Tuple], directed: bool = False) -> Graph:
    """
    从边列表创建图

    Args:
        edges: 边列表 [(u, v), ...] 或 [(u, v, weight), ...]
        directed: 是否为有向图

    Returns:
        图对象
    """
    G = Graph(directed=directed)
    G.add_edges_from(edges)
    return G


def complete_graph(n: int) -> Graph:
    """创建完全图 K_n"""
    G = Graph()
    nodes = list(range(n))
    G.add_nodes_from(nodes)

    for i in range(n):
        for j in range(i + 1, n):
            G.add_edge(i, j)

    return G


def cycle_graph(n: int) -> Graph:
    """创建环图 C_n"""
    G = Graph()
    nodes = list(range(n))
    G.add_nodes_from(nodes)

    for i in range(n):
        G.add_edge(i, (i + 1) % n)

    return G


def path_graph(n: int) -> Graph:
    """创建路径图 P_n"""
    G = Graph()
    nodes = list(range(n))
    G.add_nodes_from(nodes)

    for i in range(n - 1):
        G.add_edge(i, i + 1)

    return G


def star_graph(n: int) -> Graph:
    """创建星图 S_n"""
    G = Graph()
    G.add_node(0)  # 中心节点

    for i in range(1, n + 1):
        G.add_edge(0, i)

    return G


def grid_graph(m: int, n: int) -> Graph:
    """创建 m x n 网格图"""
    G = Graph()

    for i in range(m):
        for j in range(n):
            G.add_node((i, j))

    for i in range(m):
        for j in range(n):
            if i < m - 1:
                G.add_edge((i, j), (i + 1, j))
            if j < n - 1:
                G.add_edge((i, j), (i, j + 1))

    return G


def random_graph(n: int, p: float, directed: bool = False,
                 seed: Optional[int] = None) -> Graph:
    """
    创建 Erdos-Renyi 随机图

    Args:
        n: 节点数
        p: 边存在的概率
        directed: 是否为有向图
        seed: 随机种子

    Returns:
        随机图
    """
    rng = random.Random(seed)

    G = Graph(directed=directed)
    G.add_nodes_from(range(n))

    for i in range(n):
        for j in range(i + 1, n) if not directed else range(n):
            if i != j and rng.random() < p:
                G.add_edge(i, j)

    return G


def barabasi_albert_graph(n: int, m: int, seed: Optional[int] = None) -> Graph:
    """
    创建 Barabasi-Albert 无标度网络

    Args:
        n: 节点数
        m: 每个新节点连接的边数
        seed: 随机种子

    Returns:
        无标度网络
    """
    rng = random.Random(seed)

    G = Graph()

    # 初始完全图
    for i in range(m + 1):
        G.add_node(i)
        for j in range(i):
            G.add_edge(i, j)

    # 优先连接
    targets = list(range(m + 1))
    repeated_nodes = []
    for i in range(m + 1):
        repeated_nodes.extend([i] * G.degree(i))

    for i in range(m + 1, n):
        G.add_node(i)

        # 选择 m 个目标节点
        chosen = set()
        while len(chosen) < m:
            idx = rng.randrange(len(repeated_nodes))
            target = repeated_nodes[idx]
            if target not in chosen:
                chosen.add(target)
                G.add_edge(i, target)
                repeated_nodes.extend([i, target])

    return G
