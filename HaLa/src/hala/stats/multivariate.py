"""
HaLa 统计分析 - 多元统计

提供协方差分析、主成分分析、聚类分析等功能。
"""

import ctypes
from dataclasses import dataclass
from functools import lru_cache
from typing import Any, List, Optional, Tuple, Union

import numpy as np


_HALA_NATIVE_F64 = 1
_HALA_NATIVE_MAX_NDIM = 32


class _HalaArray(ctypes.Structure):
    pass


_HalaArrayPtr = ctypes.POINTER(_HalaArray)


_HalaArray._fields_ = [
    ("data", ctypes.c_void_p),
    ("shape", ctypes.c_int64 * _HALA_NATIVE_MAX_NDIM),
    ("strides", ctypes.c_int64 * _HALA_NATIVE_MAX_NDIM),
    ("ndim", ctypes.c_int32),
    ("size", ctypes.c_int64),
    ("dtype", ctypes.c_int32),
    ("refcount", ctypes.c_int32),
    ("flags", ctypes.c_uint32),
    ("base", _HalaArrayPtr),
]


def _configure_multivariate_native_bridge(lib: Any):
    if getattr(lib, "_hala_stats_multivariate_bridge_unavailable", False):
        return None
    if getattr(lib, "_hala_stats_multivariate_signatures_ready", False):
        return lib
    if not hasattr(lib, "hala_array_from_data") or not hasattr(lib, "hala_array_decref"):
        setattr(lib, "_hala_stats_multivariate_bridge_unavailable", True)
        return None

    try:
        lib.hala_array_from_data.argtypes = [
            ctypes.c_void_p,
            ctypes.c_int32,
            ctypes.POINTER(ctypes.c_int64),
            ctypes.c_int32,
        ]
        lib.hala_array_from_data.restype = _HalaArrayPtr
        lib.hala_array_decref.argtypes = [_HalaArrayPtr]
        lib.hala_array_decref.restype = None

        capabilities = {
            "cov": hasattr(lib, "hala_cov"),
            "corrcoef": hasattr(lib, "hala_corrcoef"),
        }
        if capabilities["cov"]:
            lib.hala_cov.argtypes = [_HalaArrayPtr]
            lib.hala_cov.restype = _HalaArrayPtr
        if capabilities["corrcoef"]:
            lib.hala_corrcoef.argtypes = [_HalaArrayPtr]
            lib.hala_corrcoef.restype = _HalaArrayPtr
    except (AttributeError, OSError):
        setattr(lib, "_hala_stats_multivariate_bridge_unavailable", True)
        return None

    setattr(lib, "_hala_stats_multivariate_available", capabilities)
    setattr(lib, "_hala_stats_multivariate_signatures_ready", True)
    return lib


@lru_cache(maxsize=1)
def _multivariate_native_lib():
    try:
        from hala.backends._clib import get_lib
    except ImportError:
        return None

    lib = get_lib()
    if lib is None:
        return None
    return _configure_multivariate_native_bridge(lib)


def _native_matrix_to_hala(lib: Any, value: np.ndarray):
    matrix = np.ascontiguousarray(np.asarray(value, dtype=np.float64))
    shape = (ctypes.c_int64 * 2)(int(matrix.shape[0]), int(matrix.shape[1]))
    handle = lib.hala_array_from_data(
        matrix.ctypes.data_as(ctypes.c_void_p),
        ctypes.c_int32(2),
        shape,
        ctypes.c_int32(_HALA_NATIVE_F64),
    )
    if not handle:
        raise RuntimeError("failed to create native multivariate input array")
    return handle, matrix


def _native_array_decref(lib: Any, handle: Optional[_HalaArrayPtr]) -> None:
    if lib is None or not handle:
        return
    lib.hala_array_decref(handle)


def _native_array_to_numpy(handle: _HalaArrayPtr) -> np.ndarray:
    if not handle:
        raise RuntimeError("native array handle is null")

    array = handle.contents
    buffer_type = ctypes.c_double * int(array.size)
    buffer = ctypes.cast(array.data, ctypes.POINTER(buffer_type)).contents
    values = np.ctypeslib.as_array(buffer).copy()
    shape = tuple(int(array.shape[index]) for index in range(int(array.ndim)))
    return values.reshape(shape)


