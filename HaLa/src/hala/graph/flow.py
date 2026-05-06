"""
HaLa Graph - Network Flow and Matching Algorithms

Implements max-flow (Ford-Fulkerson, Edmonds-Karp, Dinic's), min-cost flow,
bipartite matching (Hungarian), maximum matching, spectral graph analysis,
and graph partitioning. All from scratch using only numpy.
"""

import numpy as np
from typing import List, Tuple, Optional, Dict, Set
from collections import deque


# ===================================================================
# Flow Network representation
# ===================================================================

class FlowNetwork:
    """Directed graph with edge capacities for flow algorithms."""

    def __init__(self, n_vertices: int):
        self.n = n_vertices
        # Adjacency list: adj[u] = list of (v, capacity, flow, rev_index)
        self.adj: List[List[List]] = [[] for _ in range(n_vertices)]

    def add_edge(self, u: int, v: int, capacity: float):
        """Add directed edge u->v with given capacity."""
        # Forward edge
        self.adj[u].append([v, capacity, 0.0, len(self.adj[v])])
        # Reverse edge (for residual graph)
        self.adj[v].append([u, 0.0, 0.0, len(self.adj[u]) - 1])

    def _bfs_path(self, source: int, sink: int) -> Optional[List[Tuple[int, int]]]:
        """BFS to find augmenting path in residual graph."""
        visited = [False] * self.n
        visited[source] = True
        parent = [(-1, -1)] * self.n  # (node, edge_index)
        queue = deque([source])

        while queue:
            u = queue.popleft()
            for i, (v, cap, flow, _) in enumerate(self.adj[u]):
                if not visited[v] and cap - flow > 1e-12:
                    visited[v] = True
                    parent[v] = (u, i)
                    if v == sink:
                        # Reconstruct path
                        path = []
                        node = sink
                        while node != source:
                            p_node, p_edge = parent[node]
                            path.append((p_node, p_edge))
                            node = p_node
                        return list(reversed(path))
                    queue.append(v)
        return None

    def reset_flow(self):
        """Reset all flows to zero."""
        for u in range(self.n):
            for edge in self.adj[u]:
                edge[2] = 0.0


# ===================================================================
# Edmonds-Karp (BFS-based Ford-Fulkerson)
# ===================================================================

def edmonds_karp(network: FlowNetwork, source: int, sink: int) -> float:
    """
    Edmonds-Karp algorithm for maximum flow.

    Time complexity: O(V * E^2)

    Parameters
    ----------
    network : FlowNetwork
    source, sink : int

    Returns
    -------
    max_flow : float
    """
    network.reset_flow()
    max_flow = 0.0

    while True:
        path = network._bfs_path(source, sink)
        if path is None:
            break

        # Find bottleneck
        bottleneck = float('inf')
        for u, edge_idx in path:
            edge = network.adj[u][edge_idx]
            bottleneck = min(bottleneck, edge[1] - edge[2])

        # Update flow along path
        for u, edge_idx in path:
            edge = network.adj[u][edge_idx]
            edge[2] += bottleneck
            # Update reverse edge
            v = edge[0]
            rev_idx = edge[3]
            network.adj[v][rev_idx][2] -= bottleneck

        max_flow += bottleneck

    return max_flow


# ===================================================================
# Dinic's Algorithm (faster max-flow)
# ===================================================================

def _dinic_bfs(network: FlowNetwork, source: int, sink: int,
               level: List[int]) -> bool:
    """Build level graph via BFS."""
    for i in range(network.n):
        level[i] = -1
    level[source] = 0
    queue = deque([source])

    while queue:
        u = queue.popleft()
        for v, cap, flow, _ in network.adj[u]:
            if level[v] == -1 and cap - flow > 1e-12:
                level[v] = level[u] + 1
                queue.append(v)

    return level[sink] != -1


