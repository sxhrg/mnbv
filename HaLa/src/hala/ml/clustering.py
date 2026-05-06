"""
HaLa 机器学习 - 聚类算法

提供各种聚类算法的纯 numpy 实现。
本模块作为便捷入口，汇总所有聚类相关算法。

包含：
- K-Means (KMeans)
- Mini-Batch K-Means (MiniBatchKMeans)
- 层次聚类 (AgglomerativeClustering)
- DBSCAN 密度聚类 (DBSCAN)
- OPTICS 聚类 (OPTICS)
- 谱聚类 (SpectralClustering)
- 高斯混合模型 (GaussianMixture)

所有实现均使用纯 numpy，无外部依赖。
"""

import numpy as np
from typing import Union, Optional, Tuple, List

# 从 unsupervised 模块导入已有聚类算法
from hala.ml.unsupervised import (
    KMeans,
    MiniBatchKMeans,
    AgglomerativeClustering,
    DBSCAN,
    GaussianMixture,
)


class OPTICS:
    """
    OPTICS 聚类（DBSCAN 的改进版）

    通过排序点来识别聚类结构，不需要预先指定 eps。

    Args:
        min_samples: 核心点所需最小样本数
        max_eps: 最大邻域半径
        cluster_method: 聚类提取方法 ('xi', 'dbscan')
        xi: xi 参数（用于 xi 方法）
        eps: 提取聚类时的 eps（用于 dbscan 方法）

    Examples:
        >>> model = OPTICS(min_samples=5)
        >>> labels = model.fit_predict(X)
    """

    def __init__(self, min_samples: int = 5, max_eps: float = np.inf,
                 cluster_method: str = 'dbscan', xi: float = 0.05,
                 eps: float = None):
        self.min_samples = min_samples
        self.max_eps = max_eps
        self.cluster_method = cluster_method
        self.xi = xi
        self.eps = eps

        self.labels_ = None
        self.reachability_ = None
        self.ordering_ = None
        self.core_distances_ = None

    def fit(self, X: np.ndarray) -> 'OPTICS':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        n = X.shape[0]

        # 计算距离矩阵
        dist_matrix = self._compute_distance_matrix(X)

        # 计算核心距离
        self.core_distances_ = np.full(n, np.inf)
        for i in range(n):
            sorted_dists = np.sort(dist_matrix[i])
            if self.min_samples <= n:
                cd = sorted_dists[self.min_samples - 1]
                if cd <= self.max_eps:
                    self.core_distances_[i] = cd

        # OPTICS 排序
        self.reachability_ = np.full(n, np.inf)
        self.ordering_ = np.zeros(n, dtype=int)
        processed = np.zeros(n, dtype=bool)

        # 从第一个未处理的点开始
        order_idx = 0
        for seed in range(n):
            if processed[seed]:
                continue

            processed[seed] = True
            self.ordering_[order_idx] = seed
            order_idx += 1

            if self.core_distances_[seed] < np.inf:
                # 更新邻居的可达距离
                seeds_list = []
                neighbors = np.where(dist_matrix[seed] <= self.max_eps)[0]

                for neighbor in neighbors:
                    if not processed[neighbor]:
                        new_reach = max(self.core_distances_[seed],
                                       dist_matrix[seed, neighbor])
                        if new_reach < self.reachability_[neighbor]:
                            self.reachability_[neighbor] = new_reach
                        seeds_list.append(neighbor)

                # 处理种子列表
                while seeds_list:
                    # 选择可达距离最小的
                    min_idx = min(seeds_list,
                                 key=lambda x: self.reachability_[x])
                    seeds_list.remove(min_idx)

                    if processed[min_idx]:
                        continue

                    processed[min_idx] = True
                    self.ordering_[order_idx] = min_idx
                    order_idx += 1

                    if self.core_distances_[min_idx] < np.inf:
                        neighbors = np.where(
                            dist_matrix[min_idx] <= self.max_eps)[0]
                        for neighbor in neighbors:
                            if not processed[neighbor]:
                                new_reach = max(
                                    self.core_distances_[min_idx],
                                    dist_matrix[min_idx, neighbor])
                                if new_reach < self.reachability_[neighbor]:
                                    self.reachability_[neighbor] = new_reach
                                if neighbor not in seeds_list:
                                    seeds_list.append(neighbor)

        # 提取聚类
        self._extract_clusters()

        return self

    def _compute_distance_matrix(self, X: np.ndarray) -> np.ndarray:
        """计算距离矩阵"""
        XX = np.sum(X ** 2, axis=1, keepdims=True)
        dist = np.sqrt(np.maximum(XX + XX.T - 2 * X @ X.T, 0))
        return dist

    def _extract_clusters(self):
        """从可达距离图中提取聚类"""
        n = len(self.ordering_)

        if self.cluster_method == 'dbscan':
            # 使用 eps 阈值提取
            eps = self.eps if self.eps is not None else np.median(
                self.reachability_[self.reachability_ < np.inf])

            self.labels_ = np.full(n, -1)
            cluster_id = 0

            for i in range(n):
                point = self.ordering_[i]
                if self.reachability_[point] > eps:
                    if self.core_distances_[point] <= eps:
                        cluster_id += 1
                        self.labels_[point] = cluster_id - 1
                    # else: 噪声点，保持 -1
                else:
                    self.labels_[point] = max(0, cluster_id - 1)
        else:
            # xi 方法（简化版）
            self.labels_ = np.full(n, -1)
            reachability_ordered = self.reachability_[self.ordering_]

            cluster_id = 0
            in_cluster = False

            for i in range(1, n):
                if reachability_ordered[i] < np.inf:
                    if not in_cluster:
                        if i > 0 and reachability_ordered[i] < reachability_ordered[i-1] * (1 - self.xi):
                            in_cluster = True
                            cluster_id += 1
                    else:
                        if reachability_ordered[i] > reachability_ordered[i-1] * (1 + self.xi):
                            in_cluster = False

                    if in_cluster:
                        self.labels_[self.ordering_[i]] = cluster_id - 1

    def fit_predict(self, X: np.ndarray) -> np.ndarray:
        """拟合并预测"""
        self.fit(X)
        return self.labels_


