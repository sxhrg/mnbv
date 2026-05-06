"""
HaLa 数据预处理库

完全对标 scikit-learn 的预处理功能。

数据缩放：
- StandardScaler (Z-score 标准化)
- MinMaxScaler (最小-最大缩放)
- MaxAbsScaler (最大绝对值缩放)
- RobustScaler (鲁棒缩放)
- Normalizer (样本归一化)

编码：
- LabelEncoder (标签编码)
- OneHotEncoder (独热编码)
- OrdinalEncoder (序数编码)
- LabelBinarizer (标签二值化)

缺失值处理：
- SimpleImputer (简单填充)
- KNNImputer (K近邻填充)

特征变换：
- PolynomialFeatures (多项式特征)
- Binarizer (二值化)
- FunctionTransformer (函数变换)
- PowerTransformer (幂变换)
- QuantileTransformer (分位数变换)

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Dict


# ==================== 第一部分：数据缩放 ====================

class StandardScaler:
    """
    标准化缩放器 (Z-score 标准化)

    将特征缩放为均值为 0，标准差为 1。

    z = (x - μ) / σ

    Args:
        with_mean: 是否减去均值
        with_std: 是否除以标准差

    Examples:
        >>> scaler = StandardScaler()
        >>> X_scaled = scaler.fit_transform(X)
    """

    def __init__(self, with_mean: bool = True, with_std: bool = True):
        self.with_mean = with_mean
        self.with_std = with_std
        self.mean_ = None
        self.scale_ = None
        self.var_ = None
        self.n_features_in_ = None
        self.n_samples_seen_ = 0

    def fit(self, X: np.ndarray, y=None) -> 'StandardScaler':
        """拟合缩放器"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        self.n_features_in_ = X.shape[1]
        self.n_samples_seen_ = X.shape[0]

        if self.with_mean:
            self.mean_ = np.mean(X, axis=0)
        else:
            self.mean_ = np.zeros(X.shape[1])

        if self.with_std:
            self.var_ = np.var(X, axis=0)
            self.scale_ = np.sqrt(self.var_)
            self.scale_ = np.where(self.scale_ == 0, 1.0, self.scale_)
        else:
            self.var_ = np.ones(X.shape[1])
            self.scale_ = np.ones(X.shape[1])

        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        if self.with_mean:
            X = X - self.mean_

        if self.with_std:
            X = X / self.scale_

        return X

    def fit_transform(self, X: np.ndarray, y=None) -> np.ndarray:
        """拟合并变换"""
        self.fit(X)
        return self.transform(X)

    def inverse_transform(self, X: np.ndarray) -> np.ndarray:
        """逆变换"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        if self.with_std:
            X = X * self.scale_

        if self.with_mean:
            X = X + self.mean_

        return X

    def partial_fit(self, X: np.ndarray, y=None) -> 'StandardScaler':
        """增量拟合"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n_new = X.shape[0]

        if self.mean_ is None:
            self.n_features_in_ = X.shape[1]
            self.mean_ = np.zeros(X.shape[1])
            self.var_ = np.zeros(X.shape[1])
            self.scale_ = np.ones(X.shape[1])
            self.n_samples_seen_ = 0

        new_mean = np.mean(X, axis=0)
        new_var = np.var(X, axis=0)

        n_total = self.n_samples_seen_ + n_new
        old_mean = self.mean_

        self.mean_ = (self.n_samples_seen_ * old_mean + n_new * new_mean) / n_total

        if self.n_samples_seen_ > 0:
            old_var = self.var_
            self.var_ = ((self.n_samples_seen_ * (old_var + (old_mean - self.mean_) ** 2) +
                         n_new * (new_var + (new_mean - self.mean_) ** 2)) / n_total)
        else:
            self.var_ = new_var

        self.scale_ = np.sqrt(self.var_)
        self.scale_ = np.where(self.scale_ == 0, 1.0, self.scale_)
        self.n_samples_seen_ = n_total

        return self


class MinMaxScaler:
    """
    最小-最大缩放器

    将特征缩放到 [0, 1] 或指定范围。

    X_scaled = (X - X_min) / (X_max - X_min) * (max - min) + min

    Args:
        feature_range: 目标范围，默认 (0, 1)

    Examples:
        >>> scaler = MinMaxScaler(feature_range=(0, 1))
        >>> X_scaled = scaler.fit_transform(X)
    """

    def __init__(self, feature_range: Tuple[float, float] = (0, 1)):
        self.feature_range = feature_range
        self.min_ = None
        self.scale_ = None
        self.data_min_ = None
        self.data_max_ = None
        self.data_range_ = None
        self.n_features_in_ = None

    def fit(self, X: np.ndarray, y=None) -> 'MinMaxScaler':
        """拟合缩放器"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        self.n_features_in_ = X.shape[1]
        self.data_min_ = np.min(X, axis=0)
        self.data_max_ = np.max(X, axis=0)
        self.data_range_ = self.data_max_ - self.data_min_

        self.data_range_ = np.where(self.data_range_ == 0, 1.0, self.data_range_)

        feature_min, feature_max = self.feature_range
        self.scale_ = (feature_max - feature_min) / self.data_range_
        self.min_ = feature_min - self.data_min_ * self.scale_

        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        return X * self.scale_ + self.min_

    def fit_transform(self, X: np.ndarray, y=None) -> np.ndarray:
        """拟合并变换"""
        self.fit(X)
        return self.transform(X)

    def inverse_transform(self, X: np.ndarray) -> np.ndarray:
        """逆变换"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        return (X - self.min_) / self.scale_