def _dinic_dfs(network: FlowNetwork, u: int, sink: int,
               pushed: float, level: List[int],
               iter_ptr: List[int]) -> float:
    """DFS to find blocking flow."""
    if u == sink:
        return pushed

    while iter_ptr[u] < len(network.adj[u]):
        edge = network.adj[u][iter_ptr[u]]
        v, cap, flow, rev_idx = edge
        if level[v] == level[u] + 1 and cap - flow > 1e-12:
            d = _dinic_dfs(network, v, sink,
                           min(pushed, cap - flow), level, iter_ptr)
            if d > 1e-12:
                edge[2] += d
                network.adj[v][rev_idx][2] -= d
                return d
        iter_ptr[u] += 1

    return 0.0


def dinic(network: FlowNetwork, source: int, sink: int) -> float:
    """
    Dinic's algorithm for maximum flow.

    Time complexity: O(V^2 * E)

    Parameters
    ----------
    network : FlowNetwork
    source, sink : int

    Returns
    -------
    max_flow : float
    """
    network.reset_flow()
    max_flow = 0.0
    level = [0] * network.n

    while _dinic_bfs(network, source, sink, level):
        iter_ptr = [0] * network.n
        while True:
            f = _dinic_dfs(network, source, sink, float('inf'),
                           level, iter_ptr)
            if f < 1e-12:
                break
            max_flow += f

    return max_flow


# ===================================================================
# Min-Cut (from max-flow)
# ===================================================================

def min_cut(network: FlowNetwork, source: int, sink: int) -> Tuple[float, Set[int], Set[int]]:
    """
    Compute minimum cut using max-flow.

    Returns (cut_value, S_set, T_set) where S contains source.
    """
    flow_value = edmonds_karp(network, source, sink)

    # BFS on residual graph to find S
    visited = set()
    queue = deque([source])
    visited.add(source)

    while queue:
        u = queue.popleft()
        for v, cap, flow, _ in network.adj[u]:
            if v not in visited and cap - flow > 1e-12:
                visited.add(v)
                queue.append(v)

    S = visited
    T = set(range(network.n)) - S
    return flow_value, S, T


# ===================================================================
# Min-Cost Max-Flow (Bellman-Ford based)
# ===================================================================

class CostFlowNetwork:
    """Network with both capacity and cost on edges."""

    def __init__(self, n_vertices: int):
        self.n = n_vertices
        # adj[u] = list of [v, capacity, cost, flow, rev_index]
        self.adj: List[List[List]] = [[] for _ in range(n_vertices)]

    def add_edge(self, u: int, v: int, capacity: float, cost: float):
        self.adj[u].append([v, capacity, cost, 0.0, len(self.adj[v])])
        self.adj[v].append([u, 0.0, -cost, 0.0, len(self.adj[u]) - 1])


def min_cost_max_flow(network: CostFlowNetwork, source: int,
                      sink: int) -> Tuple[float, float]:
    """
    Successive shortest path algorithm for min-cost max-flow.

    Returns (max_flow, min_cost).
    """
    n = network.n
    total_flow = 0.0
    total_cost = 0.0

    while True:
        # Bellman-Ford to find shortest path by cost in residual graph
        dist = [float('inf')] * n
        dist[source] = 0.0
        in_queue = [False] * n
        parent = [(-1, -1)] * n  # (node, edge_index)
        queue = deque([source])
        in_queue[source] = True

        while queue:
            u = queue.popleft()
            in_queue[u] = False
            for i, (v, cap, cost, flow, _) in enumerate(network.adj[u]):
                if cap - flow > 1e-12 and dist[u] + cost < dist[v] - 1e-12:
                    dist[v] = dist[u] + cost
                    parent[v] = (u, i)
                    if not in_queue[v]:
                        queue.append(v)
                        in_queue[v] = True

        if dist[sink] == float('inf'):
            break

        # Find bottleneck
        bottleneck = float('inf')
        node = sink
        while node != source:
            p_node, p_edge = parent[node]
            edge = network.adj[p_node][p_edge]
            bottleneck = min(bottleneck, edge[1] - edge[3])
            node = p_node

        # Update flow
        node = sink
        while node != source:
            p_node, p_edge = parent[node]
            edge = network.adj[p_node][p_edge]
            edge[3] += bottleneck
            rev_edge = network.adj[edge[0]][edge[4]]
            rev_edge[3] -= bottleneck
            node = p_node

        total_flow += bottleneck
        total_cost += bottleneck * dist[sink]

    return total_flow, total_cost


