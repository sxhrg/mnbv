"""
HaLa 模型选择库

完全对标 scikit-learn 的模型选择功能。

数据划分：
- train_test_split
- K-Fold 交叉验证
- 分层 K-Fold
- 留一交叉验证
- 时间序列划分

超参数搜索：
- 网格搜索
- 随机搜索
- 贝叶斯优化

模型选择：
- 交叉验证评分
- 学习曲线
- 验证曲线

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Dict, Any, Iterator


# ==================== 第一部分：数据划分 ====================

def train_test_split(*arrays, test_size: float = 0.25,
                     train_size: float = None,
                     random_state: int = None,
                     shuffle: bool = True,
                     stratify: np.ndarray = None) -> List[np.ndarray]:
    """
    划分训练集和测试集

    Args:
        *arrays: 要划分的数组
        test_size: 测试集比例
        train_size: 训练集比例（与 test_size 互补）
        random_state: 随机种子
        shuffle: 是否打乱
        stratify: 分层依据

    Returns:
        划分后的数组列表

    Examples:
        >>> X_train, X_test, y_train, y_test = train_test_split(X, y, test_size=0.2)
    """
    if len(arrays) == 0:
        raise ValueError("至少需要一个数组")

    n = len(arrays[0])
    for arr in arrays:
        if len(arr) != n:
            raise ValueError("所有数组长度必须相同")

    if random_state is not None:
        np.random.seed(random_state)

    if train_size is not None:
        test_size = 1 - train_size

    n_test = int(n * test_size)
    n_train = n - n_test

    if stratify is not None:
        # 分层划分
        train_indices = []
        test_indices = []

        classes = np.unique(stratify)
        for c in classes:
            class_indices = np.where(stratify == c)[0]
            if shuffle:
                np.random.shuffle(class_indices)

            n_class = len(class_indices)
            n_class_test = int(n_class * test_size)

            test_indices.extend(class_indices[:n_class_test])
            train_indices.extend(class_indices[n_class_test:])

        train_indices = np.array(train_indices)
        test_indices = np.array(test_indices)

        if shuffle:
            np.random.shuffle(train_indices)
            np.random.shuffle(test_indices)
    else:
        indices = np.arange(n)
        if shuffle:
            np.random.shuffle(indices)

        test_indices = indices[:n_test]
        train_indices = indices[n_test:]

    result = []
    for arr in arrays:
        arr = np.asarray(arr)
        result.append(arr[train_indices])
        result.append(arr[test_indices])

    return result


class KFold:
    """
    K-Fold 交叉验证

    Args:
        n_splits: 折数
        shuffle: 是否打乱
        random_state: 随机种子

    Examples:
        >>> kf = KFold(n_splits=5)
        >>> for train_idx, test_idx in kf.split(X):
        ...     X_train, X_test = X[train_idx], X[test_idx]
    """

    def __init__(self, n_splits: int = 5, shuffle: bool = False,
                 random_state: int = None):
        self.n_splits = n_splits
        self.shuffle = shuffle
        self.random_state = random_state

    def split(self, X: np.ndarray, y: np.ndarray = None) -> Iterator[Tuple[np.ndarray, np.ndarray]]:
        """生成训练/测试索引"""
        n = len(X)
        indices = np.arange(n)

        if self.shuffle:
            if self.random_state is not None:
                np.random.seed(self.random_state)
            np.random.shuffle(indices)

        fold_sizes = np.full(self.n_splits, n // self.n_splits, dtype=int)
        fold_sizes[:n % self.n_splits] += 1

        current = 0
        for fold_size in fold_sizes:
            test_indices = indices[current:current + fold_size]
            train_indices = np.concatenate([indices[:current], indices[current + fold_size:]])
            yield train_indices, test_indices
            current += fold_size

    def get_n_splits(self) -> int:
        return self.n_splits


class StratifiedKFold:
    """
    分层 K-Fold 交叉验证

    保持每折中各类别的比例与整体一致。

    Args:
        n_splits: 折数
        shuffle: 是否打乱
        random_state: 随机种子
    """

    def __init__(self, n_splits: int = 5, shuffle: bool = False,
                 random_state: int = None):
        self.n_splits = n_splits
        self.shuffle = shuffle
        self.random_state = random_state

    def split(self, X: np.ndarray, y: np.ndarray) -> Iterator[Tuple[np.ndarray, np.ndarray]]:
        """生成分层训练/测试索引"""
        n = len(X)
        y = np.asarray(y)
        classes = np.unique(y)

        if self.random_state is not None:
            np.random.seed(self.random_state)

        # 按类别分组
        class_indices = {c: np.where(y == c)[0] for c in classes}

        if self.shuffle:
            for c in classes:
                np.random.shuffle(class_indices[c])

        # 为每个类别创建折
        class_folds = {}
        for c in classes:
            indices = class_indices[c]
            n_c = len(indices)
            fold_sizes = np.full(self.n_splits, n_c // self.n_splits, dtype=int)
            fold_sizes[:n_c % self.n_splits] += 1

            folds = []
            current = 0
            for fold_size in fold_sizes:
                folds.append(indices[current:current + fold_size])
                current += fold_size
            class_folds[c] = folds

        # 合并折
        for i in range(self.n_splits):
            test_indices = np.concatenate([class_folds[c][i] for c in classes])
            train_indices = np.array([j for j in range(n) if j not in test_indices])

            if self.shuffle:
                np.random.shuffle(test_indices)
                np.random.shuffle(train_indices)

            yield train_indices, test_indices

    def get_n_splits(self) -> int:
        return self.n_splits


class LeaveOneOut:
    """
    留一交叉验证

    每次使用一个样本作为测试集。
    """

    def split(self, X: np.ndarray, y: np.ndarray = None) -> Iterator[Tuple[np.ndarray, np.ndarray]]:
        """生成训练/测试索引"""
        n = len(X)
        for i in range(n):
            train_indices = np.concatenate([np.arange(i), np.arange(i + 1, n)])
            test_indices = np.array([i])
            yield train_indices, test_indices

    def get_n_splits(self, X: np.ndarray = None) -> int:
        if X is not None:
            return len(X)
        return 0


class TimeSeriesSplit:
    """
    时间序列交叉验证

    考虑时间顺序，训练集始终在测试集之前。

    Args:
        n_splits: 折数
        max_train_size: 最大训练集大小
        test_size: 测试集大小
        gap: 训练集和测试集之间的间隔
    """

    def __init__(self, n_splits: int = 5, max_train_size: int = None,
                 test_size: int = None, gap: int = 0):
        self.n_splits = n_splits
        self.max_train_size = max_train_size
        self.test_size = test_size
        self.gap = gap

    def split(self, X: np.ndarray, y: np.ndarray = None) -> Iterator[Tuple[np.ndarray, np.ndarray]]:
        """生成时间序列训练/测试索引"""
        n = len(X)

        if self.test_size is not None:
            test_size = self.test_size
        else:
            test_size = n // (self.n_splits + 1)

        for i in range(self.n_splits):
            test_start = n - (self.n_splits - i) * test_size
            test_end = test_start + test_size

            train_end = test_start - self.gap
            train_start = 0

            if self.max_train_size is not None:
                train_start = max(0, train_end - self.max_train_size)

            if train_end <= train_start:
                continue

            train_indices = np.arange(train_start, train_end)
            test_indices = np.arange(test_start, test_end)

            yield train_indices, test_indices

    def get_n_splits(self) -> int:
        return self.n_splits


class ShuffleSplit:
    """
    随机置换交叉验证

    Args:
        n_splits: 划分次数
        test_size: 测试集比例
        train_size: 训练集比例
        random_state: 随机种子
    """

    def __init__(self, n_splits: int = 10, test_size: float = 0.1,
                 train_size: float = None, random_state: int = None):
        self.n_splits = n_splits
        self.test_size = test_size
        self.train_size = train_size
        self.random_state = random_state

    def split(self, X: np.ndarray, y: np.ndarray = None) -> Iterator[Tuple[np.ndarray, np.ndarray]]:
        """生成随机训练/测试索引"""
        n = len(X)

        if self.random_state is not None:
            np.random.seed(self.random_state)

        n_test = int(n * self.test_size)
        if self.train_size is not None:
            n_train = int(n * self.train_size)
        else:
            n_train = n - n_test

        for _ in range(self.n_splits):
            indices = np.random.permutation(n)
            test_indices = indices[:n_test]
            train_indices = indices[n_test:n_test + n_train]
            yield train_indices, test_indices

    def get_n_splits(self) -> int:
        return self.n_splits


class RepeatedKFold:
    """
    重复 K-Fold 交叉验证

    Args:
        n_splits: 每次的折数
        n_repeats: 重复次数
        random_state: 随机种子
    """

    def __init__(self, n_splits: int = 5, n_repeats: int = 10,
                 random_state: int = None):
        self.n_splits = n_splits
        self.n_repeats = n_repeats
        self.random_state = random_state

    def split(self, X: np.ndarray, y: np.ndarray = None) -> Iterator[Tuple[np.ndarray, np.ndarray]]:
        """生成重复 K-Fold 索引"""
        for rep in range(self.n_repeats):
            if self.random_state is not None:
                seed = self.random_state + rep
            else:
                seed = None

            kf = KFold(n_splits=self.n_splits, shuffle=True, random_state=seed)
            for train_idx, test_idx in kf.split(X, y):
                yield train_idx, test_idx

    def get_n_splits(self) -> int:
        return self.n_splits * self.n_repeats


class GroupKFold:
    """
    分组 K-Fold 交叉验证

    同一组的样本不会同时出现在训练集和测试集中。

    Args:
        n_splits: 折数
    """

    def __init__(self, n_splits: int = 5):
        self.n_splits = n_splits

    def split(self, X: np.ndarray, y: np.ndarray = None,
              groups: np.ndarray = None) -> Iterator[Tuple[np.ndarray, np.ndarray]]:
        """生成分组训练/测试索引"""
        if groups is None:
            raise ValueError("必须提供 groups 参数")

        groups = np.asarray(groups)
        unique_groups = np.unique(groups)
        n_groups = len(unique_groups)

        if n_groups < self.n_splits:
            raise ValueError(f"组数 ({n_groups}) 少于折数 ({self.n_splits})")

        # 将组分配到各折
        fold_sizes = np.full(self.n_splits, n_groups // self.n_splits, dtype=int)
        fold_sizes[:n_groups % self.n_splits] += 1

        current = 0
        for fold_size in fold_sizes:
            test_groups = unique_groups[current:current + fold_size]
            test_mask = np.isin(groups, test_groups)

            test_indices = np.where(test_mask)[0]
            train_indices = np.where(~test_mask)[0]

            yield train_indices, test_indices
            current += fold_size

    def get_n_splits(self) -> int:
        return self.n_splits


# ==================== 第二部分：交叉验证评分 ====================

def cross_val_score(estimator, X: np.ndarray, y: np.ndarray = None,
                    cv: int = 5, scoring: str = None,
                    groups: np.ndarray = None) -> np.ndarray:
    """
    交叉验证评分

    Args:
        estimator: 估计器
        X: 特征矩阵
        y: 目标向量
        cv: 折数或交叉验证对象
        scoring: 评分方法
        groups: 分组

    Returns:
        各折的分数

    Examples:
        >>> scores = cross_val_score(model, X, y, cv=5)
        >>> print(f"Mean: {scores.mean():.3f} (+/- {scores.std():.3f})")
    """
    X = np.asarray(X)
    if y is not None:
        y = np.asarray(y)

    if isinstance(cv, int):
        cv = KFold(n_splits=cv, shuffle=True)

    scores = []

    for train_idx, test_idx in cv.split(X, y, groups):
        X_train, X_test = X[train_idx], X[test_idx]
        y_train, y_test = y[train_idx], y[test_idx]

        # 克隆估计器
        est = _clone_estimator(estimator)

        # 拟合和评分
        est.fit(X_train, y_train)
        score = est.score(X_test, y_test)
        scores.append(score)

    return np.array(scores)


def cross_val_predict(estimator, X: np.ndarray, y: np.ndarray = None,
                      cv: int = 5, method: str = 'predict') -> np.ndarray:
    """
    交叉验证预测

    Args:
        estimator: 估计器
        X: 特征矩阵
        y: 目标向量
        cv: 折数
        method: 预测方法 ('predict', 'predict_proba')

    Returns:
        交叉验证预测结果
    """
    X = np.asarray(X)
    if y is not None:
        y = np.asarray(y)

    if isinstance(cv, int):
        cv = KFold(n_splits=cv, shuffle=True)

    n = len(X)
    predictions = None

    for train_idx, test_idx in cv.split(X, y):
        X_train, X_test = X[train_idx], X[test_idx]
        y_train = y[train_idx]

        est = _clone_estimator(estimator)
        est.fit(X_train, y_train)

        if method == 'predict':
            pred = est.predict(X_test)
        elif method == 'predict_proba':
            pred = est.predict_proba(X_test)
        else:
            pred = getattr(est, method)(X_test)

        if predictions is None:
            if pred.ndim == 1:
                predictions = np.zeros(n, dtype=pred.dtype)
            else:
                predictions = np.zeros((n, pred.shape[1]), dtype=pred.dtype)

        predictions[test_idx] = pred

    return predictions


def _clone_estimator(estimator):
    """克隆估计器"""
    params = {}
    for attr in dir(estimator):
        if not attr.startswith('_') and not callable(getattr(estimator, attr)):
            try:
                val = getattr(estimator, attr)
                if not isinstance(val, np.ndarray):
                    params[attr] = val
            except:
                pass

    return estimator.__class__(**{k: v for k, v in params.items()
                                   if k in estimator.__init__.__code__.co_varnames})


# ==================== 第三部分：超参数搜索 ====================

class GridSearchCV:
    """
    网格搜索交叉验证

    Args:
        estimator: 估计器
        param_grid: 参数网格
        cv: 交叉验证折数
        scoring: 评分方法
        refit: 是否用最佳参数重新拟合

    Examples:
        >>> param_grid = {'C': [0.1, 1, 10], 'kernel': ['linear', 'rbf']}
        >>> grid = GridSearchCV(SVC(), param_grid, cv=5)
        >>> grid.fit(X, y)
        >>> print(grid.best_params_)
    """

    def __init__(self, estimator, param_grid: Dict,
                 cv: int = 5, scoring: str = None,
                 refit: bool = True, verbose: int = 0):
        self.estimator = estimator
        self.param_grid = param_grid
        self.cv = cv
        self.scoring = scoring
        self.refit = refit
        self.verbose = verbose

        self.best_params_ = None
        self.best_score_ = None
        self.best_estimator_ = None
        self.cv_results_ = None

    def fit(self, X: np.ndarray, y: np.ndarray = None) -> 'GridSearchCV':
        """拟合网格搜索"""
        X = np.asarray(X)
        if y is not None:
            y = np.asarray(y)

        # 生成参数组合
        param_combinations = self._generate_param_combinations()

        results = {
            'params': [],
            'mean_test_score': [],
            'std_test_score': [],
            'rank_test_score': []
        }

        best_score = -np.inf
        best_params = None

        for i, params in enumerate(param_combinations):
            if self.verbose > 0:
                print(f"Fitting {i+1}/{len(param_combinations)}: {params}")

            # 设置参数并交叉验证
            est = _clone_estimator(self.estimator)
            for k, v in params.items():
                setattr(est, k, v)

            scores = cross_val_score(est, X, y, cv=self.cv)

            mean_score = np.mean(scores)
            std_score = np.std(scores)

            results['params'].append(params)
            results['mean_test_score'].append(mean_score)
            results['std_test_score'].append(std_score)

            if mean_score > best_score:
                best_score = mean_score
                best_params = params

        # 排名
        scores = np.array(results['mean_test_score'])
        ranks = len(scores) - np.argsort(np.argsort(scores))
        results['rank_test_score'] = ranks.tolist()

        self.cv_results_ = results
        self.best_params_ = best_params
        self.best_score_ = best_score

        # 重新拟合
        if self.refit:
            self.best_estimator_ = _clone_estimator(self.estimator)
            for k, v in best_params.items():
                setattr(self.best_estimator_, k, v)
            self.best_estimator_.fit(X, y)

        return self

    def _generate_param_combinations(self) -> List[Dict]:
        """生成参数组合"""
        keys = list(self.param_grid.keys())
        values = list(self.param_grid.values())

        combinations = []
        self._generate_combinations(keys, values, 0, {}, combinations)

        return combinations

    def _generate_combinations(self, keys, values, idx, current, results):
        """递归生成组合"""
        if idx == len(keys):
            results.append(current.copy())
            return

        for v in values[idx]:
            current[keys[idx]] = v
            self._generate_combinations(keys, values, idx + 1, current, results)

    def predict(self, X: np.ndarray) -> np.ndarray:
        """使用最佳估计器预测"""
        return self.best_estimator_.predict(X)

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """使用最佳估计器评分"""
        return self.best_estimator_.score(X, y)


class RandomizedSearchCV:
    """
    随机搜索交叉验证

    Args:
        estimator: 估计器
        param_distributions: 参数分布
        n_iter: 采样次数
        cv: 交叉验证折数
        random_state: 随机种子

    Examples:
        >>> param_dist = {'C': [0.1, 1, 10], 'gamma': uniform(0.001, 0.1)}
        >>> search = RandomizedSearchCV(SVC(), param_dist, n_iter=10)
        >>> search.fit(X, y)
    """

    def __init__(self, estimator, param_distributions: Dict,
                 n_iter: int = 10, cv: int = 5,
                 random_state: int = None, refit: bool = True):
        self.estimator = estimator
        self.param_distributions = param_distributions
        self.n_iter = n_iter
        self.cv = cv
        self.random_state = random_state
        self.refit = refit

        self.best_params_ = None
        self.best_score_ = None
        self.best_estimator_ = None
        self.cv_results_ = None

    def fit(self, X: np.ndarray, y: np.ndarray = None) -> 'RandomizedSearchCV':
        """拟合随机搜索"""
        if self.random_state is not None:
            np.random.seed(self.random_state)

        X = np.asarray(X)
        if y is not None:
            y = np.asarray(y)

        results = {
            'params': [],
            'mean_test_score': [],
            'std_test_score': [],
            'rank_test_score': []
        }

        best_score = -np.inf
        best_params = None

        for i in range(self.n_iter):
            # 随机采样参数
            params = {}
            for k, v in self.param_distributions.items():
                if isinstance(v, list):
                    params[k] = np.random.choice(v)
                elif hasattr(v, 'rvs'):
                    params[k] = v.rvs()
                else:
                    params[k] = v

            est = _clone_estimator(self.estimator)
            for k, v in params.items():
                setattr(est, k, v)

            scores = cross_val_score(est, X, y, cv=self.cv)

            mean_score = np.mean(scores)
            std_score = np.std(scores)

            results['params'].append(params)
            results['mean_test_score'].append(mean_score)
            results['std_test_score'].append(std_score)

            if mean_score > best_score:
                best_score = mean_score
                best_params = params

        # 排名
        scores = np.array(results['mean_test_score'])
        ranks = len(scores) - np.argsort(np.argsort(scores))
        results['rank_test_score'] = ranks.tolist()

        self.cv_results_ = results
        self.best_params_ = best_params
        self.best_score_ = best_score

        if self.refit:
            self.best_estimator_ = _clone_estimator(self.estimator)
            for k, v in best_params.items():
                setattr(self.best_estimator_, k, v)
            self.best_estimator_.fit(X, y)

        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        """使用最佳估计器预测"""
        return self.best_estimator_.predict(X)

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """使用最佳估计器评分"""
        return self.best_estimator_.score(X, y)


# ==================== 第四部分：学习曲线 ====================

def learning_curve(estimator, X: np.ndarray, y: np.ndarray,
                   train_sizes: np.ndarray = None,
                   cv: int = 5, scoring: str = None) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    计算学习曲线

    Args:
        estimator: 估计器
        X: 特征矩阵
        y: 目标向量
        train_sizes: 训练集大小列表
        cv: 交叉验证折数
        scoring: 评分方法

    Returns:
        (train_sizes, train_scores, test_scores)

    Examples:
        >>> sizes, train_s, test_s = learning_curve(model, X, y)
    """
    X = np.asarray(X)
    y = np.asarray(y)
    n = len(X)

    if train_sizes is None:
        train_sizes = np.linspace(0.1, 1.0, 10)

    if isinstance(cv, int):
        cv_obj = KFold(n_splits=cv, shuffle=True)
    else:
        cv_obj = cv

    train_scores_list = []
    test_scores_list = []

    for size in train_sizes:
        n_train = int(n * size * (1 - 1/cv))

        train_scores = []
        test_scores = []

        for train_idx, test_idx in cv_obj.split(X, y):
            # 使用部分训练数据
            train_idx = train_idx[:n_train]

            X_train, X_test = X[train_idx], X[test_idx]
            y_train, y_test = y[train_idx], y[test_idx]

            est = _clone_estimator(estimator)
            est.fit(X_train, y_train)

            train_scores.append(est.score(X_train, y_train))
            test_scores.append(est.score(X_test, y_test))

        train_scores_list.append(train_scores)
        test_scores_list.append(test_scores)

    return (train_sizes,
            np.array(train_scores_list),
            np.array(test_scores_list))