def _prepare_sample_major_matrix(x, y=None, *, rowvar: bool = False) -> Optional[np.ndarray]:
    def _as_matrix(value):
        array = np.asarray(value, dtype=float)
        if array.ndim == 0 or array.ndim > 2:
            return None
        if array.ndim == 1:
            return array.reshape(1, -1) if rowvar else array.reshape(-1, 1)
        return array

    x_matrix = _as_matrix(x)
    if x_matrix is None:
        return None

    if y is not None:
        y_matrix = _as_matrix(y)
        if y_matrix is None:
            return None
        axis = 0 if rowvar else 1
        shared_axis = 1 if rowvar else 0
        if x_matrix.shape[shared_axis] != y_matrix.shape[shared_axis]:
            return None
        x_matrix = np.concatenate([x_matrix, y_matrix], axis=axis)

    sample_major = x_matrix.T if rowvar else x_matrix
    if sample_major.ndim != 2:
        return None
    if sample_major.shape[0] < 2 or sample_major.shape[1] < 2:
        return None
    if not np.all(np.isfinite(sample_major)):
        return None

    return np.ascontiguousarray(sample_major, dtype=np.float64)


def _native_covariance_matrix(sample_major: np.ndarray) -> Optional[np.ndarray]:
    lib = _multivariate_native_lib()
    capabilities = getattr(lib, "_hala_stats_multivariate_available", {}) if lib is not None else {}
    if lib is None or not capabilities.get("cov", False):
        return None

    input_handle = None
    output_handle = None
    try:
        input_handle, _ = _native_matrix_to_hala(lib, sample_major)
        output_handle = lib.hala_cov(input_handle)
        if not output_handle:
            return None
        return _native_array_to_numpy(output_handle)
    finally:
        _native_array_decref(lib, output_handle)
        _native_array_decref(lib, input_handle)


def _native_correlation_matrix(sample_major: np.ndarray) -> Optional[np.ndarray]:
    variances = np.var(sample_major, axis=0, ddof=1)
    if not np.all(np.isfinite(variances)) or np.any(variances <= 0.0):
        return None

    lib = _multivariate_native_lib()
    capabilities = getattr(lib, "_hala_stats_multivariate_available", {}) if lib is not None else {}
    if lib is None or not capabilities.get("corrcoef", False):
        return None

    input_handle = None
    output_handle = None
    try:
        input_handle, _ = _native_matrix_to_hala(lib, sample_major)
        output_handle = lib.hala_corrcoef(input_handle)
        if not output_handle:
            return None
        return _native_array_to_numpy(output_handle)
    finally:
        _native_array_decref(lib, output_handle)
        _native_array_decref(lib, input_handle)


# ============ 协方差与相关 ============

def cov(x, y=None, rowvar: bool = False, bias: bool = False, ddof: int = None):
    """
    计算协方差矩阵

    参数
    ----
    x : array_like
        数据矩阵
    y : array_like, optional
        第二个数据矩阵
    rowvar : bool
        True 表示每行是一个变量
    bias : bool
        是否使用有偏估计
    ddof : int, optional
        自由度修正

    返回
    ----
    cov : ndarray
        协方差矩阵

    示例
    ----
    >>> x = [[1, 2, 3], [4, 5, 6]]
    >>> cov(x)
    """
    if not bias and (ddof is None or int(ddof) == 1):
        sample_major = _prepare_sample_major_matrix(x, y=y, rowvar=rowvar)
        if sample_major is not None:
            native_cov = _native_covariance_matrix(sample_major)
            if native_cov is not None:
                return native_cov

    return np.cov(x, y=y, rowvar=rowvar, bias=bias, ddof=ddof)


def corrcoef(x, y=None, rowvar: bool = False):
    """
    计算相关系数矩阵

    参数
    ----
    x : array_like
        数据矩阵
    y : array_like, optional
        第二个数据矩阵
    rowvar : bool
        True 表示每行是一个变量

    返回
    ----
    corr : ndarray
        相关系数矩阵

    示例
    ----
    >>> x = [1, 2, 3, 4, 5]
    >>> y = [2, 4, 5, 4, 5]
    >>> corrcoef(x, y)
    """
    sample_major = _prepare_sample_major_matrix(x, y=y, rowvar=rowvar)
    if sample_major is not None:
        native_corr = _native_correlation_matrix(sample_major)
        if native_corr is not None:
            return native_corr

    return np.corrcoef(x, y=y, rowvar=rowvar)