# ===================================================================
# Hungarian Algorithm (Bipartite Matching / Assignment)
# ===================================================================

def hungarian(cost_matrix: np.ndarray) -> Tuple[np.ndarray, float]:
    """
    Hungarian algorithm for the assignment problem.

    Finds minimum-cost perfect matching in a bipartite graph.

    Parameters
    ----------
    cost_matrix : ndarray, shape (n, n)
        Cost of assigning worker i to job j.

    Returns
    -------
    assignment : ndarray of int
        assignment[i] = j means worker i assigned to job j
    total_cost : float
    """
    C = np.array(cost_matrix, dtype=float)
    n = C.shape[0]
    assert C.shape[0] == C.shape[1], "Cost matrix must be square"

    # Step 1: Subtract row minimums
    C -= C.min(axis=1, keepdims=True)
    # Step 2: Subtract column minimums
    C -= C.min(axis=0, keepdims=True)

    # Iterative augmentation
    row_match = np.full(n, -1, dtype=int)
    col_match = np.full(n, -1, dtype=int)

    for _ in range(n * n + 1):
        # Try to find augmenting paths
        matched = _hungarian_augment(C, row_match, col_match, n)
        if matched == n:
            break

        # Find minimum uncovered value and adjust
        row_covered = row_match >= 0
        col_covered = np.zeros(n, dtype=bool)

        # Mark columns covered by matched rows
        for i in range(n):
            if row_match[i] >= 0:
                col_covered[row_match[i]] = True

        # Find uncovered zeros and adjust
        min_val = float('inf')
        for i in range(n):
            for j in range(n):
                if not row_covered[i] and not col_covered[j]:
                    min_val = min(min_val, C[i, j])

        if min_val == float('inf') or min_val == 0:
            # Try augmenting again with current zeros
            break

        for i in range(n):
            for j in range(n):
                if not row_covered[i] and not col_covered[j]:
                    C[i, j] -= min_val
                elif row_covered[i] and col_covered[j]:
                    C[i, j] += min_val

    # Extract assignment
    assignment = row_match.copy()
    total_cost = sum(cost_matrix[i, assignment[i]] for i in range(n)
                     if assignment[i] >= 0)
    return assignment, total_cost


def _hungarian_augment(C: np.ndarray, row_match: np.ndarray,
                       col_match: np.ndarray, n: int) -> int:
    """Try to augment matching using BFS on zero-cost edges."""
    matched = 0
    for i in range(n):
        if row_match[i] >= 0:
            matched += 1
            continue
        # BFS from unmatched row i
        visited_cols = np.zeros(n, dtype=bool)
        parent = np.full(n, -1, dtype=int)
        queue = deque()

        # Add all zero-cost edges from row i
        for j in range(n):
            if abs(C[i, j]) < 1e-10:
                if not visited_cols[j]:
                    visited_cols[j] = True
                    parent[j] = i
                    if col_match[j] == -1:
                        # Found augmenting path
                        _augment_path(row_match, col_match, parent,
                                      col_match, j, i)
                        matched += 1
                        break
                    queue.append(j)
        else:
            # BFS continuation
            found = False
            while queue and not found:
                col = queue.popleft()
                row = col_match[col]
                for j in range(n):
                    if not visited_cols[j] and abs(C[row, j]) < 1e-10:
                        visited_cols[j] = True
                        parent[j] = row
                        if col_match[j] == -1:
                            _augment_path(row_match, col_match, parent,
                                          col_match, j, i)
                            matched += 1
                            found = True
                            break
                        queue.append(j)
            if found:
                continue

    return matched


