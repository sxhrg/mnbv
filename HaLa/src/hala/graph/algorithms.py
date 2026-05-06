"""
HaLa 图论 - 图算法

提供图的遍历、最短路径、连通性等算法。
"""

from typing import Union, Optional, List, Dict, Set, Tuple, Any, Callable
import numpy as np
from collections import deque
import heapq

from hala.graph.core import Graph


# ============ 遍历算法 ============

def bfs(G: Graph, source: Any) -> Dict[Any, int]:
    """
    广度优先搜索

    Args:
        G: 图
        source: 起始节点

    Returns:
        节点到源的距离字典

    Examples:
        >>> distances = bfs(G, 0)
        >>> print(distances[5])  # 节点 5 到源的距离
    """
    distances = {source: 0}
    queue = deque([source])

    while queue:
        node = queue.popleft()
        for neighbor in G.neighbors(node):
            if neighbor not in distances:
                distances[neighbor] = distances[node] + 1
                queue.append(neighbor)

    return distances


def dfs(G: Graph, source: Any) -> List[Any]:
    """
    深度优先搜索

    Args:
        G: 图
        source: 起始节点

    Returns:
        访问顺序列表
    """
    visited = []
    stack = [source]
    seen = set()

    while stack:
        node = stack.pop()
        if node not in seen:
            seen.add(node)
            visited.append(node)
            for neighbor in reversed(G.neighbors(node)):
                if neighbor not in seen:
                    stack.append(neighbor)

    return visited


def bfs_tree(G: Graph, source: Any) -> Dict[Any, Any]:
    """
    BFS 生成树

    Args:
        G: 图
        source: 起始节点

    Returns:
        父节点字典
    """
    parent = {source: None}
    queue = deque([source])

    while queue:
        node = queue.popleft()
        for neighbor in G.neighbors(node):
            if neighbor not in parent:
                parent[neighbor] = node
                queue.append(neighbor)

    return parent


def dfs_tree(G: Graph, source: Any) -> Dict[Any, Any]:
    """
    DFS 生成树

    Args:
        G: 图
        source: 起始节点

    Returns:
        父节点字典
    """
    parent = {source: None}
    stack = [source]

    while stack:
        node = stack.pop()
        for neighbor in G.neighbors(node):
            if neighbor not in parent:
                parent[neighbor] = node
                stack.append(neighbor)

    return parent


# ============ 最短路径算法 ============

def dijkstra(G: Graph, source: Any, target: Any = None) -> Tuple[Dict, Dict]:
    """
    Dijkstra 最短路径算法

    Args:
        G: 图
        source: 起始节点
        target: 目标节点（可选）

    Returns:
        (距离字典, 前驱字典)

    Examples:
        >>> dist, pred = dijkstra(G, 0)
        >>> print(dist[5])  # 到节点 5 的最短距离
        >>> path = reconstruct_path(pred, 0, 5)
    """
    dist = {source: 0}
    pred = {source: None}
    heap = [(0, source)]
    visited = set()

    while heap:
        d, node = heapq.heappop(heap)

        if node in visited:
            continue
        visited.add(node)

        if target is not None and node == target:
            break

        for neighbor in G.neighbors(node):
            edge_data = G.get_edge_data(node, neighbor)
            weight = edge_data.get('weight', 1) if edge_data else 1

            new_dist = d + weight
            if neighbor not in dist or new_dist < dist[neighbor]:
                dist[neighbor] = new_dist
                pred[neighbor] = node
                heapq.heappush(heap, (new_dist, neighbor))

    return dist, pred