def corr_matrix(data, method: str = 'pearson'):
    """
    计算数据框的相关矩阵

    参数
    ----
    data : array_like
        数据矩阵 (n_samples, n_features)
    method : str
        相关类型: 'pearson', 'spearman', 'kendall'

    返回
    ----
    corr : ndarray
        相关矩阵
    """
    data = np.asarray(data, dtype=float)
    method_name = str(method).strip().lower()

    if method_name == 'pearson':
        return np.asarray(corrcoef(data, rowvar=False), dtype=float)
    if method_name == 'spearman':
        ranked = np.apply_along_axis(_rankdata, 0, data)
        return np.asarray(corrcoef(ranked, rowvar=False), dtype=float)

    n_features = data.shape[1]
    corr = np.zeros((n_features, n_features))

    for i in range(n_features):
        for j in range(n_features):
            if method_name == 'kendall':
                corr[i, j] = _kendalltau(data[:, i], data[:, j])

    return corr


def _pearsonr(x, y):
    """Pearson correlation coefficient."""
    n = len(x)
    mx, my = np.mean(x), np.mean(y)
    dx, dy = x - mx, y - my
    num = np.sum(dx * dy)
    den = np.sqrt(np.sum(dx ** 2) * np.sum(dy ** 2))
    return num / den if den > 0 else 0.0


def _spearmanr(x, y):
    """Spearman rank correlation."""
    rx = _rankdata(x)
    ry = _rankdata(y)
    return _pearsonr(rx, ry)


def _kendalltau(x, y):
    """Kendall tau correlation."""
    n = len(x)
    concordant = 0
    discordant = 0
    for i in range(n):
        for j in range(i + 1, n):
            dx = x[i] - x[j]
            dy = y[i] - y[j]
            prod = dx * dy
            if prod > 0:
                concordant += 1
            elif prod < 0:
                discordant += 1
    denom = n * (n - 1) / 2
    return (concordant - discordant) / denom if denom > 0 else 0.0


def _rankdata(x):
    """Assign ranks to data (average method for ties)."""
    x = np.asarray(x)
    sorter = np.argsort(x)
    ranks = np.empty_like(sorter, dtype=float)
    ranks[sorter] = np.arange(1, len(x) + 1, dtype=float)
    # Handle ties
    sorted_x = x[sorter]
    i = 0
    while i < len(sorted_x):
        j = i
        while j < len(sorted_x) and sorted_x[j] == sorted_x[i]:
            j += 1
        avg_rank = (i + 1 + j) / 2.0
        for k in range(i, j):
            ranks[sorter[k]] = avg_rank
        i = j
    return ranks


# ============ 主成分分析 ============

@dataclass
class PCAResult:
    """PCA 结果"""
    components: np.ndarray          # 主成分（特征向量）
    explained_variance: np.ndarray  # 解释方差
    explained_variance_ratio: np.ndarray  # 解释方差比例
    singular_values: np.ndarray     # 奇异值
    mean: np.ndarray               # 数据均值
    n_components: int              # 成分数量

    def transform(self, X):
        """将数据投影到主成分空间"""
        X = np.asarray(X)
        return (X - self.mean) @ self.components.T

    def inverse_transform(self, X_transformed):
        """从主成分空间重建数据"""
        return X_transformed @ self.components + self.mean


def pca(X, n_components: int = None, whiten: bool = False) -> PCAResult:
    """
    主成分分析 (PCA)

    参数
    ----
    X : array_like
        数据矩阵 (n_samples, n_features)
    n_components : int, optional
        保留的主成分数量
    whiten : bool
        是否白化

    返回
    ----
    result : PCAResult
        PCA 结果

    示例
    ----
    >>> X = np.random.randn(100, 5)
    >>> result = pca(X, n_components=2)
    >>> X_reduced = result.transform(X)
    >>> print(f"解释方差比例: {result.explained_variance_ratio}")
    """
    X = np.asarray(X)
    n_samples, n_features = X.shape

    if n_components is None:
        n_components = min(n_samples, n_features)

    # 中心化
    mean = np.mean(X, axis=0)
    X_centered = X - mean

    # SVD 分解
    U, S, Vt = np.linalg.svd(X_centered, full_matrices=False)

    # 选择前 n_components 个成分
    components = Vt[:n_components]
    singular_values = S[:n_components]

    # 计算解释方差
    explained_variance = (S ** 2) / (n_samples - 1)
    total_variance = np.sum(explained_variance)
    explained_variance_ratio = explained_variance / total_variance

    return PCAResult(
        components=components,
        explained_variance=explained_variance[:n_components],
        explained_variance_ratio=explained_variance_ratio[:n_components],
        singular_values=singular_values,
        mean=mean,
        n_components=n_components
    )