def _augment_path(row_match, col_match, parent, col_match_arr, end_col, start_row):
    """Augment matching along the path."""
    j = end_col
    while True:
        i = parent[j]
        prev_j = row_match[i]
        row_match[i] = j
        col_match[j] = i
        if i == start_row:
            break
        j = prev_j


# ===================================================================
# Maximum Bipartite Matching (Hopcroft-Karp)
# ===================================================================

def hopcroft_karp(adj: List[List[int]], n_left: int,
                  n_right: int) -> List[Tuple[int, int]]:
    """
    Hopcroft-Karp algorithm for maximum bipartite matching.

    Parameters
    ----------
    adj : list of list of int
        adj[u] = list of right vertices that left vertex u connects to
    n_left, n_right : int

    Returns
    -------
    matching : list of (left, right) pairs
    """
    INF = float('inf')
    match_left = [-1] * n_left
    match_right = [-1] * n_right
    dist = [0.0] * n_left

    def bfs():
        queue = deque()
        for u in range(n_left):
            if match_left[u] == -1:
                dist[u] = 0
                queue.append(u)
            else:
                dist[u] = INF

        found = False
        while queue:
            u = queue.popleft()
            for v in adj[u]:
                w = match_right[v]
                if w == -1:
                    found = True
                elif dist[w] == INF:
                    dist[w] = dist[u] + 1
                    queue.append(w)
        return found

    def dfs(u):
        for v in adj[u]:
            w = match_right[v]
            if w == -1 or (dist[w] == dist[u] + 1 and dfs(w)):
                match_left[u] = v
                match_right[v] = u
                return True
        dist[u] = INF
        return False

    while bfs():
        for u in range(n_left):
            if match_left[u] == -1:
                dfs(u)

    return [(u, match_left[u]) for u in range(n_left) if match_left[u] != -1]


# ===================================================================
# Spectral Graph Analysis
# ===================================================================

def laplacian_matrix(adj_matrix: np.ndarray) -> np.ndarray:
    """Compute the graph Laplacian L = D - A."""
    A = np.asarray(adj_matrix, dtype=float)
    D = np.diag(A.sum(axis=1))
    return D - A


def normalized_laplacian(adj_matrix: np.ndarray) -> np.ndarray:
    """Compute the normalized Laplacian L_norm = D^{-1/2} L D^{-1/2}."""
    A = np.asarray(adj_matrix, dtype=float)
    d = A.sum(axis=1)
    d_inv_sqrt = np.zeros_like(d)
    mask = d > 1e-12
    d_inv_sqrt[mask] = 1.0 / np.sqrt(d[mask])
    D_inv_sqrt = np.diag(d_inv_sqrt)
    L = laplacian_matrix(A)
    return D_inv_sqrt @ L @ D_inv_sqrt


def spectral_clustering(adj_matrix: np.ndarray, k: int = 2) -> np.ndarray:
    """
    Spectral clustering using the normalized Laplacian.

    Parameters
    ----------
    adj_matrix : ndarray
        Adjacency/similarity matrix
    k : int
        Number of clusters

    Returns
    -------
    labels : ndarray of int
    """
    L_norm = normalized_laplacian(adj_matrix)
    eigenvalues, eigenvectors = np.linalg.eigh(L_norm)

    # Take the k smallest eigenvectors (skip the trivial one)
    V = eigenvectors[:, :k]

    # Normalize rows
    norms = np.linalg.norm(V, axis=1, keepdims=True)
    norms[norms < 1e-12] = 1.0
    V = V / norms

    # K-means clustering on the embedded points
    labels = _simple_kmeans(V, k)
    return labels