def bellman_ford(G: Graph, source: Any) -> Tuple[Dict, Dict, bool]:
    """
    Bellman-Ford 最短路径算法

    支持负权边，可检测负环。

    Args:
        G: 图
        source: 起始节点

    Returns:
        (距离字典, 前驱字典, 是否存在负环)
    """
    dist = {node: float('inf') for node in G.nodes()}
    pred = {node: None for node in G.nodes()}
    dist[source] = 0

    edges = G.edges()
    n = G.number_of_nodes()

    # 松弛 n-1 次
    for _ in range(n - 1):
        for u, v in edges:
            edge_data = G.get_edge_data(u, v)
            weight = edge_data.get('weight', 1) if edge_data else 1

            if dist[u] + weight < dist[v]:
                dist[v] = dist[u] + weight
                pred[v] = u

            # 无向图需要反向检查
            if not G.directed:
                if dist[v] + weight < dist[u]:
                    dist[u] = dist[v] + weight
                    pred[u] = v

    # 检测负环
    has_negative_cycle = False
    for u, v in edges:
        edge_data = G.get_edge_data(u, v)
        weight = edge_data.get('weight', 1) if edge_data else 1

        if dist[u] + weight < dist[v]:
            has_negative_cycle = True
            break

    return dist, pred, has_negative_cycle


def floyd_warshall(G: Graph) -> Tuple[np.ndarray, np.ndarray]:
    """
    Floyd-Warshall 全源最短路径算法

    Args:
        G: 图

    Returns:
        (距离矩阵, 前驱矩阵)
    """
    nodes = G.nodes()
    n = len(nodes)
    node_idx = {node: i for i, node in enumerate(nodes)}

    # 初始化距离矩阵
    dist = np.full((n, n), float('inf'))
    pred = np.full((n, n), -1, dtype=int)

    for i in range(n):
        dist[i, i] = 0

    for u, v in G.edges():
        i, j = node_idx[u], node_idx[v]
        edge_data = G.get_edge_data(u, v)
        weight = edge_data.get('weight', 1) if edge_data else 1
        dist[i, j] = weight
        pred[i, j] = i

        if not G.directed:
            dist[j, i] = weight
            pred[j, i] = j

    # Floyd-Warshall
    for k in range(n):
        for i in range(n):
            for j in range(n):
                if dist[i, k] + dist[k, j] < dist[i, j]:
                    dist[i, j] = dist[i, k] + dist[k, j]
                    pred[i, j] = pred[k, j]

    return dist, pred


def astar(G: Graph, source: Any, target: Any,
          heuristic: Callable[[Any, Any], float] = None) -> Tuple[List, float]:
    """
    A* 最短路径算法

    Args:
        G: 图
        source: 起始节点
        target: 目标节点
        heuristic: 启发式函数 h(node, target)

    Returns:
        (路径, 距离)
    """
    if heuristic is None:
        heuristic = lambda a, b: 0

    open_set = [(heuristic(source, target), 0, source)]
    came_from = {}
    g_score = {source: 0}

    while open_set:
        _, current_g, current = heapq.heappop(open_set)

        if current == target:
            # 重建路径
            path = [current]
            while current in came_from:
                current = came_from[current]
                path.append(current)
            return path[::-1], g_score[target]

        for neighbor in G.neighbors(current):
            edge_data = G.get_edge_data(current, neighbor)
            weight = edge_data.get('weight', 1) if edge_data else 1

            tentative_g = g_score[current] + weight

            if neighbor not in g_score or tentative_g < g_score[neighbor]:
                came_from[neighbor] = current
                g_score[neighbor] = tentative_g
                f_score = tentative_g + heuristic(neighbor, target)
                heapq.heappush(open_set, (f_score, tentative_g, neighbor))

    return [], float('inf')


def reconstruct_path(pred: Dict, source: Any, target: Any) -> List:
    """
    从前驱字典重建路径

    Args:
        pred: 前驱字典
        source: 起始节点
        target: 目标节点

    Returns:
        路径列表
    """
    if target not in pred:
        return []

    path = [target]
    current = target
    while current != source:
        current = pred[current]
        if current is None:
            return []
        path.append(current)

    return path[::-1]