class MaxAbsScaler:
    """
    最大绝对值缩放器

    将特征缩放到 [-1, 1]，通过除以最大绝对值。

    X_scaled = X / max(|X|)

    Examples:
        >>> scaler = MaxAbsScaler()
        >>> X_scaled = scaler.fit_transform(X)
    """

    def __init__(self):
        self.max_abs_ = None
        self.scale_ = None
        self.n_features_in_ = None

    def fit(self, X: np.ndarray, y=None) -> 'MaxAbsScaler':
        """拟合缩放器"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        self.n_features_in_ = X.shape[1]
        self.max_abs_ = np.max(np.abs(X), axis=0)
        self.scale_ = np.where(self.max_abs_ == 0, 1.0, self.max_abs_)

        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        return X / self.scale_

    def fit_transform(self, X: np.ndarray, y=None) -> np.ndarray:
        """拟合并变换"""
        self.fit(X)
        return self.transform(X)

    def inverse_transform(self, X: np.ndarray) -> np.ndarray:
        """逆变换"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        return X * self.scale_


class RobustScaler:
    """
    鲁棒缩放器

    使用中位数和四分位距进行缩放，对异常值更鲁棒。

    X_scaled = (X - median) / IQR

    Args:
        with_centering: 是否减去中位数
        with_scaling: 是否除以四分位距
        quantile_range: 用于缩放的分位数范围，默认 (25, 75)

    Examples:
        >>> scaler = RobustScaler()
        >>> X_scaled = scaler.fit_transform(X)
    """

    def __init__(self, with_centering: bool = True, with_scaling: bool = True,
                 quantile_range: Tuple[float, float] = (25.0, 75.0)):
        self.with_centering = with_centering
        self.with_scaling = with_scaling
        self.quantile_range = quantile_range
        self.center_ = None
        self.scale_ = None
        self.n_features_in_ = None

    def fit(self, X: np.ndarray, y=None) -> 'RobustScaler':
        """拟合缩放器"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        self.n_features_in_ = X.shape[1]

        if self.with_centering:
            self.center_ = np.median(X, axis=0)
        else:
            self.center_ = np.zeros(X.shape[1])

        if self.with_scaling:
            q_min, q_max = self.quantile_range
            q_low = np.percentile(X, q_min, axis=0)
            q_high = np.percentile(X, q_max, axis=0)
            self.scale_ = q_high - q_low
            self.scale_ = np.where(self.scale_ == 0, 1.0, self.scale_)
        else:
            self.scale_ = np.ones(X.shape[1])

        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        if self.with_centering:
            X = X - self.center_

        if self.with_scaling:
            X = X / self.scale_

        return X

    def fit_transform(self, X: np.ndarray, y=None) -> np.ndarray:
        """拟合并变换"""
        self.fit(X)
        return self.transform(X)

    def inverse_transform(self, X: np.ndarray) -> np.ndarray:
        """逆变换"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        if self.with_scaling:
            X = X * self.scale_

        if self.with_centering:
            X = X + self.center_

        return X


class Normalizer:
    """
    样本归一化器

    将每个样本缩放到单位范数。

    Args:
        norm: 范数类型 ('l1', 'l2', 'max')

    Examples:
        >>> normalizer = Normalizer(norm='l2')
        >>> X_normalized = normalizer.fit_transform(X)
    """

    def __init__(self, norm: str = 'l2'):
        self.norm = norm

    def fit(self, X: np.ndarray, y=None) -> 'Normalizer':
        """拟合（实际上无操作）"""
        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        if self.norm == 'l1':
            norms = np.sum(np.abs(X), axis=1, keepdims=True)
        elif self.norm == 'l2':
            norms = np.sqrt(np.sum(X ** 2, axis=1, keepdims=True))
        elif self.norm == 'max':
            norms = np.max(np.abs(X), axis=1, keepdims=True)
        else:
            raise ValueError(f"未知范数类型: {self.norm}")

        norms = np.where(norms == 0, 1.0, norms)
        return X / norms

    def fit_transform(self, X: np.ndarray, y=None) -> np.ndarray:
        """拟合并变换"""
        return self.transform(X)


# ==================== 第二部分：编码器 ====================