def validation_curve(estimator, X: np.ndarray, y: np.ndarray,
                     param_name: str, param_range: np.ndarray,
                     cv: int = 5) -> Tuple[np.ndarray, np.ndarray]:
    """
    计算验证曲线

    Args:
        estimator: 估计器
        X: 特征矩阵
        y: 目标向量
        param_name: 参数名称
        param_range: 参数值范围
        cv: 交叉验证折数

    Returns:
        (train_scores, test_scores)

    Examples:
        >>> train_s, test_s = validation_curve(model, X, y, 'C', [0.1, 1, 10])
    """
    X = np.asarray(X)
    y = np.asarray(y)

    if isinstance(cv, int):
        cv_obj = KFold(n_splits=cv, shuffle=True)
    else:
        cv_obj = cv

    train_scores_list = []
    test_scores_list = []

    for param_value in param_range:
        train_scores = []
        test_scores = []

        for train_idx, test_idx in cv_obj.split(X, y):
            X_train, X_test = X[train_idx], X[test_idx]
            y_train, y_test = y[train_idx], y[test_idx]

            est = _clone_estimator(estimator)
            setattr(est, param_name, param_value)
            est.fit(X_train, y_train)

            train_scores.append(est.score(X_train, y_train))
            test_scores.append(est.score(X_test, y_test))

        train_scores_list.append(train_scores)
        test_scores_list.append(test_scores)

    return np.array(train_scores_list), np.array(test_scores_list)