# ============ 连通性算法 ============

def is_connected(G: Graph) -> bool:
    """检查图是否连通"""
    if G.number_of_nodes() == 0:
        return True

    nodes = G.nodes()
    visited = set(bfs(G, nodes[0]).keys())

    return len(visited) == len(nodes)


def connected_components(G: Graph) -> List[Set]:
    """
    找到所有连通分量

    Args:
        G: 无向图

    Returns:
        连通分量列表
    """
    visited = set()
    components = []

    for node in G.nodes():
        if node not in visited:
            component = set(bfs(G, node).keys())
            components.append(component)
            visited.update(component)

    return components


def strongly_connected_components(G: Graph) -> List[Set]:
    """
    找到所有强连通分量（Kosaraju 算法）

    Args:
        G: 有向图

    Returns:
        强连通分量列表
    """
    if not G.directed:
        return connected_components(G)

    # 第一次 DFS，记录完成顺序
    visited = set()
    finish_order = []

    def dfs1(node):
        visited.add(node)
        for neighbor in G.neighbors(node):
            if neighbor not in visited:
                dfs1(neighbor)
        finish_order.append(node)

    for node in G.nodes():
        if node not in visited:
            dfs1(node)

    # 构建反向图
    G_rev = Graph(directed=True)
    for node in G.nodes():
        G_rev.add_node(node)
    for u, v in G.edges():
        G_rev.add_edge(v, u)

    # 第二次 DFS
    visited = set()
    components = []

    def dfs2(node, component):
        visited.add(node)
        component.add(node)
        for neighbor in G_rev.neighbors(node):
            if neighbor not in visited:
                dfs2(neighbor, component)

    for node in reversed(finish_order):
        if node not in visited:
            component = set()
            dfs2(node, component)
            components.append(component)

    return components


# ============ 最小生成树 ============

def minimum_spanning_tree(G: Graph, algorithm: str = 'kruskal') -> Graph:
    """
    最小生成树

    Args:
        G: 无向图
        algorithm: 'kruskal' 或 'prim'

    Returns:
        最小生成树
    """
    if algorithm == 'kruskal':
        return _kruskal_mst(G)
    elif algorithm == 'prim':
        return _prim_mst(G)
    else:
        raise ValueError(f"Unknown algorithm: {algorithm}")


def _kruskal_mst(G: Graph) -> Graph:
    """Kruskal 算法"""
    # 并查集
    parent = {node: node for node in G.nodes()}
    rank = {node: 0 for node in G.nodes()}

    def find(x):
        if parent[x] != x:
            parent[x] = find(parent[x])
        return parent[x]

    def union(x, y):
        px, py = find(x), find(y)
        if px == py:
            return False
        if rank[px] < rank[py]:
            px, py = py, px
        parent[py] = px
        if rank[px] == rank[py]:
            rank[px] += 1
        return True

    # 按权重排序边
    edges = []
    for u, v in G.edges():
        edge_data = G.get_edge_data(u, v)
        weight = edge_data.get('weight', 1) if edge_data else 1
        edges.append((weight, u, v))
    edges.sort()

    # 构建 MST
    mst = Graph()
    for node in G.nodes():
        mst.add_node(node)

    for weight, u, v in edges:
        if union(u, v):
            mst.add_edge(u, v, weight=weight)

    return mst


def _prim_mst(G: Graph) -> Graph:
    """Prim 算法"""
    if G.number_of_nodes() == 0:
        return Graph()

    mst = Graph()
    nodes = G.nodes()
    start = nodes[0]

    mst.add_node(start)
    visited = {start}

    # 优先队列：(权重, 源节点, 目标节点)
    heap = []
    for neighbor in G.neighbors(start):
        edge_data = G.get_edge_data(start, neighbor)
        weight = edge_data.get('weight', 1) if edge_data else 1
        heapq.heappush(heap, (weight, start, neighbor))

    while heap and len(visited) < len(nodes):
        weight, u, v = heapq.heappop(heap)

        if v in visited:
            continue

        visited.add(v)
        mst.add_node(v)
        mst.add_edge(u, v, weight=weight)

        for neighbor in G.neighbors(v):
            if neighbor not in visited:
                edge_data = G.get_edge_data(v, neighbor)
                w = edge_data.get('weight', 1) if edge_data else 1
                heapq.heappush(heap, (w, v, neighbor))

    return mst