class LabelEncoder:
    """
    标签编码器

    将分类标签编码为整数。

    Examples:
        >>> le = LabelEncoder()
        >>> y_encoded = le.fit_transform(['a', 'b', 'c', 'a'])
        >>> # array([0, 1, 2, 0])
    """

    def __init__(self):
        self.classes_ = None

    def fit(self, y) -> 'LabelEncoder':
        """拟合编码器"""
        y = np.asarray(y)
        self.classes_ = np.unique(y)
        return self

    def transform(self, y) -> np.ndarray:
        """变换标签"""
        y = np.asarray(y)
        result = np.zeros(len(y), dtype=int)

        for i, label in enumerate(y):
            idx = np.where(self.classes_ == label)[0]
            if len(idx) == 0:
                raise ValueError(f"未知标签: {label}")
            result[i] = idx[0]

        return result

    def fit_transform(self, y) -> np.ndarray:
        """拟合并变换"""
        self.fit(y)
        return self.transform(y)

    def inverse_transform(self, y: np.ndarray):
        """逆变换"""
        y = np.asarray(y)
        return self.classes_[y]


class OneHotEncoder:
    """
    独热编码器

    将分类特征转换为独热编码。

    Args:
        sparse: 是否返回稀疏矩阵（这里简化为 False）
        handle_unknown: 处理未知类别的方式 ('error', 'ignore')
        drop: 是否删除某列 (None, 'first', 'if_binary')

    Examples:
        >>> enc = OneHotEncoder()
        >>> X_encoded = enc.fit_transform([['a'], ['b'], ['c']])
    """

    def __init__(self, sparse: bool = False, sparse_output: bool = False,
                 handle_unknown: str = 'error', drop: str = None,
                 categories: str = 'auto'):
        self.sparse = sparse
        self.sparse_output = sparse_output
        self.handle_unknown = handle_unknown
        self.drop = drop
        self.categories = categories
        self.categories_ = None
        self.n_features_in_ = None

    def fit(self, X, y=None) -> 'OneHotEncoder':
        """拟合编码器"""
        X = np.asarray(X)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        self.n_features_in_ = X.shape[1]
        self.categories_ = []

        for i in range(X.shape[1]):
            self.categories_.append(np.unique(X[:, i]))

        return self

    def transform(self, X) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n = X.shape[0]

        n_features = 0
        for cats in self.categories_:
            if self.drop == 'first':
                n_features += len(cats) - 1
            elif self.drop == 'if_binary' and len(cats) == 2:
                n_features += 1
            else:
                n_features += len(cats)

        result = np.zeros((n, n_features))
        col_idx = 0

        for feature_idx, cats in enumerate(self.categories_):
            for i, val in enumerate(X[:, feature_idx]):
                cat_idx = np.where(cats == val)[0]

                if len(cat_idx) == 0:
                    if self.handle_unknown == 'error':
                        raise ValueError(f"未知类别: {val}")
                    continue

                idx = cat_idx[0]

                if self.drop == 'first':
                    if idx > 0:
                        result[i, col_idx + idx - 1] = 1
                elif self.drop == 'if_binary' and len(cats) == 2:
                    if idx == 1:
                        result[i, col_idx] = 1
                else:
                    result[i, col_idx + idx] = 1

            if self.drop == 'first':
                col_idx += len(cats) - 1
            elif self.drop == 'if_binary' and len(cats) == 2:
                col_idx += 1
            else:
                col_idx += len(cats)

        return result

    def fit_transform(self, X, y=None) -> np.ndarray:
        """拟合并变换"""
        self.fit(X)
        return self.transform(X)

    def inverse_transform(self, X: np.ndarray):
        """逆变换"""
        X = np.asarray(X)
        n = X.shape[0]

        result = []
        col_idx = 0

        for cats in self.categories_:
            if self.drop == 'first':
                n_cols = len(cats) - 1
                feature_vals = []
                for i in range(n):
                    row = X[i, col_idx:col_idx + n_cols]
                    if np.sum(row) == 0:
                        feature_vals.append(cats[0])
                    else:
                        feature_vals.append(cats[np.argmax(row) + 1])
                result.append(feature_vals)
                col_idx += n_cols
            elif self.drop == 'if_binary' and len(cats) == 2:
                feature_vals = []
                for i in range(n):
                    if X[i, col_idx] == 0:
                        feature_vals.append(cats[0])
                    else:
                        feature_vals.append(cats[1])
                result.append(feature_vals)
                col_idx += 1
            else:
                n_cols = len(cats)
                feature_vals = []
                for i in range(n):
                    row = X[i, col_idx:col_idx + n_cols]
                    feature_vals.append(cats[np.argmax(row)])
                result.append(feature_vals)
                col_idx += n_cols

        return np.array(result).T