def _simple_kmeans(X: np.ndarray, k: int, max_iter: int = 100) -> np.ndarray:
    """Simple k-means clustering."""
    n = X.shape[0]
    # Initialize centroids randomly
    rng = np.random.RandomState(42)
    indices = rng.choice(n, k, replace=False)
    centroids = X[indices].copy()

    labels = np.zeros(n, dtype=int)

    for _ in range(max_iter):
        # Assign
        for i in range(n):
            dists = np.linalg.norm(X[i] - centroids, axis=1)
            labels[i] = np.argmin(dists)

        # Update centroids
        new_centroids = np.zeros_like(centroids)
        counts = np.zeros(k)
        for i in range(n):
            new_centroids[labels[i]] += X[i]
            counts[labels[i]] += 1

        for c in range(k):
            if counts[c] > 0:
                new_centroids[c] /= counts[c]
            else:
                new_centroids[c] = centroids[c]

        if np.allclose(centroids, new_centroids):
            break
        centroids = new_centroids

    return labels


def algebraic_connectivity(adj_matrix: np.ndarray) -> float:
    """
    Compute the algebraic connectivity (Fiedler value) = second smallest
    eigenvalue of the Laplacian.
    """
    L = laplacian_matrix(adj_matrix)
    eigenvalues = np.sort(np.linalg.eigvalsh(L))
    if len(eigenvalues) < 2:
        return 0.0
    return float(eigenvalues[1])


def fiedler_vector(adj_matrix: np.ndarray) -> np.ndarray:
    """Compute the Fiedler vector (eigenvector of second smallest eigenvalue)."""
    L = laplacian_matrix(adj_matrix)
    eigenvalues, eigenvectors = np.linalg.eigh(L)
    idx = np.argsort(eigenvalues)
    return eigenvectors[:, idx[1]]


# ===================================================================
# Graph Partitioning
# ===================================================================

def spectral_bisection(adj_matrix: np.ndarray) -> Tuple[List[int], List[int]]:
    """
    Partition graph into two parts using the Fiedler vector.

    Returns (part_A, part_B) as lists of vertex indices.
    """
    fv = fiedler_vector(adj_matrix)
    part_A = [i for i in range(len(fv)) if fv[i] <= 0]
    part_B = [i for i in range(len(fv)) if fv[i] > 0]
    return part_A, part_B