# ============ 拓扑排序 ============

def topological_sort(G: Graph) -> List:
    """
    拓扑排序（Kahn 算法）

    Args:
        G: 有向无环图

    Returns:
        拓扑排序结果

    Raises:
        ValueError: 如果图包含环
    """
    if not G.directed:
        raise ValueError("Topological sort requires a directed graph")

    in_degree = G.in_degree()
    queue = deque([node for node in G.nodes() if in_degree[node] == 0])
    result = []

    while queue:
        node = queue.popleft()
        result.append(node)

        for neighbor in G.neighbors(node):
            in_degree[neighbor] -= 1
            if in_degree[neighbor] == 0:
                queue.append(neighbor)

    if len(result) != G.number_of_nodes():
        raise ValueError("Graph contains a cycle")

    return result


def is_dag(G: Graph) -> bool:
    """检查是否为有向无环图"""
    if not G.directed:
        return False

    try:
        topological_sort(G)
        return True
    except ValueError:
        return False


# ============ 网络流算法 ============

def max_flow(G: Graph, source: Any, sink: Any,
             algorithm: str = 'edmonds_karp') -> Tuple[float, Dict]:
    """
    最大流算法

    Args:
        G: 有向图（边权重作为容量）
        source: 源节点
        sink: 汇节点
        algorithm: 'edmonds_karp' 或 'ford_fulkerson'

    Returns:
        (最大流值, 流量字典 {(u,v): flow})

    Examples:
        >>> G = DiGraph()
        >>> G.add_edge(0, 1, weight=10)
        >>> G.add_edge(0, 2, weight=5)
        >>> G.add_edge(1, 3, weight=8)
        >>> G.add_edge(2, 3, weight=7)
        >>> value, flows = max_flow(G, 0, 3)
    """
    if algorithm == 'edmonds_karp':
        return _edmonds_karp(G, source, sink)
    elif algorithm == 'ford_fulkerson':
        return _ford_fulkerson(G, source, sink)
    else:
        raise ValueError(f"Unknown algorithm: {algorithm}")


def _build_residual(G: Graph) -> Tuple[Dict, Dict]:
    """构建残差图（邻接表 + 容量字典）"""
    capacity = {}
    adj = {}

    for node in G.nodes():
        adj[node] = set()

    for u, v in G.edges():
        edge_data = G.get_edge_data(u, v)
        cap = edge_data.get('weight', 1) if edge_data else 1
        capacity[(u, v)] = cap
        capacity.setdefault((v, u), 0)  # 反向边初始容量为 0
        adj[u].add(v)
        adj[v].add(u)

    return adj, capacity


def _edmonds_karp(G: Graph, source: Any, sink: Any) -> Tuple[float, Dict]:
    """Edmonds-Karp 算法（BFS 增广路径的 Ford-Fulkerson）"""
    adj, capacity = _build_residual(G)
    flow = {}
    for key in capacity:
        flow[key] = 0

    total_flow = 0.0

    while True:
        # BFS 找增广路径
        parent = {source: None}
        visited = {source}
        queue = deque([source])

        while queue:
            u = queue.popleft()
            if u == sink:
                break
            for v in adj.get(u, set()):
                if v not in visited and capacity.get((u, v), 0) - flow.get((u, v), 0) > 0:
                    visited.add(v)
                    parent[v] = u
                    queue.append(v)

        if sink not in parent:
            break

        # 找瓶颈容量
        path_flow = float('inf')
        v = sink
        while v != source:
            u = parent[v]
            path_flow = min(path_flow, capacity.get((u, v), 0) - flow.get((u, v), 0))
            v = u

        # 更新流量
        v = sink
        while v != source:
            u = parent[v]
            flow[(u, v)] = flow.get((u, v), 0) + path_flow
            flow[(v, u)] = flow.get((v, u), 0) - path_flow
            v = u

        total_flow += path_flow

    # 只返回正向流量
    result_flow = {}
    for u, v in G.edges():
        f = flow.get((u, v), 0)
        if f > 0:
            result_flow[(u, v)] = f

    return total_flow, result_flow