class OrdinalEncoder:
    """
    序数编码器

    将分类特征转换为整数编码。

    Args:
        categories: 每个特征的类别列表，'auto' 表示自动检测
        handle_unknown: 处理未知类别的方式

    Examples:
        >>> enc = OrdinalEncoder()
        >>> X_encoded = enc.fit_transform([['low'], ['medium'], ['high']])
    """

    def __init__(self, categories: str = 'auto', handle_unknown: str = 'error'):
        self.categories = categories
        self.handle_unknown = handle_unknown
        self.categories_ = None
        self.n_features_in_ = None

    def fit(self, X, y=None) -> 'OrdinalEncoder':
        """拟合编码器"""
        X = np.asarray(X)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        self.n_features_in_ = X.shape[1]

        if self.categories == 'auto':
            self.categories_ = []
            for i in range(X.shape[1]):
                self.categories_.append(np.unique(X[:, i]))
        else:
            self.categories_ = [np.asarray(c) for c in self.categories]

        return self

    def transform(self, X) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        result = np.zeros(X.shape, dtype=float)

        for feature_idx, cats in enumerate(self.categories_):
            for i, val in enumerate(X[:, feature_idx]):
                cat_idx = np.where(cats == val)[0]

                if len(cat_idx) == 0:
                    if self.handle_unknown == 'error':
                        raise ValueError(f"未知类别: {val}")
                    result[i, feature_idx] = np.nan
                else:
                    result[i, feature_idx] = cat_idx[0]

        return result

    def fit_transform(self, X, y=None) -> np.ndarray:
        """拟合并变换"""
        self.fit(X)
        return self.transform(X)

    def inverse_transform(self, X: np.ndarray):
        """逆变换"""
        X = np.asarray(X, dtype=int)
        result = np.empty(X.shape, dtype=object)

        for feature_idx, cats in enumerate(self.categories_):
            for i, idx in enumerate(X[:, feature_idx]):
                result[i, feature_idx] = cats[idx]

        return result


class LabelBinarizer:
    """
    标签二值化器

    将多类标签转换为二进制矩阵。

    Examples:
        >>> lb = LabelBinarizer()
        >>> y_binary = lb.fit_transform([1, 2, 3, 1])
    """

    def __init__(self):
        self.classes_ = None

    def fit(self, y) -> 'LabelBinarizer':
        """拟合二值化器"""
        y = np.asarray(y)
        self.classes_ = np.unique(y)
        return self

    def transform(self, y) -> np.ndarray:
        """变换标签"""
        y = np.asarray(y)
        n = len(y)
        n_classes = len(self.classes_)

        if n_classes == 2:
            result = np.zeros((n, 1), dtype=int)
            for i, val in enumerate(y):
                if val == self.classes_[1]:
                    result[i, 0] = 1
        else:
            result = np.zeros((n, n_classes), dtype=int)
            for i, val in enumerate(y):
                idx = np.where(self.classes_ == val)[0]
                if len(idx) > 0:
                    result[i, idx[0]] = 1

        return result

    def fit_transform(self, y) -> np.ndarray:
        """拟合并变换"""
        self.fit(y)
        return self.transform(y)

    def inverse_transform(self, Y: np.ndarray):
        """逆变换"""
        Y = np.asarray(Y)

        if Y.shape[1] == 1:
            return np.where(Y[:, 0] >= 0.5, self.classes_[1], self.classes_[0])
        else:
            return self.classes_[np.argmax(Y, axis=1)]


# ==================== 第三部分：缺失值处理 ====================

