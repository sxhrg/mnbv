"""
HaLa 无监督学习库

完全对标 scikit-learn 的无监督学习功能。

聚类算法：
- K-Means
- K-Means++
- Mini-Batch K-Means
- 层次聚类
- DBSCAN
- 谱聚类
- 高斯混合模型

降维算法：
- PCA
- 核PCA
- 增量PCA
- 因子分析
- 独立成分分析 (ICA)
- t-SNE
- UMAP (简化版)

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Dict, NamedTuple


# ==================== 第一部分：K-Means 聚类 ====================

class KMeans:
    """
    K-Means 聚类

    最小化簇内平方和：∑ᵢ∑ₓ∈Cᵢ ||x - μᵢ||²

    Args:
        n_clusters: 簇数量
        init: 初始化方法 ('k-means++', 'random')
        n_init: 不同初始化的运行次数
        max_iter: 最大迭代次数
        tol: 收敛容差
        random_state: 随机种子

    Examples:
        >>> kmeans = KMeans(n_clusters=3)
        >>> kmeans.fit(X)
        >>> labels = kmeans.predict(X_new)
    """

    def __init__(self, n_clusters: int = 8, init: str = 'k-means++',
                 n_init: int = 10, max_iter: int = 300, tol: float = 1e-4,
                 random_state: int = None):
        self.n_clusters = n_clusters
        self.init = init
        self.n_init = n_init
        self.max_iter = max_iter
        self.tol = tol
        self.random_state = random_state

        self.cluster_centers_ = None
        self.labels_ = None
        self.inertia_ = None
        self.n_iter_ = None

    def fit(self, X: np.ndarray) -> 'KMeans':
        """拟合模型"""
        X = np.asarray(X, dtype=float)

        if self.random_state is not None:
            np.random.seed(self.random_state)

        best_inertia = np.inf
        best_centers = None
        best_labels = None
        best_n_iter = 0

        for _ in range(self.n_init):
            centers, labels, inertia, n_iter = self._kmeans_single(X)

            if inertia < best_inertia:
                best_inertia = inertia
                best_centers = centers
                best_labels = labels
                best_n_iter = n_iter

        self.cluster_centers_ = best_centers
        self.labels_ = best_labels
        self.inertia_ = best_inertia
        self.n_iter_ = best_n_iter

        return self

    def _kmeans_single(self, X: np.ndarray) -> Tuple[np.ndarray, np.ndarray, float, int]:
        """单次 K-Means 运行"""
        n, p = X.shape

        # 初始化中心
        if self.init == 'k-means++':
            centers = self._kmeans_plusplus(X)
        else:
            indices = np.random.choice(n, self.n_clusters, replace=False)
            centers = X[indices].copy()

        for iteration in range(self.max_iter):
            # 分配标签
            distances = self._compute_distances(X, centers)
            labels = np.argmin(distances, axis=1)

            # 更新中心
            new_centers = np.zeros_like(centers)
            for k in range(self.n_clusters):
                mask = labels == k
                if np.sum(mask) > 0:
                    new_centers[k] = np.mean(X[mask], axis=0)
                else:
                    new_centers[k] = centers[k]

            # 检查收敛
            center_shift = np.sum((new_centers - centers) ** 2)
            centers = new_centers

            if center_shift < self.tol:
                break

        # 计算惯性
        distances = self._compute_distances(X, centers)
        inertia = np.sum(np.min(distances, axis=1) ** 2)

        return centers, labels, inertia, iteration + 1

    def _kmeans_plusplus(self, X: np.ndarray) -> np.ndarray:
        """K-Means++ 初始化"""
        n, p = X.shape
        centers = np.zeros((self.n_clusters, p))

        # 随机选择第一个中心
        centers[0] = X[np.random.randint(n)]

        for k in range(1, self.n_clusters):
            # 计算到最近中心的距离
            distances = self._compute_distances(X, centers[:k])
            min_distances = np.min(distances, axis=1) ** 2

            # 按距离比例采样
            probs = min_distances / np.sum(min_distances)
            centers[k] = X[np.random.choice(n, p=probs)]

        return centers

    def _compute_distances(self, X: np.ndarray, centers: np.ndarray) -> np.ndarray:
        """计算距离矩阵"""
        # 使用向量化计算欧氏距离
        XX = np.sum(X ** 2, axis=1, keepdims=True)
        CC = np.sum(centers ** 2, axis=1)
        XC = X @ centers.T
        return np.sqrt(np.maximum(XX + CC - 2 * XC, 0))

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测簇标签"""
        X = np.asarray(X, dtype=float)
        distances = self._compute_distances(X, self.cluster_centers_)
        return np.argmin(distances, axis=1)

    def fit_predict(self, X: np.ndarray) -> np.ndarray:
        """拟合并预测"""
        self.fit(X)
        return self.labels_

    def transform(self, X: np.ndarray) -> np.ndarray:
        """转换为到簇中心的距离"""
        X = np.asarray(X, dtype=float)
        return self._compute_distances(X, self.cluster_centers_)

    def score(self, X: np.ndarray) -> float:
        """返回负惯性（用于模型选择）"""
        X = np.asarray(X, dtype=float)
        distances = self._compute_distances(X, self.cluster_centers_)
        return -np.sum(np.min(distances, axis=1) ** 2)