def kernighan_lin(adj_matrix: np.ndarray,
                  partition: Optional[Tuple[Set[int], Set[int]]] = None) -> Tuple[Set[int], Set[int], float]:
    """
    Kernighan-Lin algorithm for graph bisection refinement.

    Parameters
    ----------
    adj_matrix : ndarray
    partition : optional initial partition

    Returns
    -------
    (A, B, cut_value)
    """
    A_mat = np.asarray(adj_matrix, dtype=float)
    n = A_mat.shape[0]

    if partition is None:
        indices = list(range(n))
        A = set(indices[:n // 2])
        B = set(indices[n // 2:])
    else:
        A, B = set(partition[0]), set(partition[1])

    def cut_value(A_set, B_set):
        val = 0.0
        for u in A_set:
            for v in B_set:
                val += A_mat[u, v]
        return val

    improved = True
    while improved:
        improved = False
        locked = set()
        best_gain_total = 0.0
        best_swaps = []
        gains_history = []
        swaps_history = []

        A_temp = set(A)
        B_temp = set(B)

        for _ in range(min(len(A_temp), len(B_temp))):
            best_gain = -float('inf')
            best_a, best_b = -1, -1

            for a in A_temp:
                if a in locked:
                    continue
                for b in B_temp:
                    if b in locked:
                        continue
                    # Compute gain of swapping a and b
                    d_a = sum(A_mat[a, v] for v in B_temp) - sum(A_mat[a, v] for v in A_temp if v != a)
                    d_b = sum(A_mat[b, v] for v in A_temp) - sum(A_mat[b, v] for v in B_temp if v != b)
                    gain = d_a + d_b - 2 * A_mat[a, b]
                    if gain > best_gain:
                        best_gain = gain
                        best_a, best_b = a, b

            if best_a == -1:
                break

            locked.add(best_a)
            locked.add(best_b)
            A_temp.remove(best_a)
            A_temp.add(best_b)
            B_temp.remove(best_b)
            B_temp.add(best_a)

            gains_history.append(best_gain)
            swaps_history.append((best_a, best_b))

        # Find best prefix of swaps
        if gains_history:
            cumulative = np.cumsum(gains_history)
            k_best = np.argmax(cumulative)
            if cumulative[k_best] > 1e-10:
                improved = True
                for i in range(k_best + 1):
                    a, b = swaps_history[i]
                    A.discard(a)
                    A.add(b)
                    B.discard(b)
                    B.add(a)

    return A, B, cut_value(A, B)


# ===================================================================
# PageRank
# ===================================================================

def pagerank(adj_matrix: np.ndarray, damping: float = 0.85,
             max_iter: int = 100, tol: float = 1e-8) -> np.ndarray:
    """
    Compute PageRank scores.

    Parameters
    ----------
    adj_matrix : ndarray
        Adjacency matrix (can be weighted)
    damping : float
        Damping factor (typically 0.85)
    max_iter : int
    tol : float

    Returns
    -------
    scores : ndarray
    """
    A = np.asarray(adj_matrix, dtype=float)
    n = A.shape[0]

    # Normalize columns (transition matrix)
    col_sums = A.sum(axis=0)
    col_sums[col_sums == 0] = 1.0
    M = A / col_sums

    # Power iteration
    r = np.ones(n) / n
    for _ in range(max_iter):
        r_new = damping * M @ r + (1 - damping) / n
        if np.linalg.norm(r_new - r) < tol:
            break
        r = r_new

    return r / r.sum()


# ===================================================================
# Graph Centrality Measures
# ===================================================================

def betweenness_centrality(adj_matrix: np.ndarray) -> np.ndarray:
    """
    Compute betweenness centrality for all vertices using Brandes' algorithm.
    """
    A = np.asarray(adj_matrix, dtype=float)
    n = A.shape[0]
    centrality = np.zeros(n)

    for s in range(n):
        # BFS from s
        S = []  # stack of vertices in order of discovery
        P = [[] for _ in range(n)]  # predecessors
        sigma = np.zeros(n)
        sigma[s] = 1.0
        d = np.full(n, -1)
        d[s] = 0
        queue = deque([s])

        while queue:
            v = queue.popleft()
            S.append(v)
            for w in range(n):
                if A[v, w] > 0:
                    if d[w] < 0:
                        d[w] = d[v] + 1
                        queue.append(w)
                    if d[w] == d[v] + 1:
                        sigma[w] += sigma[v]
                        P[w].append(v)

        # Back-propagation
        delta = np.zeros(n)
        while S:
            w = S.pop()
            for v in P[w]:
                delta[v] += (sigma[v] / sigma[w]) * (1 + delta[w])
            if w != s:
                centrality[w] += delta[w]

    # Normalize
    if n > 2:
        centrality /= ((n - 1) * (n - 2))

    return centrality


def closeness_centrality(adj_matrix: np.ndarray) -> np.ndarray:
    """Compute closeness centrality for all vertices."""
    A = np.asarray(adj_matrix, dtype=float)
    n = A.shape[0]
    centrality = np.zeros(n)

    for s in range(n):
        # BFS shortest paths
        dist = np.full(n, -1)
        dist[s] = 0
        queue = deque([s])
        while queue:
            v = queue.popleft()
            for w in range(n):
                if A[v, w] > 0 and dist[w] < 0:
                    dist[w] = dist[v] + 1
                    queue.append(w)

        reachable = dist[dist >= 0]
        if len(reachable) > 1:
            centrality[s] = (len(reachable) - 1) / reachable.sum()

    return centrality


def eigenvector_centrality(adj_matrix: np.ndarray, max_iter: int = 100,
                           tol: float = 1e-8) -> np.ndarray:
    """Compute eigenvector centrality via power iteration."""
    A = np.asarray(adj_matrix, dtype=float)
    n = A.shape[0]
    x = np.ones(n) / n

    for _ in range(max_iter):
        x_new = A @ x
        norm = np.linalg.norm(x_new)
        if norm < 1e-15:
            break
        x_new /= norm
        if np.linalg.norm(x_new - x) < tol:
            break
        x = x_new

    return x