# ============ 因子分析 ============

def factor_analysis(X, n_factors: int = None, rotation: str = None, max_iter: int = 100):
    """
    Self-hosted factor analysis using principal-axis iterations and optional orthogonal rotation.
    """
    X = np.asarray(X, dtype=float)
    if X.ndim != 2:
        raise ValueError("X must be a 2D array")

    n_samples, n_features = X.shape
    if n_samples < 2 or n_features < 1:
        raise ValueError("X must contain at least two samples")

    if n_factors is None:
        n_factors = min(n_features, max(1, n_samples - 1))
    n_factors = int(n_factors)
    if n_factors < 1 or n_factors > n_features:
        raise ValueError("n_factors must be between 1 and the number of features")

    mean = np.mean(X, axis=0)
    centered = X - mean
    scale = np.std(centered, axis=0, ddof=1)
    scale = np.where(scale > 1e-12, scale, 1.0)
    standardized = centered / scale

    corr = (standardized.T @ standardized) / max(n_samples - 1, 1)
    corr = 0.5 * (corr + corr.T)
    np.fill_diagonal(corr, 1.0)

    precision = np.linalg.pinv(corr)
    communalities = 1.0 - 1.0 / np.diag(precision)
    communalities = np.clip(np.nan_to_num(communalities, nan=0.5), 1e-6, 1.0)

    loadings = np.zeros((n_features, n_factors), dtype=float)
    n_iter = 0
    for iteration in range(max_iter):
        reduced = corr.copy()
        np.fill_diagonal(reduced, communalities)
        eigenvalues, eigenvectors = np.linalg.eigh(reduced)
        order = np.argsort(eigenvalues)[::-1]
        eigenvalues = np.clip(eigenvalues[order][:n_factors], 0.0, None)
        eigenvectors = eigenvectors[:, order][:, :n_factors]
        loadings = eigenvectors * np.sqrt(eigenvalues)
        updated = np.clip(np.sum(loadings ** 2, axis=1), 1e-6, 1.0)
        n_iter = iteration + 1
        if np.max(np.abs(updated - communalities)) < 1e-6:
            communalities = updated
            break
        communalities = updated

    rotation_matrix = np.eye(n_factors)
    if rotation is not None:
        loadings, rotation_matrix, rotation_iters = _orthogonal_rotation(
            loadings, rotation, max_iter=max_iter
        )
        communalities = np.clip(np.sum(loadings ** 2, axis=1), 1e-6, 1.0)
        n_iter += rotation_iters

    uniquenesses = np.clip(1.0 - communalities, 0.0, None)
    component_variance = np.sum(loadings ** 2, axis=0)
    explained_variance_ratio = component_variance / max(float(n_features), 1.0)

    return {
        'loadings': loadings,
        'communalities': communalities,
        'uniquenesses': uniquenesses,
        'noise_variance': uniquenesses,
        'explained_variance_ratio': explained_variance_ratio,
        'rotation': rotation,
        'rotation_matrix': rotation_matrix,
        'n_iter': n_iter,
        'mean': mean,
        'scale': scale,
        'model': None,
    }


# ============ 聚类分析 ============

@dataclass
class ClusterResult:
    """聚类结果"""
    labels: np.ndarray           # 聚类标签
    centers: np.ndarray = None   # 聚类中心
    inertia: float = None        # 惯性（组内平方和）
    n_clusters: int = None       # 聚类数量