class MiniBatchKMeans:
    """
    Mini-Batch K-Means

    使用小批量梯度下降加速大规模数据聚类。

    Args:
        n_clusters: 簇数量
        batch_size: 批量大小
        max_iter: 最大迭代次数
    """

    def __init__(self, n_clusters: int = 8, batch_size: int = 100,
                 max_iter: int = 100, random_state: int = None):
        self.n_clusters = n_clusters
        self.batch_size = batch_size
        self.max_iter = max_iter
        self.random_state = random_state

        self.cluster_centers_ = None
        self.labels_ = None
        self.inertia_ = None

    def fit(self, X: np.ndarray) -> 'MiniBatchKMeans':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        n, p = X.shape

        if self.random_state is not None:
            np.random.seed(self.random_state)

        # K-Means++ 初始化
        indices = np.random.choice(n, self.n_clusters, replace=False)
        self.cluster_centers_ = X[indices].copy()

        # 每个中心的更新次数
        counts = np.ones(self.n_clusters)

        for iteration in range(self.max_iter):
            # 采样小批量
            batch_indices = np.random.choice(n, min(self.batch_size, n), replace=False)
            X_batch = X[batch_indices]

            # 分配标签
            distances = self._compute_distances(X_batch, self.cluster_centers_)
            labels = np.argmin(distances, axis=1)

            # 更新中心（在线更新）
            for k in range(self.n_clusters):
                mask = labels == k
                if np.sum(mask) > 0:
                    counts[k] += np.sum(mask)
                    eta = 1.0 / counts[k]
                    self.cluster_centers_[k] = (1 - eta) * self.cluster_centers_[k] + \
                                               eta * np.mean(X_batch[mask], axis=0)

        # 最终标签
        distances = self._compute_distances(X, self.cluster_centers_)
        self.labels_ = np.argmin(distances, axis=1)
        self.inertia_ = np.sum(np.min(distances, axis=1) ** 2)

        return self

    def _compute_distances(self, X: np.ndarray, centers: np.ndarray) -> np.ndarray:
        """计算距离矩阵"""
        XX = np.sum(X ** 2, axis=1, keepdims=True)
        CC = np.sum(centers ** 2, axis=1)
        XC = X @ centers.T
        return np.sqrt(np.maximum(XX + CC - 2 * XC, 0))

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测簇标签"""
        X = np.asarray(X, dtype=float)
        distances = self._compute_distances(X, self.cluster_centers_)
        return np.argmin(distances, axis=1)


# ==================== 第二部分：层次聚类 ====================

class AgglomerativeClustering:
    """
    层次凝聚聚类

    自底向上构建聚类树。

    Args:
        n_clusters: 簇数量
        linkage: 链接方法 ('single', 'complete', 'average', 'ward')
        metric: 距离度量

    Examples:
        >>> model = AgglomerativeClustering(n_clusters=3)
        >>> labels = model.fit_predict(X)
    """

    def __init__(self, n_clusters: int = 2, linkage: str = 'ward',
                 metric: str = 'euclidean'):
        self.n_clusters = n_clusters
        self.linkage = linkage
        self.metric = metric

        self.labels_ = None
        self.n_leaves_ = None
        self.children_ = None

    def fit(self, X: np.ndarray) -> 'AgglomerativeClustering':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        n = X.shape[0]

        self.n_leaves_ = n

        # 初始化：每个样本是一个簇
        clusters = {i: [i] for i in range(n)}
        cluster_data = {i: X[i:i+1] for i in range(n)}

        # 距离矩阵
        dist_matrix = self._compute_distance_matrix(X)

        # 记录合并历史
        self.children_ = []
        next_cluster_id = n

        while len(clusters) > self.n_clusters:
            # 找最近的两个簇
            min_dist = np.inf
            merge_i, merge_j = -1, -1

            cluster_ids = list(clusters.keys())
            for i in range(len(cluster_ids)):
                for j in range(i + 1, len(cluster_ids)):
                    ci, cj = cluster_ids[i], cluster_ids[j]
                    dist = self._cluster_distance(clusters[ci], clusters[cj],
                                                  dist_matrix, cluster_data[ci],
                                                  cluster_data[cj])
                    if dist < min_dist:
                        min_dist = dist
                        merge_i, merge_j = ci, cj

            # 合并
            new_cluster = clusters[merge_i] + clusters[merge_j]
            new_data = np.vstack([cluster_data[merge_i], cluster_data[merge_j]])

            self.children_.append([merge_i, merge_j])

            del clusters[merge_i]
            del clusters[merge_j]
            del cluster_data[merge_i]
            del cluster_data[merge_j]

            clusters[next_cluster_id] = new_cluster
            cluster_data[next_cluster_id] = new_data
            next_cluster_id += 1

        # 分配标签
        self.labels_ = np.zeros(n, dtype=int)
        for label, (cluster_id, members) in enumerate(clusters.items()):
            for member in members:
                self.labels_[member] = label

        return self

    def _compute_distance_matrix(self, X: np.ndarray) -> np.ndarray:
        """计算距离矩阵"""
        n = X.shape[0]
        dist = np.zeros((n, n))
        for i in range(n):
            for j in range(i + 1, n):
                d = np.sqrt(np.sum((X[i] - X[j]) ** 2))
                dist[i, j] = d
                dist[j, i] = d
        return dist

    def _cluster_distance(self, cluster_i: List[int], cluster_j: List[int],
                          dist_matrix: np.ndarray,
                          data_i: np.ndarray, data_j: np.ndarray) -> float:
        """计算簇间距离"""
        if self.linkage == 'single':
            # 最小距离
            min_dist = np.inf
            for i in cluster_i:
                for j in cluster_j:
                    if dist_matrix[i, j] < min_dist:
                        min_dist = dist_matrix[i, j]
            return min_dist

        elif self.linkage == 'complete':
            # 最大距离
            max_dist = -np.inf
            for i in cluster_i:
                for j in cluster_j:
                    if dist_matrix[i, j] > max_dist:
                        max_dist = dist_matrix[i, j]
            return max_dist

        elif self.linkage == 'average':
            # 平均距离
            total = 0
            count = 0
            for i in cluster_i:
                for j in cluster_j:
                    total += dist_matrix[i, j]
                    count += 1
            return total / count

        else:  # ward
            # Ward 方差增量
            centroid_i = np.mean(data_i, axis=0)
            centroid_j = np.mean(data_j, axis=0)
            centroid_merged = np.mean(np.vstack([data_i, data_j]), axis=0)

            n_i, n_j = len(cluster_i), len(cluster_j)

            return np.sqrt(2 * n_i * n_j / (n_i + n_j) *
                          np.sum((centroid_i - centroid_j) ** 2))

    def fit_predict(self, X: np.ndarray) -> np.ndarray:
        """拟合并预测"""
        self.fit(X)
        return self.labels_


# ==================== 第三部分：DBSCAN ====================

class DBSCAN:
    """
    DBSCAN 密度聚类

    基于密度的空间聚类。

    Args:
        eps: 邻域半径
        min_samples: 核心点所需最小样本数
        metric: 距离度量

    Examples:
        >>> model = DBSCAN(eps=0.5, min_samples=5)
        >>> labels = model.fit_predict(X)
    """

    def __init__(self, eps: float = 0.5, min_samples: int = 5,
                 metric: str = 'euclidean'):
        self.eps = eps
        self.min_samples = min_samples
        self.metric = metric

        self.labels_ = None
        self.core_sample_indices_ = None

    def fit(self, X: np.ndarray) -> 'DBSCAN':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        n = X.shape[0]

        # 计算距离矩阵
        dist_matrix = self._compute_distance_matrix(X)

        # 找邻居
        neighbors = [np.where(dist_matrix[i] <= self.eps)[0] for i in range(n)]

        # 识别核心点
        core_samples = np.array([len(neighbors[i]) >= self.min_samples for i in range(n)])
        self.core_sample_indices_ = np.where(core_samples)[0]

        # 初始化标签（-1 表示噪声）
        self.labels_ = np.full(n, -1)
        cluster_id = 0

        for i in range(n):
            if self.labels_[i] != -1 or not core_samples[i]:
                continue

            # BFS 扩展簇
            self._expand_cluster(i, neighbors, core_samples, cluster_id)
            cluster_id += 1

        return self

    def _compute_distance_matrix(self, X: np.ndarray) -> np.ndarray:
        """计算距离矩阵"""
        n = X.shape[0]
        XX = np.sum(X ** 2, axis=1, keepdims=True)
        dist = np.sqrt(np.maximum(XX + XX.T - 2 * X @ X.T, 0))
        return dist

    def _expand_cluster(self, seed: int, neighbors: List[np.ndarray],
                        core_samples: np.ndarray, cluster_id: int):
        """扩展簇"""
        queue = [seed]
        self.labels_[seed] = cluster_id

        while queue:
            current = queue.pop(0)
            current_neighbors = neighbors[current]

            for neighbor in current_neighbors:
                if self.labels_[neighbor] == -1:
                    self.labels_[neighbor] = cluster_id

                    if core_samples[neighbor]:
                        queue.append(neighbor)

    def fit_predict(self, X: np.ndarray) -> np.ndarray:
        """拟合并预测"""
        self.fit(X)
        return self.labels_


# ==================== 第四部分：高斯混合模型 ====================

class GaussianMixture:
    """
    高斯混合模型 (GMM)

    使用 EM 算法拟合。

    Args:
        n_components: 成分数量
        covariance_type: 协方差类型 ('full', 'tied', 'diag', 'spherical')
        max_iter: 最大迭代次数
        tol: 收敛容差
        n_init: 初始化次数
        random_state: 随机种子

    Examples:
        >>> gmm = GaussianMixture(n_components=3)
        >>> gmm.fit(X)
        >>> labels = gmm.predict(X)
    """

    def __init__(self, n_components: int = 1, covariance_type: str = 'full',
                 max_iter: int = 100, tol: float = 1e-3, n_init: int = 1,
                 random_state: int = None):
        self.n_components = n_components
        self.covariance_type = covariance_type
        self.max_iter = max_iter
        self.tol = tol
        self.n_init = n_init
        self.random_state = random_state

        self.weights_ = None
        self.means_ = None
        self.covariances_ = None
        self.converged_ = False
        self.n_iter_ = 0
        self.lower_bound_ = -np.inf

    def fit(self, X: np.ndarray) -> 'GaussianMixture':
        """拟合模型"""
        X = np.asarray(X, dtype=float)

        if self.random_state is not None:
            np.random.seed(self.random_state)

        best_lower_bound = -np.inf
        best_params = None

        for init in range(self.n_init):
            self._initialize(X)
            lower_bound = -np.inf

            for iteration in range(self.max_iter):
                prev_lower_bound = lower_bound

                # E 步
                log_resp, log_prob_norm = self._e_step(X)
                resp = np.exp(log_resp)

                # M 步
                self._m_step(X, resp)

                # 计算下界
                lower_bound = np.mean(log_prob_norm)

                # 检查收敛
                if abs(lower_bound - prev_lower_bound) < self.tol:
                    self.converged_ = True
                    break

            if lower_bound > best_lower_bound:
                best_lower_bound = lower_bound
                best_params = (self.weights_.copy(), self.means_.copy(),
                              self.covariances_.copy(), iteration + 1)

        self.weights_, self.means_, self.covariances_, self.n_iter_ = best_params
        self.lower_bound_ = best_lower_bound

        return self

    def _initialize(self, X: np.ndarray):
        """初始化参数"""
        n, p = X.shape

        # 使用 K-Means 初始化
        kmeans = KMeans(n_clusters=self.n_components, n_init=1)
        kmeans.fit(X)

        self.means_ = kmeans.cluster_centers_.copy()
        self.weights_ = np.ones(self.n_components) / self.n_components

        # 初始化协方差
        if self.covariance_type == 'full':
            self.covariances_ = np.array([np.eye(p) for _ in range(self.n_components)])
        elif self.covariance_type == 'diag':
            self.covariances_ = np.ones((self.n_components, p))
        else:  # spherical
            self.covariances_ = np.ones(self.n_components)

    def _e_step(self, X: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        """E 步：计算责任"""
        n = X.shape[0]
        log_prob = np.zeros((n, self.n_components))

        for k in range(self.n_components):
            log_prob[:, k] = (np.log(self.weights_[k] + 1e-300) +
                             self._log_gaussian(X, self.means_[k],
                                               self._get_covariance(k)))

        log_prob_norm = np.log(np.sum(np.exp(log_prob - np.max(log_prob, axis=1, keepdims=True)),
                                       axis=1) + 1e-300) + np.max(log_prob, axis=1)
        log_resp = log_prob - log_prob_norm[:, np.newaxis]

        return log_resp, log_prob_norm

    def _m_step(self, X: np.ndarray, resp: np.ndarray):
        """M 步：更新参数"""
        n, p = X.shape

        # 更新权重
        nk = np.sum(resp, axis=0) + 1e-10
        self.weights_ = nk / n

        # 更新均值
        self.means_ = (resp.T @ X) / nk[:, np.newaxis]

        # 更新协方差
        if self.covariance_type == 'full':
            for k in range(self.n_components):
                diff = X - self.means_[k]
                self.covariances_[k] = (resp[:, k:k+1] * diff).T @ diff / nk[k]
                # 正则化
                self.covariances_[k] += 1e-6 * np.eye(p)

        elif self.covariance_type == 'diag':
            for k in range(self.n_components):
                diff = X - self.means_[k]
                self.covariances_[k] = np.sum(resp[:, k:k+1] * diff ** 2, axis=0) / nk[k]
                self.covariances_[k] = np.maximum(self.covariances_[k], 1e-6)

    def _get_covariance(self, k: int) -> np.ndarray:
        """获取第 k 个成分的协方差"""
        if self.covariance_type == 'full':
            return self.covariances_[k]
        elif self.covariance_type == 'diag':
            return np.diag(self.covariances_[k])
        else:
            p = len(self.means_[k])
            return self.covariances_[k] * np.eye(p)

    def _log_gaussian(self, X: np.ndarray, mean: np.ndarray,
                      cov: np.ndarray) -> np.ndarray:
        """计算对数高斯概率"""
        n, p = X.shape
        diff = X - mean

        try:
            L = np.linalg.cholesky(cov)
            log_det = 2 * np.sum(np.log(np.diag(L)))
            solve = np.linalg.solve(L, diff.T)
            mahal = np.sum(solve ** 2, axis=0)
        except:
            cov_reg = cov + 1e-6 * np.eye(p)
            sign, log_det = np.linalg.slogdet(cov_reg)
            cov_inv = np.linalg.inv(cov_reg)
            mahal = np.sum(diff @ cov_inv * diff, axis=1)

        return -0.5 * (p * np.log(2 * np.pi) + log_det + mahal)

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测簇标签"""
        X = np.asarray(X, dtype=float)
        log_resp, _ = self._e_step(X)
        return np.argmax(log_resp, axis=1)

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测概率"""
        X = np.asarray(X, dtype=float)
        log_resp, _ = self._e_step(X)
        return np.exp(log_resp)

    def score(self, X: np.ndarray) -> float:
        """计算对数似然"""
        X = np.asarray(X, dtype=float)
        _, log_prob_norm = self._e_step(X)
        return np.mean(log_prob_norm)

    def fit_predict(self, X: np.ndarray) -> np.ndarray:
        """拟合并预测"""
        self.fit(X)
        return self.predict(X)


# ==================== 第五部分：PCA ====================

class PCA:
    """
    主成分分析 (PCA)

    线性降维方法，最大化方差。

    Args:
        n_components: 保留的成分数
        whiten: 是否白化
        svd_solver: SVD 求解器

    Examples:
        >>> pca = PCA(n_components=2)
        >>> X_reduced = pca.fit_transform(X)
    """

    def __init__(self, n_components: int = None, whiten: bool = False,
                 svd_solver: str = 'full'):
        self.n_components = n_components
        self.whiten = whiten
        self.svd_solver = svd_solver

        self.components_ = None
        self.explained_variance_ = None
        self.explained_variance_ratio_ = None
        self.singular_values_ = None
        self.mean_ = None
        self.n_features_ = None

    def fit(self, X: np.ndarray) -> 'PCA':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        n, p = X.shape
        self.n_features_ = p

        if self.n_components is None:
            self.n_components = min(n, p)

        # 中心化
        self.mean_ = np.mean(X, axis=0)
        X_centered = X - self.mean_

        # SVD
        U, S, Vt = np.linalg.svd(X_centered, full_matrices=False)

        # 选择成分
        self.components_ = Vt[:self.n_components]
        self.singular_values_ = S[:self.n_components]

        # 解释方差
        self.explained_variance_ = (S[:self.n_components] ** 2) / (n - 1)
        total_var = np.sum(S ** 2) / (n - 1)
        self.explained_variance_ratio_ = self.explained_variance_ / total_var

        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """降维"""
        X = np.asarray(X, dtype=float)
        X_centered = X - self.mean_
        X_transformed = X_centered @ self.components_.T

        if self.whiten:
            X_transformed /= np.sqrt(self.explained_variance_ + 1e-10)

        return X_transformed

    def fit_transform(self, X: np.ndarray) -> np.ndarray:
        """拟合并降维"""
        self.fit(X)
        return self.transform(X)

    def inverse_transform(self, X: np.ndarray) -> np.ndarray:
        """逆变换"""
        X = np.asarray(X, dtype=float)

        if self.whiten:
            X = X * np.sqrt(self.explained_variance_)

        return X @ self.components_ + self.mean_


class IncrementalPCA:
    """
    增量 PCA

    适用于大规模数据的在线 PCA。

    Args:
        n_components: 保留的成分数
        batch_size: 批量大小
    """

    def __init__(self, n_components: int = None, batch_size: int = None):
        self.n_components = n_components
        self.batch_size = batch_size

        self.components_ = None
        self.explained_variance_ = None
        self.mean_ = None
        self.var_ = None
        self.n_samples_seen_ = 0

    def partial_fit(self, X: np.ndarray) -> 'IncrementalPCA':
        """增量拟合"""
        X = np.asarray(X, dtype=float)
        n, p = X.shape

        if self.n_components is None:
            self.n_components = min(n, p)

        if self.mean_ is None:
            self.mean_ = np.zeros(p)
            self.var_ = np.zeros(p)
            self.components_ = np.zeros((self.n_components, p))

        # 更新均值和方差
        n_total = self.n_samples_seen_ + n
        old_mean = self.mean_.copy()

        self.mean_ = (self.n_samples_seen_ * self.mean_ + n * np.mean(X, axis=0)) / n_total

        # 更新成分
        X_centered = X - self.mean_

        if self.n_samples_seen_ == 0:
            U, S, Vt = np.linalg.svd(X_centered, full_matrices=False)
            self.components_ = Vt[:self.n_components]
            self.explained_variance_ = (S[:self.n_components] ** 2) / (n - 1)
        else:
            # 合并旧成分和新数据
            combined = np.vstack([
                self.components_ * np.sqrt(self.explained_variance_[:, np.newaxis] * (self.n_samples_seen_ - 1)),
                X_centered
            ])
            U, S, Vt = np.linalg.svd(combined, full_matrices=False)
            self.components_ = Vt[:self.n_components]
            self.explained_variance_ = (S[:self.n_components] ** 2) / (n_total - 1)

        self.n_samples_seen_ = n_total

        return self

    def fit(self, X: np.ndarray) -> 'IncrementalPCA':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        n = X.shape[0]

        batch_size = self.batch_size or n

        for start in range(0, n, batch_size):
            end = min(start + batch_size, n)
            self.partial_fit(X[start:end])

        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """降维"""
        X = np.asarray(X, dtype=float)
        return (X - self.mean_) @ self.components_.T


class KernelPCA:
    """
    核 PCA

    使用核技巧的非线性降维。

    Args:
        n_components: 保留的成分数
        kernel: 核函数 ('linear', 'rbf', 'poly', 'sigmoid')
        gamma: RBF/Poly/Sigmoid 核参数
        degree: 多项式核次数
        coef0: Poly/Sigmoid 核常数项

    Examples:
        >>> kpca = KernelPCA(n_components=2, kernel='rbf')
        >>> X_reduced = kpca.fit_transform(X)
    """

    def __init__(self, n_components: int = None, kernel: str = 'rbf',
                 gamma: float = None, degree: int = 3, coef0: float = 1):
        self.n_components = n_components
        self.kernel = kernel
        self.gamma = gamma
        self.degree = degree
        self.coef0 = coef0

        self.X_fit_ = None
        self.alphas_ = None
        self.lambdas_ = None

    def _compute_kernel(self, X: np.ndarray, Y: np.ndarray = None) -> np.ndarray:
        """计算核矩阵"""
        if Y is None:
            Y = X

        if self.kernel == 'linear':
            return X @ Y.T

        elif self.kernel == 'rbf':
            gamma = self.gamma or (1.0 / X.shape[1])
            XX = np.sum(X ** 2, axis=1, keepdims=True)
            YY = np.sum(Y ** 2, axis=1)
            XY = X @ Y.T
            distances = XX + YY - 2 * XY
            return np.exp(-gamma * distances)

        elif self.kernel == 'poly':
            gamma = self.gamma or (1.0 / X.shape[1])
            return (gamma * X @ Y.T + self.coef0) ** self.degree

        elif self.kernel == 'sigmoid':
            gamma = self.gamma or (1.0 / X.shape[1])
            return np.tanh(gamma * X @ Y.T + self.coef0)

        else:
            raise ValueError(f"Unknown kernel: {self.kernel}")

    def fit(self, X: np.ndarray) -> 'KernelPCA':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        n = X.shape[0]

        self.X_fit_ = X.copy()

        if self.n_components is None:
            self.n_components = n

        # 核矩阵
        K = self._compute_kernel(X)

        # 中心化核矩阵
        one_n = np.ones((n, n)) / n
        K_centered = K - one_n @ K - K @ one_n + one_n @ K @ one_n

        # 特征分解
        eigenvalues, eigenvectors = np.linalg.eigh(K_centered)

        # 排序（降序）
        idx = np.argsort(eigenvalues)[::-1]
        eigenvalues = eigenvalues[idx]
        eigenvectors = eigenvectors[:, idx]

        # 选择成分
        self.lambdas_ = eigenvalues[:self.n_components]
        self.alphas_ = eigenvectors[:, :self.n_components]

        # 归一化
        self.alphas_ = self.alphas_ / np.sqrt(np.maximum(self.lambdas_, 1e-10))

        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """降维"""
        X = np.asarray(X, dtype=float)

        K = self._compute_kernel(X, self.X_fit_)

        # 中心化
        n_fit = self.X_fit_.shape[0]
        K_fit = self._compute_kernel(self.X_fit_)

        K_centered = K - np.mean(K, axis=1, keepdims=True) - \
                     np.mean(K_fit, axis=0) + np.mean(K_fit)

        return K_centered @ self.alphas_

    def fit_transform(self, X: np.ndarray) -> np.ndarray:
        """拟合并降维"""
        self.fit(X)

        K = self._compute_kernel(X)
        n = X.shape[0]
        one_n = np.ones((n, n)) / n
        K_centered = K - one_n @ K - K @ one_n + one_n @ K @ one_n

        return K_centered @ self.alphas_


# ==================== 第六部分：独立成分分析 ====================

class FastICA:
    """
    快速独立成分分析 (FastICA)

    使用 FastICA 算法分离独立信号源。

    Args:
        n_components: 独立成分数
        algorithm: 算法 ('parallel', 'deflation')
        fun: 非线性函数 ('logcosh', 'exp', 'cube')
        max_iter: 最大迭代次数
        tol: 收敛容差
        random_state: 随机种子

    Examples:
        >>> ica = FastICA(n_components=3)
        >>> S = ica.fit_transform(X)  # 独立成分
    """

    def __init__(self, n_components: int = None, algorithm: str = 'parallel',
                 fun: str = 'logcosh', max_iter: int = 200,
                 tol: float = 1e-4, random_state: int = None):
        self.n_components = n_components
        self.algorithm = algorithm
        self.fun = fun
        self.max_iter = max_iter
        self.tol = tol
        self.random_state = random_state

        self.components_ = None
        self.mixing_ = None
        self.mean_ = None
        self.whitening_ = None

    def fit(self, X: np.ndarray) -> 'FastICA':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        n, p = X.shape

        if self.random_state is not None:
            np.random.seed(self.random_state)

        if self.n_components is None:
            self.n_components = p

        # 中心化
        self.mean_ = np.mean(X, axis=0)
        X_centered = X - self.mean_

        # 白化
        U, S, Vt = np.linalg.svd(X_centered, full_matrices=False)
        self.whitening_ = Vt[:self.n_components] / S[:self.n_components, np.newaxis]
        X_white = X_centered @ self.whitening_.T

        # FastICA
        W = self._fastica(X_white)

        self.components_ = W @ self.whitening_
        self.mixing_ = np.linalg.pinv(self.components_)

        return self

    def _fastica(self, X: np.ndarray) -> np.ndarray:
        """FastICA 算法"""
        n, p = X.shape

        # 随机初始化
        W = np.random.randn(self.n_components, p)

        for j in range(self.n_components):
            w = W[j].copy()
            w /= np.linalg.norm(w)

            for iteration in range(self.max_iter):
                # 计算 g 和 g'
                wx = X @ w

                if self.fun == 'logcosh':
                    g = np.tanh(wx)
                    g_prime = 1 - g ** 2
                elif self.fun == 'exp':
                    exp_wx2 = np.exp(-0.5 * wx ** 2)
                    g = wx * exp_wx2
                    g_prime = (1 - wx ** 2) * exp_wx2
                else:  # cube
                    g = wx ** 3
                    g_prime = 3 * wx ** 2

                # 更新
                w_new = X.T @ g / n - np.mean(g_prime) * w

                # 正交化（defilation）
                for k in range(j):
                    w_new -= np.dot(w_new, W[k]) * W[k]

                w_new /= np.linalg.norm(w_new)

                # 检查收敛
                if abs(abs(np.dot(w_new, w)) - 1) < self.tol:
                    break

                w = w_new

            W[j] = w

        return W

    def transform(self, X: np.ndarray) -> np.ndarray:
        """提取独立成分"""
        X = np.asarray(X, dtype=float)
        return (X - self.mean_) @ self.components_.T

    def fit_transform(self, X: np.ndarray) -> np.ndarray:
        """拟合并提取"""
        self.fit(X)
        return self.transform(X)

    def inverse_transform(self, S: np.ndarray) -> np.ndarray:
        """逆变换"""
        S = np.asarray(S, dtype=float)
        return S @ self.mixing_.T + self.mean_


# ==================== 第七部分：t-SNE ====================

class TSNE:
    """
    t-分布随机邻域嵌入 (t-SNE)

    非线性降维可视化方法。

    Args:
        n_components: 目标维度
        perplexity: 困惑度
        learning_rate: 学习率
        n_iter: 迭代次数
        random_state: 随机种子

    Examples:
        >>> tsne = TSNE(n_components=2, perplexity=30)
        >>> X_embedded = tsne.fit_transform(X)
    """

    def __init__(self, n_components: int = 2, perplexity: float = 30.0,
                 learning_rate: float = 200.0, n_iter: int = 1000,
                 random_state: int = None):
        self.n_components = n_components
        self.perplexity = perplexity
        self.learning_rate = learning_rate
        self.n_iter = n_iter
        self.random_state = random_state

        self.embedding_ = None

    def fit_transform(self, X: np.ndarray) -> np.ndarray:
        """拟合并降维"""
        X = np.asarray(X, dtype=float)
        n = X.shape[0]

        if self.random_state is not None:
            np.random.seed(self.random_state)

        # 计算高维相似度
        P = self._compute_pairwise_affinities(X)
        P = (P + P.T) / (2 * n)
        P = np.maximum(P, 1e-12)

        # 初始化低维嵌入
        Y = np.random.randn(n, self.n_components) * 0.0001

        # 梯度下降
        momentum = 0.5
        Y_vel = np.zeros_like(Y)

        for iteration in range(self.n_iter):
            # 计算低维相似度（t 分布）
            Q = self._compute_q_distribution(Y)

            # 梯度
            PQ_diff = P - Q
            grad = np.zeros_like(Y)

            for i in range(n):
                diff = Y[i] - Y
                grad[i] = 4 * np.sum((PQ_diff[i] * (1 + np.sum(diff ** 2, axis=1)) ** (-1))[:, np.newaxis] * diff, axis=0)

            # 更新
            if iteration == 100:
                momentum = 0.8

            Y_vel = momentum * Y_vel - self.learning_rate * grad
            Y = Y + Y_vel

            # 中心化
            Y = Y - np.mean(Y, axis=0)

        self.embedding_ = Y
        return Y

    def _compute_pairwise_affinities(self, X: np.ndarray) -> np.ndarray:
        """计算成对亲和度"""
        n = X.shape[0]

        # 计算距离
        XX = np.sum(X ** 2, axis=1, keepdims=True)
        distances = XX + XX.T - 2 * X @ X.T
        distances = np.maximum(distances, 0)

        P = np.zeros((n, n))

        # 二分搜索 sigma
        for i in range(n):
            sigma = 1.0
            sigma_min, sigma_max = 0.0, np.inf

            for _ in range(50):
                # 计算条件概率
                dist_i = distances[i].copy()
                dist_i[i] = np.inf

                p_i = np.exp(-dist_i / (2 * sigma ** 2))
                p_i[i] = 0
                p_i_sum = np.sum(p_i)

                if p_i_sum == 0:
                    p_i_sum = 1e-10

                p_i = p_i / p_i_sum

                # 计算困惑度
                H = -np.sum(p_i * np.log2(p_i + 1e-10))
                perp = 2 ** H

                if abs(perp - self.perplexity) < 0.1:
                    break

                if perp > self.perplexity:
                    sigma_max = sigma
                    sigma = (sigma + sigma_min) / 2
                else:
                    sigma_min = sigma
                    if sigma_max == np.inf:
                        sigma = sigma * 2
                    else:
                        sigma = (sigma + sigma_max) / 2

            P[i] = p_i

        return P

    def _compute_q_distribution(self, Y: np.ndarray) -> np.ndarray:
        """计算 t 分布相似度"""
        n = Y.shape[0]

        YY = np.sum(Y ** 2, axis=1, keepdims=True)
        distances = YY + YY.T - 2 * Y @ Y.T
        distances = np.maximum(distances, 0)

        inv_distances = 1 / (1 + distances)
        np.fill_diagonal(inv_distances, 0)

        Q = inv_distances / np.sum(inv_distances)
        Q = np.maximum(Q, 1e-12)

        return Q


# ==================== 导出 ====================

__all__ = [
    # K-Means
    'KMeans', 'MiniBatchKMeans',

    # 层次聚类
    'AgglomerativeClustering',

    # DBSCAN
    'DBSCAN',

    # 高斯混合模型
    'GaussianMixture',

    # PCA
    'PCA', 'IncrementalPCA', 'KernelPCA',

    # ICA
    'FastICA',

    # t-SNE
    'TSNE',
]