class SimpleImputer:
    """
    简单填充器

    使用策略填充缺失值。

    Args:
        missing_values: 缺失值的标识，默认为 np.nan
        strategy: 填充策略 ('mean', 'median', 'most_frequent', 'constant')
        fill_value: 当 strategy='constant' 时使用的填充值

    Examples:
        >>> imputer = SimpleImputer(strategy='mean')
        >>> X_imputed = imputer.fit_transform(X)
    """

    def __init__(self, missing_values=np.nan, strategy: str = 'mean',
                 fill_value=None):
        self.missing_values = missing_values
        self.strategy = strategy
        self.fill_value = fill_value
        self.statistics_ = None
        self.n_features_in_ = None

    def fit(self, X: np.ndarray, y=None) -> 'SimpleImputer':
        """拟合填充器"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        self.n_features_in_ = X.shape[1]
        self.statistics_ = np.zeros(X.shape[1])

        for i in range(X.shape[1]):
            col = X[:, i]
            if np.isnan(self.missing_values):
                mask = ~np.isnan(col)
            else:
                mask = col != self.missing_values

            valid = col[mask]

            if self.strategy == 'mean':
                self.statistics_[i] = np.mean(valid) if len(valid) > 0 else 0
            elif self.strategy == 'median':
                self.statistics_[i] = np.median(valid) if len(valid) > 0 else 0
            elif self.strategy == 'most_frequent':
                if len(valid) > 0:
                    unique, counts = np.unique(valid, return_counts=True)
                    self.statistics_[i] = unique[np.argmax(counts)]
                else:
                    self.statistics_[i] = 0
            elif self.strategy == 'constant':
                self.statistics_[i] = self.fill_value if self.fill_value is not None else 0
            else:
                raise ValueError(f"未知策略: {self.strategy}")

        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X, dtype=float).copy()
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        for i in range(X.shape[1]):
            if np.isnan(self.missing_values):
                mask = np.isnan(X[:, i])
            else:
                mask = X[:, i] == self.missing_values

            X[mask, i] = self.statistics_[i]

        return X

    def fit_transform(self, X: np.ndarray, y=None) -> np.ndarray:
        """拟合并变换"""
        self.fit(X)
        return self.transform(X)


class KNNImputer:
    """
    K近邻填充器

    使用 K 个最近邻的值填充缺失值。

    Args:
        n_neighbors: 邻居数量
        weights: 权重方式 ('uniform', 'distance')
        metric: 距离度量

    Examples:
        >>> imputer = KNNImputer(n_neighbors=5)
        >>> X_imputed = imputer.fit_transform(X)
    """

    def __init__(self, n_neighbors: int = 5, weights: str = 'uniform',
                 metric: str = 'nan_euclidean'):
        self.n_neighbors = n_neighbors
        self.weights = weights
        self.metric = metric
        self._fit_X = None
        self.n_features_in_ = None

    def fit(self, X: np.ndarray, y=None) -> 'KNNImputer':
        """拟合填充器"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        self._fit_X = X.copy()
        self.n_features_in_ = X.shape[1]

        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X, dtype=float).copy()
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        for i in range(X.shape[0]):
            missing_mask = np.isnan(X[i])
            if not np.any(missing_mask):
                continue

            distances = self._nan_euclidean_distances(X[i], self._fit_X)

            valid_mask = ~np.isnan(distances)
            if np.sum(valid_mask) == 0:
                continue

            valid_distances = np.where(valid_mask, distances, np.inf)
            k_indices = np.argsort(valid_distances)[:self.n_neighbors]

            for j in np.where(missing_mask)[0]:
                neighbor_values = self._fit_X[k_indices, j]
                valid_neighbors = ~np.isnan(neighbor_values)

                if np.sum(valid_neighbors) == 0:
                    X[i, j] = np.nanmean(self._fit_X[:, j])
                    continue

                if self.weights == 'uniform':
                    X[i, j] = np.mean(neighbor_values[valid_neighbors])
                else:
                    weights = 1 / (valid_distances[k_indices][valid_neighbors] + 1e-10)
                    X[i, j] = np.average(neighbor_values[valid_neighbors], weights=weights)

        return X

    def _nan_euclidean_distances(self, x: np.ndarray, Y: np.ndarray) -> np.ndarray:
        """计算 NaN 感知的欧氏距离"""
        n = Y.shape[0]
        distances = np.zeros(n)

        for i in range(n):
            mask = ~np.isnan(x) & ~np.isnan(Y[i])
            if np.sum(mask) == 0:
                distances[i] = np.nan
            else:
                distances[i] = np.sqrt(np.sum((x[mask] - Y[i][mask]) ** 2))

        return distances

    def fit_transform(self, X: np.ndarray, y=None) -> np.ndarray:
        """拟合并变换"""
        self.fit(X)
        return self.transform(X)


# ==================== 第四部分：特征变换 ====================