# ==================== 第五部分：参数分布 ====================

class ParameterSampler:
    """参数采样器"""

    def __init__(self, param_distributions: Dict, n_iter: int,
                 random_state: int = None):
        self.param_distributions = param_distributions
        self.n_iter = n_iter
        self.random_state = random_state

    def __iter__(self):
        if self.random_state is not None:
            np.random.seed(self.random_state)

        for _ in range(self.n_iter):
            params = {}
            for k, v in self.param_distributions.items():
                if isinstance(v, list):
                    params[k] = np.random.choice(v)
                elif hasattr(v, 'rvs'):
                    params[k] = v.rvs()
                else:
                    params[k] = v
            yield params


class uniform:
    """均匀分布"""

    def __init__(self, low: float, high: float):
        self.low = low
        self.high = high

    def rvs(self, size: int = None):
        return np.random.uniform(self.low, self.high, size)


class loguniform:
    """对数均匀分布"""

    def __init__(self, low: float, high: float):
        self.low = low
        self.high = high

    def rvs(self, size: int = None):
        log_low = np.log(self.low)
        log_high = np.log(self.high)
        return np.exp(np.random.uniform(log_low, log_high, size))


class randint:
    """随机整数"""

    def __init__(self, low: int, high: int):
        self.low = low
        self.high = high

    def rvs(self, size: int = None):
        return np.random.randint(self.low, self.high, size)


# ==================== 导出 ====================

__all__ = [
    # 数据划分
    'train_test_split',
    'KFold', 'StratifiedKFold', 'LeaveOneOut',
    'TimeSeriesSplit', 'ShuffleSplit', 'RepeatedKFold', 'GroupKFold',

    # 交叉验证
    'cross_val_score', 'cross_val_predict',

    # 超参数搜索
    'GridSearchCV', 'RandomizedSearchCV',

    # 学习曲线
    'learning_curve', 'validation_curve',

    # 参数分布
    'ParameterSampler', 'uniform', 'loguniform', 'randint',
]