def _ford_fulkerson(G: Graph, source: Any, sink: Any) -> Tuple[float, Dict]:
    """Ford-Fulkerson 算法（DFS 增广路径）"""
    adj, capacity = _build_residual(G)
    flow = {}
    for key in capacity:
        flow[key] = 0

    total_flow = 0.0

    def dfs_path(s, t, visited):
        """DFS 找增广路径"""
        if s == t:
            return [t]
        visited.add(s)
        for v in adj.get(s, set()):
            if v not in visited and capacity.get((s, v), 0) - flow.get((s, v), 0) > 0:
                path = dfs_path(v, t, visited)
                if path:
                    return [s] + path
        return None

    while True:
        path = dfs_path(source, sink, set())
        if path is None:
            break

        # 找瓶颈
        path_flow = float('inf')
        for i in range(len(path) - 1):
            u, v = path[i], path[i + 1]
            path_flow = min(path_flow, capacity.get((u, v), 0) - flow.get((u, v), 0))

        # 更新
        for i in range(len(path) - 1):
            u, v = path[i], path[i + 1]
            flow[(u, v)] = flow.get((u, v), 0) + path_flow
            flow[(v, u)] = flow.get((v, u), 0) - path_flow

        total_flow += path_flow

    result_flow = {}
    for u, v in G.edges():
        f = flow.get((u, v), 0)
        if f > 0:
            result_flow[(u, v)] = f

    return total_flow, result_flow


def min_cut(G: Graph, source: Any, sink: Any) -> Tuple[float, Set, Set]:
    """
    最小割

    Args:
        G: 有向图
        source: 源节点
        sink: 汇节点

    Returns:
        (最小割值, 源侧节点集, 汇侧节点集)
    """
    # 先求最大流
    adj, capacity = _build_residual(G)
    flow = {}
    for key in capacity:
        flow[key] = 0

    total_flow = 0.0
    while True:
        parent = {source: None}
        visited = {source}
        queue = deque([source])
        while queue:
            u = queue.popleft()
            if u == sink:
                break
            for v in adj.get(u, set()):
                if v not in visited and capacity.get((u, v), 0) - flow.get((u, v), 0) > 0:
                    visited.add(v)
                    parent[v] = u
                    queue.append(v)
        if sink not in parent:
            break
        path_flow = float('inf')
        v = sink
        while v != source:
            u = parent[v]
            path_flow = min(path_flow, capacity.get((u, v), 0) - flow.get((u, v), 0))
            v = u
        v = sink
        while v != source:
            u = parent[v]
            flow[(u, v)] = flow.get((u, v), 0) + path_flow
            flow[(v, u)] = flow.get((v, u), 0) - path_flow
            v = u
        total_flow += path_flow

    # BFS 在残差图中从 source 可达的节点
    reachable = set()
    queue = deque([source])
    reachable.add(source)
    while queue:
        u = queue.popleft()
        for v in adj.get(u, set()):
            if v not in reachable and capacity.get((u, v), 0) - flow.get((u, v), 0) > 0:
                reachable.add(v)
                queue.append(v)

    non_reachable = set(G.nodes()) - reachable
    return total_flow, reachable, non_reachable