class SpectralClustering:
    """
    谱聚类

    使用图拉普拉斯矩阵的特征向量进行聚类。

    Args:
        n_clusters: 聚类数量
        affinity: 相似度计算方法 ('rbf', 'nearest_neighbors', 'precomputed')
        n_neighbors: 近邻数量（当 affinity='nearest_neighbors' 时）
        gamma: RBF 核参数
        random_state: 随机种子

    Examples:
        >>> model = SpectralClustering(n_clusters=3)
        >>> labels = model.fit_predict(X)
    """

    def __init__(self, n_clusters: int = 8, affinity: str = 'rbf',
                 n_neighbors: int = 10, gamma: float = 1.0,
                 random_state: int = None):
        self.n_clusters = n_clusters
        self.affinity = affinity
        self.n_neighbors = n_neighbors
        self.gamma = gamma
        self.random_state = random_state

        self.labels_ = None
        self.affinity_matrix_ = None

    def fit(self, X: np.ndarray) -> 'SpectralClustering':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        n = X.shape[0]

        if self.random_state is not None:
            np.random.seed(self.random_state)

        # 构建相似度矩阵
        if self.affinity == 'precomputed':
            W = X.copy()
        elif self.affinity == 'rbf':
            W = self._rbf_affinity(X)
        elif self.affinity == 'nearest_neighbors':
            W = self._knn_affinity(X)
        else:
            raise ValueError(f"未知相似度方法: {self.affinity}")

        self.affinity_matrix_ = W

        # 度矩阵
        D = np.diag(np.sum(W, axis=1))
        D_inv_sqrt = np.diag(1.0 / np.sqrt(np.sum(W, axis=1) + 1e-10))

        # 归一化拉普拉斯矩阵 L_sym = I - D^{-1/2} W D^{-1/2}
        L_sym = np.eye(n) - D_inv_sqrt @ W @ D_inv_sqrt

        # 特征分解
        eigenvalues, eigenvectors = np.linalg.eigh(L_sym)

        # 取最小的 k 个特征向量（跳过第一个零特征值）
        idx = np.argsort(eigenvalues)
        V = eigenvectors[:, idx[:self.n_clusters]]

        # 行归一化
        row_norms = np.sqrt(np.sum(V ** 2, axis=1, keepdims=True))
        row_norms = np.where(row_norms == 0, 1.0, row_norms)
        V_normalized = V / row_norms

        # 在特征空间中使用 K-Means 聚类
        kmeans = KMeans(n_clusters=self.n_clusters, n_init=10,
                       random_state=self.random_state)
        kmeans.fit(V_normalized)
        self.labels_ = kmeans.labels_

        return self

    def _rbf_affinity(self, X: np.ndarray) -> np.ndarray:
        """RBF 核相似度"""
        XX = np.sum(X ** 2, axis=1, keepdims=True)
        dist_sq = XX + XX.T - 2 * X @ X.T
        dist_sq = np.maximum(dist_sq, 0)
        return np.exp(-self.gamma * dist_sq)

    def _knn_affinity(self, X: np.ndarray) -> np.ndarray:
        """K 近邻相似度"""
        n = X.shape[0]
        XX = np.sum(X ** 2, axis=1, keepdims=True)
        dist = np.sqrt(np.maximum(XX + XX.T - 2 * X @ X.T, 0))

        W = np.zeros((n, n))
        for i in range(n):
            k_indices = np.argsort(dist[i])[:self.n_neighbors + 1]
            for j in k_indices:
                if j != i:
                    W[i, j] = 1.0
                    W[j, i] = 1.0  # 对称化

        return W

    def fit_predict(self, X: np.ndarray) -> np.ndarray:
        """拟合并预测"""
        self.fit(X)
        return self.labels_


__all__ = [
    # K-Means
    "KMeans",
    "MiniBatchKMeans",
    # 层次聚类
    "AgglomerativeClustering",
    # 密度聚类
    "DBSCAN",
    "OPTICS",
    # 谱聚类
    "SpectralClustering",
    # 高斯混合模型
    "GaussianMixture",
]