def kmeans(X, n_clusters: int, max_iter: int = 300, n_init: int = 10,
           random_state: int = None) -> ClusterResult:
    """
    Self-hosted K-means clustering with k-means++ initialization.
    """
    X = np.asarray(X, dtype=float)
    if X.ndim != 2:
        raise ValueError("X must be a 2D array")

    n_samples = len(X)
    if n_clusters < 1 or n_clusters > n_samples:
        raise ValueError("n_clusters must be between 1 and the number of samples")
    if n_init < 1:
        raise ValueError("n_init must be at least 1")

    rng = np.random.default_rng(random_state)
    best_inertia = np.inf
    best_labels = None
    best_centers = None

    for _ in range(n_init):
        centers = _kmeans_plus_plus_init(X, n_clusters, rng)

        for _ in range(max_iter):
            sq_distances = np.sum((X[:, np.newaxis, :] - centers[np.newaxis, :, :]) ** 2, axis=2)
            labels = np.argmin(sq_distances, axis=1)

            new_centers = centers.copy()
            for cluster_index in range(n_clusters):
                members = X[labels == cluster_index]
                if len(members) == 0:
                    farthest_index = int(np.argmax(np.min(sq_distances, axis=1)))
                    new_centers[cluster_index] = X[farthest_index]
                else:
                    new_centers[cluster_index] = np.mean(members, axis=0)

            if np.allclose(centers, new_centers, atol=1e-8, rtol=0.0):
                centers = new_centers
                break
            centers = new_centers

        sq_distances = np.sum((X[:, np.newaxis, :] - centers[np.newaxis, :, :]) ** 2, axis=2)
        labels = np.argmin(sq_distances, axis=1)
        inertia = float(np.sum(sq_distances[np.arange(n_samples), labels]))

        if inertia < best_inertia:
            best_inertia = inertia
            best_labels = labels.copy()
            best_centers = centers.copy()

    return ClusterResult(
        labels=best_labels,
        centers=best_centers,
        inertia=best_inertia,
        n_clusters=n_clusters
    )


def hierarchical(X, n_clusters: int = None, method: str = 'ward',
                 metric: str = 'euclidean') -> ClusterResult:
    """
    层次聚类

    参数
    ----
    X : array_like
        数据矩阵 (n_samples, n_features)
    n_clusters : int, optional
        聚类数量
    method : str
        链接方法: 'ward', 'complete', 'average', 'single'
    metric : str
        距离度量

    返回
    ----
    result : ClusterResult
        聚类结果

    示例
    ----
    >>> result = hierarchical(X, n_clusters=3, method='ward')
    """
    X = np.asarray(X, dtype=float)
    n = X.shape[0]

    # Compute pairwise distance matrix
    if metric == 'euclidean':
        dist_matrix = np.sqrt(((X[:, None, :] - X[None, :, :]) ** 2).sum(axis=2))
    else:
        dist_matrix = np.sqrt(((X[:, None, :] - X[None, :, :]) ** 2).sum(axis=2))

    # Agglomerative clustering
    labels = np.arange(n)
    cluster_sizes = np.ones(n, dtype=int)
    # Track cluster members for centroid updates
    cluster_data = {i: X[i:i+1].copy() for i in range(n)}
    active = set(range(n))

    merge_dists = []

    while len(active) > 1:
        # Find closest pair
        min_dist = np.inf
        ci, cj = -1, -1
        active_list = sorted(active)
        for ii in range(len(active_list)):
            for jj in range(ii + 1, len(active_list)):
                a, b = active_list[ii], active_list[jj]
                d = dist_matrix[a, b]
                if d < min_dist:
                    min_dist = d
                    ci, cj = a, b

        merge_dists.append(min_dist)

        # Merge cj into ci
        new_data = np.vstack([cluster_data[ci], cluster_data[cj]])
        new_size = cluster_sizes[ci] + cluster_sizes[cj]

        # Update distances
        for k in active:
            if k == ci or k == cj:
                continue
            if method == 'single':
                d = min(dist_matrix[ci, k], dist_matrix[cj, k])
            elif method == 'complete':
                d = max(dist_matrix[ci, k], dist_matrix[cj, k])
            elif method == 'average':
                d = (dist_matrix[ci, k] * cluster_sizes[ci] +
                     dist_matrix[cj, k] * cluster_sizes[cj]) / new_size
            elif method == 'ward':
                nk = cluster_sizes[k]
                ni = cluster_sizes[ci]
                nj = cluster_sizes[cj]
                nt = ni + nj + nk
                d = np.sqrt(((ni + nk) * dist_matrix[ci, k] ** 2 +
                             (nj + nk) * dist_matrix[cj, k] ** 2 -
                             nk * min_dist ** 2) / nt)
            else:
                d = (dist_matrix[ci, k] + dist_matrix[cj, k]) / 2
            dist_matrix[ci, k] = d
            dist_matrix[k, ci] = d

        cluster_data[ci] = new_data
        cluster_sizes[ci] = new_size

        # Relabel
        old_label = labels[cj] if cj < n else cj
        for idx in range(n):
            if labels[idx] == cj:
                labels[idx] = ci

        active.discard(cj)

        if n_clusters is not None and len(active) <= n_clusters:
            break

    # Remap labels to 0..k-1
    unique_labels = sorted(set(labels))
    label_map = {old: new for new, old in enumerate(unique_labels)}
    final_labels = np.array([label_map[l] for l in labels])
    actual_k = len(unique_labels)

    return ClusterResult(
        labels=final_labels,
        n_clusters=actual_k
    )