# ============ 匹配算法 ============

def bipartite_matching(G: Graph, left: Set, right: Set) -> Dict:
    """
    二部图最大匹配（匈牙利算法）

    Args:
        G: 二部图
        left: 左侧节点集
        right: 右侧节点集

    Returns:
        匹配字典 {left_node: right_node}

    Examples:
        >>> G = Graph()
        >>> G.add_edges_from([(1, 'a'), (1, 'b'), (2, 'b'), (3, 'c')])
        >>> matching = bipartite_matching(G, {1, 2, 3}, {'a', 'b', 'c'})
    """
    match_left = {}
    match_right = {}

    def augment(u, visited):
        """尝试为 u 找增广路径"""
        for v in G.neighbors(u):
            if v in right and v not in visited:
                visited.add(v)
                if v not in match_right or augment(match_right[v], visited):
                    match_left[u] = v
                    match_right[v] = u
                    return True
        return False

    for u in left:
        augment(u, set())

    return match_left


def is_bipartite(G: Graph) -> Tuple[bool, Optional[Tuple[Set, Set]]]:
    """
    检查图是否为二部图

    Args:
        G: 图

    Returns:
        (是否二部图, (左侧节点集, 右侧节点集) 或 None)
    """
    color = {}
    nodes = G.nodes()

    for start in nodes:
        if start in color:
            continue

        color[start] = 0
        queue = deque([start])

        while queue:
            node = queue.popleft()
            for neighbor in G.neighbors(node):
                if neighbor not in color:
                    color[neighbor] = 1 - color[node]
                    queue.append(neighbor)
                elif color[neighbor] == color[node]:
                    return False, None

    left = {n for n, c in color.items() if c == 0}
    right = {n for n, c in color.items() if c == 1}
    return True, (left, right)


# ============ 环检测 ============

def find_cycle(G: Graph) -> Optional[List]:
    """
    检测图中的环

    Args:
        G: 图

    Returns:
        环中的节点列表，无环返回 None

    Examples:
        >>> cycle = find_cycle(G)
        >>> if cycle:
        ...     print(f"发现环: {cycle}")
    """
    if G.directed:
        return _find_cycle_directed(G)
    else:
        return _find_cycle_undirected(G)


def _find_cycle_directed(G: Graph) -> Optional[List]:
    """有向图环检测（DFS 三色标记）"""
    WHITE, GRAY, BLACK = 0, 1, 2
    color = {node: WHITE for node in G.nodes()}
    parent = {node: None for node in G.nodes()}

    def dfs(u):
        color[u] = GRAY
        for v in G.neighbors(u):
            if color[v] == GRAY:
                # 找到环，回溯
                cycle = [v]
                curr = u
                while curr != v:
                    cycle.append(curr)
                    curr = parent[curr]
                cycle.append(v)
                return cycle[::-1]
            elif color[v] == WHITE:
                parent[v] = u
                result = dfs(v)
                if result:
                    return result
        color[u] = BLACK
        return None

    for node in G.nodes():
        if color[node] == WHITE:
            result = dfs(node)
            if result:
                return result

    return None


def _find_cycle_undirected(G: Graph) -> Optional[List]:
    """无向图环检测"""
    visited = set()
    parent = {}

    def dfs(u, par):
        visited.add(u)
        for v in G.neighbors(u):
            if v == par:
                continue
            if v in visited:
                # 找到环
                cycle = [v]
                curr = u
                while curr != v:
                    cycle.append(curr)
                    curr = parent.get(curr)
                    if curr is None:
                        break
                cycle.append(v)
                return cycle[::-1]
            parent[v] = u
            result = dfs(v, u)
            if result:
                return result
        return None

    for node in G.nodes():
        if node not in visited:
            parent[node] = None
            result = dfs(node, None)
            if result:
                return result

    return None


def has_cycle(G: Graph) -> bool:
    """检查图是否包含环"""
    return find_cycle(G) is not None