class PolynomialFeatures:
    """
    多项式特征生成器

    生成多项式和交互特征。

    Args:
        degree: 多项式最大次数
        interaction_only: 是否只生成交互特征
        include_bias: 是否包含偏置项 (1)

    Examples:
        >>> poly = PolynomialFeatures(degree=2)
        >>> X_poly = poly.fit_transform(X)
    """

    def __init__(self, degree: int = 2, interaction_only: bool = False,
                 include_bias: bool = True):
        self.degree = degree
        self.interaction_only = interaction_only
        self.include_bias = include_bias
        self.n_features_in_ = None
        self.n_output_features_ = None
        self.powers_ = None

    def fit(self, X: np.ndarray, y=None) -> 'PolynomialFeatures':
        """拟合变换器"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n_features = X.shape[1]
        self.n_features_in_ = n_features

        self.powers_ = self._generate_powers(n_features)
        self.n_output_features_ = len(self.powers_)

        return self

    def _generate_powers(self, n_features: int) -> List[Tuple[int, ...]]:
        """生成幂次组合"""
        powers = []

        if self.include_bias:
            powers.append(tuple([0] * n_features))

        for d in range(1, self.degree + 1):
            powers.extend(self._generate_powers_degree(n_features, d))

        return powers

    def _generate_powers_degree(self, n_features: int, degree: int) -> List[Tuple[int, ...]]:
        """生成指定次数的幂次组合"""
        if degree == 0:
            return [tuple([0] * n_features)]

        if n_features == 0:
            return []

        result = []

        def helper(remaining_degree: int, start: int, current: List[int]):
            if remaining_degree == 0:
                if self.interaction_only:
                    if max(current) <= 1:
                        result.append(tuple(current))
                else:
                    result.append(tuple(current))
                return

            for i in range(start, n_features):
                new_current = current.copy()
                new_current[i] += 1
                helper(remaining_degree - 1, i, new_current)

        helper(degree, 0, [0] * n_features)
        return result

    def transform(self, X: np.ndarray) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n_samples = X.shape[0]
        result = np.zeros((n_samples, self.n_output_features_))

        for i, power in enumerate(self.powers_):
            result[:, i] = np.prod(X ** np.array(power), axis=1)

        return result

    def fit_transform(self, X: np.ndarray, y=None) -> np.ndarray:
        """拟合并变换"""
        self.fit(X)
        return self.transform(X)


class Binarizer:
    """
    二值化器

    将特征二值化（根据阈值）。

    Args:
        threshold: 阈值

    Examples:
        >>> binarizer = Binarizer(threshold=0.5)
        >>> X_binary = binarizer.fit_transform(X)
    """

    def __init__(self, threshold: float = 0.0):
        self.threshold = threshold

    def fit(self, X: np.ndarray, y=None) -> 'Binarizer':
        """拟合（无操作）"""
        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X, dtype=float)
        return (X > self.threshold).astype(float)

    def fit_transform(self, X: np.ndarray, y=None) -> np.ndarray:
        """拟合并变换"""
        return self.transform(X)


class FunctionTransformer:
    """
    函数变换器

    使用自定义函数变换数据。

    Args:
        func: 正向变换函数
        inverse_func: 逆变换函数

    Examples:
        >>> transformer = FunctionTransformer(np.log1p, np.expm1)
        >>> X_transformed = transformer.fit_transform(X)
    """

    def __init__(self, func: Callable = None, inverse_func: Callable = None):
        self.func = func
        self.inverse_func = inverse_func

    def fit(self, X: np.ndarray, y=None) -> 'FunctionTransformer':
        """拟合（无操作）"""
        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X, dtype=float)
        if self.func is None:
            return X
        return self.func(X)

    def fit_transform(self, X: np.ndarray, y=None) -> np.ndarray:
        """拟合并变换"""
        return self.transform(X)

    def inverse_transform(self, X: np.ndarray) -> np.ndarray:
        """逆变换"""
        X = np.asarray(X, dtype=float)
        if self.inverse_func is None:
            return X
        return self.inverse_func(X)


class PowerTransformer:
    """
    幂变换器

    使用 Box-Cox 或 Yeo-Johnson 变换使数据更接近正态分布。

    Args:
        method: 变换方法 ('yeo-johnson', 'box-cox')
        standardize: 是否标准化

    Examples:
        >>> transformer = PowerTransformer(method='yeo-johnson')
        >>> X_transformed = transformer.fit_transform(X)
    """

    def __init__(self, method: str = 'yeo-johnson', standardize: bool = True):
        self.method = method
        self.standardize = standardize
        self.lambdas_ = None
        self._scaler = None
        self.n_features_in_ = None

    def fit(self, X: np.ndarray, y=None) -> 'PowerTransformer':
        """拟合变换器"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        self.n_features_in_ = X.shape[1]
        self.lambdas_ = np.zeros(X.shape[1])

        for i in range(X.shape[1]):
            self.lambdas_[i] = self._find_optimal_lambda(X[:, i])

        if self.standardize:
            self._scaler = StandardScaler()
            X_transformed = self._apply_transform(X)
            self._scaler.fit(X_transformed)

        return self

    def _find_optimal_lambda(self, x: np.ndarray) -> float:
        """找到最优 lambda"""
        best_lambda = 0
        best_score = -np.inf

        for lam in np.linspace(-5, 5, 101):
            try:
                transformed = self._transform_column(x, lam)
                score = -np.var(transformed)
                if score > best_score:
                    best_score = score
                    best_lambda = lam
            except:
                continue

        return best_lambda

    def _transform_column(self, x: np.ndarray, lam: float) -> np.ndarray:
        """对单列应用变换"""
        if self.method == 'yeo-johnson':
            return self._yeo_johnson(x, lam)
        else:
            return self._box_cox(x, lam)

    def _yeo_johnson(self, x: np.ndarray, lam: float) -> np.ndarray:
        """Yeo-Johnson 变换"""
        result = np.zeros_like(x)
        pos = x >= 0
        neg = ~pos

        if lam != 0:
            result[pos] = ((x[pos] + 1) ** lam - 1) / lam
        else:
            result[pos] = np.log(x[pos] + 1)

        if lam != 2:
            result[neg] = -((-x[neg] + 1) ** (2 - lam) - 1) / (2 - lam)
        else:
            result[neg] = -np.log(-x[neg] + 1)

        return result

    def _box_cox(self, x: np.ndarray, lam: float) -> np.ndarray:
        """Box-Cox 变换"""
        if np.any(x <= 0):
            raise ValueError("Box-Cox 变换要求所有值为正")

        if lam != 0:
            return (x ** lam - 1) / lam
        else:
            return np.log(x)

    def _apply_transform(self, X: np.ndarray) -> np.ndarray:
        """应用变换"""
        result = np.zeros_like(X)
        for i in range(X.shape[1]):
            result[:, i] = self._transform_column(X[:, i], self.lambdas_[i])
        return result

    def transform(self, X: np.ndarray) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        result = self._apply_transform(X)

        if self.standardize:
            result = self._scaler.transform(result)

        return result

    def fit_transform(self, X: np.ndarray, y=None) -> np.ndarray:
        """拟合并变换"""
        self.fit(X)
        return self.transform(X)