def silhouette_score(X, labels) -> float:
    """
    Native silhouette score that excludes each point from its own intra-cluster mean.
    """
    X = np.asarray(X, dtype=float)
    labels = np.asarray(labels)
    if X.ndim != 2:
        raise ValueError("X must be a 2D array")
    if len(X) != len(labels):
        raise ValueError("X and labels must contain the same number of samples")

    unique_labels = np.unique(labels)
    if unique_labels.size < 2 or unique_labels.size >= len(X):
        return 0.0

    pairwise = np.sqrt(np.sum((X[:, np.newaxis, :] - X[np.newaxis, :, :]) ** 2, axis=2))
    silhouette_vals = np.zeros(len(X), dtype=float)

    for index in range(len(X)):
        same_cluster = labels == labels[index]
        same_cluster[index] = False
        if np.any(same_cluster):
            a_i = float(np.mean(pairwise[index, same_cluster]))
        else:
            silhouette_vals[index] = 0.0
            continue

        b_i = np.inf
        for label in unique_labels:
            if label == labels[index]:
                continue
            other_cluster = labels == label
            if np.any(other_cluster):
                b_i = min(b_i, float(np.mean(pairwise[index, other_cluster])))

        denominator = max(a_i, b_i)
        silhouette_vals[index] = (b_i - a_i) / denominator if denominator > 0 else 0.0

    return float(np.mean(silhouette_vals))


def _orthogonal_rotation(loadings, method: str, max_iter: int = 100, tol: float = 1e-6):
    loadings = np.asarray(loadings, dtype=float)
    if method is None:
        return loadings, np.eye(loadings.shape[1]), 0

    name = method.lower()
    if name not in {"varimax", "quartimax"}:
        raise ValueError("rotation must be one of None, 'varimax', or 'quartimax'")

    gamma = 1.0 if name == "varimax" else 0.0
    n_rows, n_cols = loadings.shape
    rotation = np.eye(n_cols)

    for iteration in range(max_iter):
        rotated = loadings @ rotation
        column_norms = np.sum(rotated ** 2, axis=0)
        target = rotated ** 3 - (gamma / n_rows) * rotated @ np.diag(column_norms)
        u, _, vh = np.linalg.svd(loadings.T @ target, full_matrices=False)
        updated_rotation = u @ vh
        if np.max(np.abs(updated_rotation - rotation)) < tol:
            rotation = updated_rotation
            return loadings @ rotation, rotation, iteration + 1
        rotation = updated_rotation

    return loadings @ rotation, rotation, max_iter


def _kmeans_plus_plus_init(X: np.ndarray, n_clusters: int, rng) -> np.ndarray:
    n_samples, n_features = X.shape
    centers = np.empty((n_clusters, n_features), dtype=float)
    first_index = int(rng.integers(0, n_samples))
    centers[0] = X[first_index]
    closest_sq = np.sum((X - centers[0]) ** 2, axis=1)

    for idx in range(1, n_clusters):
        total = float(np.sum(closest_sq))
        if total <= 0.0:
            next_index = int(rng.integers(0, n_samples))
        else:
            probabilities = closest_sq / total
            next_index = int(rng.choice(n_samples, p=probabilities))
        centers[idx] = X[next_index]
        candidate_sq = np.sum((X - centers[idx]) ** 2, axis=1)
        closest_sq = np.minimum(closest_sq, candidate_sq)

    return centers