# ============ 社区检测 ============

def label_propagation(G: Graph, max_iter: int = 100,
                      seed: Optional[int] = None) -> Dict[Any, int]:
    """
    标签传播社区检测

    Args:
        G: 图
        max_iter: 最大迭代次数
        seed: 随机种子

    Returns:
        节点 -> 社区标签 字典

    Examples:
        >>> communities = label_propagation(G)
        >>> # 获取社区列表
        >>> from collections import defaultdict
        >>> groups = defaultdict(list)
        >>> for node, label in communities.items():
        ...     groups[label].append(node)
    """
    if seed is not None:
        np.random.seed(seed)

    nodes = G.nodes()
    # 初始化：每个节点一个唯一标签
    labels = {node: i for i, node in enumerate(nodes)}

    for _ in range(max_iter):
        changed = False
        order = list(nodes)
        np.random.shuffle(order)

        for node in order:
            neighbors = G.neighbors(node)
            if not neighbors:
                continue

            # 统计邻居标签频率
            label_count = {}
            for neighbor in neighbors:
                lbl = labels[neighbor]
                # 加权
                edge_data = G.get_edge_data(node, neighbor)
                w = edge_data.get('weight', 1) if edge_data else 1
                label_count[lbl] = label_count.get(lbl, 0) + w

            # 选择最频繁的标签
            max_count = max(label_count.values())
            candidates = [lbl for lbl, cnt in label_count.items() if cnt == max_count]
            new_label = candidates[np.random.randint(len(candidates))]

            if labels[node] != new_label:
                labels[node] = new_label
                changed = True

        if not changed:
            break

    return labels


def modularity(G: Graph, communities: Dict[Any, int]) -> float:
    """
    计算模块度

    Args:
        G: 图
        communities: 节点 -> 社区标签 字典

    Returns:
        模块度值 [-0.5, 1]
    """
    m = G.number_of_edges()
    if m == 0:
        return 0.0

    Q = 0.0
    for u, v in G.edges():
        edge_data = G.get_edge_data(u, v)
        w = edge_data.get('weight', 1) if edge_data else 1

        if communities.get(u) == communities.get(v):
            ku = G.degree(u)
            kv = G.degree(v)
            Q += w - ku * kv / (2 * m)

    return Q / (2 * m) if not G.directed else Q / m


def girvan_newman(G: Graph, k: int = 2) -> List[Set]:
    """
    Girvan-Newman 社区检测（基于边介数）

    Args:
        G: 图
        k: 目标社区数

    Returns:
        社区列表（每个社区为节点集合）
    """
    G_copy = G.copy()

    while True:
        components = connected_components(G_copy)
        if len(components) >= k:
            break

        if G_copy.number_of_edges() == 0:
            break

        # 计算边介数
        edge_betweenness = _edge_betweenness(G_copy)

        if not edge_betweenness:
            break

        # 删除介数最大的边
        max_edge = max(edge_betweenness, key=edge_betweenness.get)
        G_copy.remove_edge(max_edge[0], max_edge[1])

    return connected_components(G_copy)


def _edge_betweenness(G: Graph) -> Dict[Tuple, float]:
    """计算边介数"""
    betweenness = {}
    nodes = G.nodes()

    for s in nodes:
        # BFS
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

        delta = {node: 0.0 for node in nodes}
        while S:
            w = S.pop()
            for v in P[w]:
                c = (sigma[v] / sigma[w]) * (1 + delta[w])
                edge = (min(v, w), max(v, w)) if not G.directed else (v, w)
                betweenness[edge] = betweenness.get(edge, 0) + c
                delta[v] += c

    # 无向图除以 2
    if not G.directed:
        for edge in betweenness:
            betweenness[edge] /= 2

    return betweenness


# ============ 图着色 ============