class QuantileTransformer:
    """
    分位数变换器

    将特征变换到均匀分布或正态分布。

    Args:
        n_quantiles: 分位数数量
        output_distribution: 输出分布 ('uniform', 'normal')
        random_state: 随机种子

    Examples:
        >>> transformer = QuantileTransformer(output_distribution='normal')
        >>> X_transformed = transformer.fit_transform(X)
    """

    def __init__(self, n_quantiles: int = 1000,
                 output_distribution: str = 'uniform',
                 random_state: int = None):
        self.n_quantiles = n_quantiles
        self.output_distribution = output_distribution
        self.random_state = random_state
        self.quantiles_ = None
        self.n_features_in_ = None

    def fit(self, X: np.ndarray, y=None) -> 'QuantileTransformer':
        """拟合变换器"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        self.n_features_in_ = X.shape[1]

        references = np.linspace(0, 1, self.n_quantiles)
        self.quantiles_ = np.zeros((self.n_quantiles, X.shape[1]))

        for i in range(X.shape[1]):
            self.quantiles_[:, i] = np.percentile(X[:, i], references * 100)

        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        result = np.zeros_like(X)

        for i in range(X.shape[1]):
            quantiles = self.quantiles_[:, i]

            for j in range(X.shape[0]):
                idx = np.searchsorted(quantiles, X[j, i])
                if idx == 0:
                    result[j, i] = 0.0
                elif idx == len(quantiles):
                    result[j, i] = 1.0
                else:
                    frac = (X[j, i] - quantiles[idx-1]) / (quantiles[idx] - quantiles[idx-1] + 1e-10)
                    result[j, i] = (idx - 1 + frac) / (len(quantiles) - 1)

        if self.output_distribution == 'normal':
            result = np.clip(result, 1e-6, 1 - 1e-6)
            result = self._ppf_normal(result)

        return result

    def _ppf_normal(self, q: np.ndarray) -> np.ndarray:
        """正态分布的分位数函数（逆 CDF）"""
        a = [
            -3.969683028665376e+01, 2.209460984245205e+02,
            -2.759285104469687e+02, 1.383577518672690e+02,
            -3.066479806614716e+01, 2.506628277459239e+00
        ]
        b = [
            -5.447609879822406e+01, 1.615858368580409e+02,
            -1.556989798598866e+02, 6.680131188771972e+01,
            -1.328068155288572e+01
        ]
        c = [
            -7.784894002430293e-03, -3.223964580411365e-01,
            -2.400758277161838e+00, -2.549732539343734e+00,
            4.374664141464968e+00, 2.938163982698783e+00
        ]
        d = [
            7.784695709041462e-03, 3.224671290700398e-01,
            2.445134137142996e+00, 3.754408661907416e+00
        ]

        p_low = 0.02425
        p_high = 1 - p_low

        result = np.zeros_like(q)

        mask = q < p_low
        if np.any(mask):
            t = np.sqrt(-2 * np.log(q[mask]))
            result[mask] = (((((c[0]*t+c[1])*t+c[2])*t+c[3])*t+c[4])*t+c[5]) / \
                          ((((d[0]*t+d[1])*t+d[2])*t+d[3])*t+1)

        mask = (q >= p_low) & (q <= p_high)
        if np.any(mask):
            t = q[mask] - 0.5
            t2 = t * t
            result[mask] = (((((a[0]*t2+a[1])*t2+a[2])*t2+a[3])*t2+a[4])*t2+a[5]) * t / \
                          (((((b[0]*t2+b[1])*t2+b[2])*t2+b[3])*t2+b[4])*t2+1)

        mask = q > p_high
        if np.any(mask):
            t = np.sqrt(-2 * np.log(1 - q[mask]))
            result[mask] = -(((((c[0]*t+c[1])*t+c[2])*t+c[3])*t+c[4])*t+c[5]) / \
                           ((((d[0]*t+d[1])*t+d[2])*t+d[3])*t+1)

        return result

    def fit_transform(self, X: np.ndarray, y=None) -> np.ndarray:
        """拟合并变换"""
        self.fit(X)
        return self.transform(X)


# ==================== 第五部分：特征选择 ====================

class VarianceThreshold:
    """
    方差阈值特征选择

    移除方差低于阈值的特征。

    Args:
        threshold: 方差阈值

    Examples:
        >>> selector = VarianceThreshold(threshold=0.1)
        >>> X_selected = selector.fit_transform(X)
    """

    def __init__(self, threshold: float = 0.0):
        self.threshold = threshold
        self.variances_ = None
        self.support_ = None
        self.n_features_in_ = None

    def fit(self, X: np.ndarray, y=None) -> 'VarianceThreshold':
        """拟合选择器"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        self.n_features_in_ = X.shape[1]
        self.variances_ = np.var(X, axis=0)
        self.support_ = self.variances_ > self.threshold

        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        return X[:, self.support_]

    def fit_transform(self, X: np.ndarray, y=None) -> np.ndarray:
        """拟合并变换"""
        self.fit(X)
        return self.transform(X)

    def get_support(self, indices: bool = False):
        """获取选中特征"""
        if indices:
            return np.where(self.support_)[0]
        return self.support_