def greedy_coloring(G: Graph, strategy: str = 'largest_first') -> Dict[Any, int]:
    """
    贪心图着色

    Args:
        G: 图
        strategy: 节点排序策略
            - 'largest_first': 度最大优先
            - 'smallest_last': 最小度末尾
            - 'random': 随机顺序

    Returns:
        节点 -> 颜色 字典

    Examples:
        >>> coloring = greedy_coloring(G)
        >>> n_colors = max(coloring.values()) + 1
    """
    nodes = G.nodes()

    if strategy == 'largest_first':
        nodes = sorted(nodes, key=lambda n: G.degree(n), reverse=True)
    elif strategy == 'smallest_last':
        # 反复移除最小度节点
        remaining = set(nodes)
        order = []
        temp_degree = {n: G.degree(n) for n in nodes}
        while remaining:
            min_node = min(remaining, key=lambda n: temp_degree[n])
            order.append(min_node)
            remaining.remove(min_node)
            for nb in G.neighbors(min_node):
                if nb in remaining:
                    temp_degree[nb] -= 1
        nodes = order[::-1]
    elif strategy == 'random':
        nodes = list(nodes)
        np.random.shuffle(nodes)

    color = {}
    for node in nodes:
        # 找邻居已用的颜色
        used = set()
        for neighbor in G.neighbors(node):
            if neighbor in color:
                used.add(color[neighbor])

        # 分配最小可用颜色
        c = 0
        while c in used:
            c += 1
        color[node] = c

    return color


def chromatic_number_upper(G: Graph) -> int:
    """
    色数上界（贪心着色结果）

    Args:
        G: 图

    Returns:
        色数上界
    """
    coloring = greedy_coloring(G, strategy='largest_first')
    if not coloring:
        return 0
    return max(coloring.values()) + 1


# ============ 欧拉路径 ============

def has_eulerian_path(G: Graph) -> bool:
    """
    检查是否存在欧拉路径

    Args:
        G: 图

    Returns:
        是否存在欧拉路径
    """
    if not is_connected(G):
        return False

    if G.directed:
        in_deg = G.in_degree()
        out_deg = G.out_degree()
        diff = [abs(in_deg[n] - out_deg[n]) for n in G.nodes()]
        # 最多两个节点入度出度差为 1
        return sum(1 for d in diff if d == 1) <= 2 and all(d <= 1 for d in diff)
    else:
        odd_degree = sum(1 for n in G.nodes() if G.degree(n) % 2 != 0)
        return odd_degree == 0 or odd_degree == 2


def has_eulerian_circuit(G: Graph) -> bool:
    """
    检查是否存在欧拉回路

    Args:
        G: 图

    Returns:
        是否存在欧拉回路
    """
    if not is_connected(G):
        return False

    if G.directed:
        return all(G.in_degree(n) == G.out_degree(n) for n in G.nodes())
    else:
        return all(G.degree(n) % 2 == 0 for n in G.nodes())


def eulerian_path(G: Graph) -> Optional[List]:
    """
    求欧拉路径（Hierholzer 算法）

    Args:
        G: 图

    Returns:
        欧拉路径节点列表，不存在返回 None
    """
    if not has_eulerian_path(G):
        return None

    # 复制邻接表
    adj = {}
    for node in G.nodes():
        adj[node] = list(G.neighbors(node))

    # 找起始节点
    start = G.nodes()[0]
    if not G.directed:
        for n in G.nodes():
            if G.degree(n) % 2 != 0:
                start = n
                break
    else:
        for n in G.nodes():
            if G.out_degree(n) - G.in_degree(n) == 1:
                start = n
                break

    stack = [start]
    path = []

    while stack:
        v = stack[-1]
        if adj[v]:
            u = adj[v].pop()
            # 无向图需要删除反向边
            if not G.directed and v in adj[u]:
                adj[u].remove(v)
            stack.append(u)
        else:
            path.append(stack.pop())

    return path[::-1]