class SelectKBest:
    """
    选择 K 个最佳特征

    根据评分函数选择 K 个最高分的特征。

    Args:
        score_func: 评分函数
        k: 选择的特征数量

    Examples:
        >>> selector = SelectKBest(score_func=f_classif, k=5)
        >>> X_selected = selector.fit_transform(X, y)
    """

    def __init__(self, score_func: Callable = None, k: int = 10):
        self.score_func = score_func
        self.k = k
        self.scores_ = None
        self.pvalues_ = None
        self.support_ = None
        self.n_features_in_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'SelectKBest':
        """拟合选择器"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        self.n_features_in_ = X.shape[1]

        if self.score_func is None:
            self.score_func = f_classif

        result = self.score_func(X, y)
        if isinstance(result, tuple):
            self.scores_, self.pvalues_ = result
        else:
            self.scores_ = result
            self.pvalues_ = None

        k = min(self.k, X.shape[1])
        top_k = np.argsort(self.scores_)[::-1][:k]
        self.support_ = np.zeros(X.shape[1], dtype=bool)
        self.support_[top_k] = True

        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """变换数据"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        return X[:, self.support_]

    def fit_transform(self, X: np.ndarray, y: np.ndarray) -> np.ndarray:
        """拟合并变换"""
        self.fit(X, y)
        return self.transform(X)

    def get_support(self, indices: bool = False):
        """获取选中特征"""
        if indices:
            return np.where(self.support_)[0]
        return self.support_


def f_classif(X: np.ndarray, y: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """ANOVA F-值（分类）"""
    X = np.asarray(X, dtype=float)
    y = np.asarray(y)

    classes = np.unique(y)
    n_classes = len(classes)
    n_samples, n_features = X.shape

    f_scores = np.zeros(n_features)
    p_values = np.zeros(n_features)

    for i in range(n_features):
        groups = [X[y == c, i] for c in classes]

        grand_mean = np.mean(X[:, i])
        ss_between = sum(len(g) * (np.mean(g) - grand_mean) ** 2 for g in groups)
        df_between = n_classes - 1

        ss_within = sum(np.sum((g - np.mean(g)) ** 2) for g in groups)
        df_within = n_samples - n_classes

        if ss_within == 0:
            f_scores[i] = 0
            p_values[i] = 1.0
        else:
            f_scores[i] = (ss_between / df_between) / (ss_within / df_within)
            p_values[i] = 1.0 / (1 + f_scores[i])

    return f_scores, p_values


def f_regression(X: np.ndarray, y: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """F-值（回归）"""
    X = np.asarray(X, dtype=float)
    y = np.asarray(y, dtype=float)

    n_samples, n_features = X.shape

    correlation = np.zeros(n_features)
    for i in range(n_features):
        x = X[:, i]
        correlation[i] = np.corrcoef(x, y)[0, 1]

    correlation_sq = correlation ** 2
    deg_of_freedom = n_samples - 2
    f_scores = correlation_sq / (1 - correlation_sq + 1e-10) * deg_of_freedom

    p_values = 1.0 / (1 + f_scores)

    return f_scores, p_values


def mutual_info_classif(X: np.ndarray, y: np.ndarray,
                        n_neighbors: int = 3) -> np.ndarray:
    """互信息（分类）"""
    X = np.asarray(X, dtype=float)
    y = np.asarray(y)

    n_samples, n_features = X.shape
    classes = np.unique(y)

    mi_scores = np.zeros(n_features)

    for i in range(n_features):
        x = X[:, i]
        n_bins = min(10, n_samples // 5)
        x_binned = np.digitize(x, np.linspace(x.min(), x.max(), n_bins))

        for xi in range(1, n_bins + 1):
            for c in classes:
                p_xy = np.sum((x_binned == xi) & (y == c)) / n_samples
                p_x = np.sum(x_binned == xi) / n_samples
                p_y = np.sum(y == c) / n_samples

                if p_xy > 0 and p_x > 0 and p_y > 0:
                    mi_scores[i] += p_xy * np.log(p_xy / (p_x * p_y))

    return mi_scores


# ==================== 导出 ====================

__all__ = [
    # 缩放器
    'StandardScaler', 'MinMaxScaler', 'MaxAbsScaler', 'RobustScaler', 'Normalizer',

    # 编码器
    'LabelEncoder', 'OneHotEncoder', 'OrdinalEncoder', 'LabelBinarizer',

    # 缺失值处理
    'SimpleImputer', 'KNNImputer',

    # 特征变换
    'PolynomialFeatures', 'Binarizer', 'FunctionTransformer',
    'PowerTransformer', 'QuantileTransformer',

    # 特征选择
    'VarianceThreshold', 'SelectKBest',
    'f_classif', 'f_regression', 'mutual_info_classif',
]
