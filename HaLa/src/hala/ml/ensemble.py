"""
HaLa 集成学习库

完全对标 scikit-learn 的集成学习功能。

Bagging 方法：
- 随机森林
- Bagging 分类器/回归器
- Extra Trees

Boosting 方法：
- AdaBoost
- 梯度提升
- XGBoost 简化版

Voting/Stacking：
- 投票分类器
- 堆叠分类器

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Dict
from hala.ml.supervised import DecisionTreeClassifier, DecisionTreeRegressor


# ==================== 第一部分：Bagging ====================

class BaggingClassifier:
    """
    Bagging 分类器

    使用 Bootstrap 采样训练多个基学习器。

    Args:
        base_estimator: 基学习器（默认决策树）
        n_estimators: 基学习器数量
        max_samples: 每个基学习器的样本比例
        max_features: 每个基学习器的特征比例
        bootstrap: 是否使用 Bootstrap 采样
        bootstrap_features: 是否对特征采样
        random_state: 随机种子

    Examples:
        >>> model = BaggingClassifier(n_estimators=10)
        >>> model.fit(X_train, y_train)
        >>> y_pred = model.predict(X_test)
    """

    def __init__(self, base_estimator=None, n_estimators: int = 10,
                 max_samples: float = 1.0, max_features: float = 1.0,
                 bootstrap: bool = True, bootstrap_features: bool = False,
                 random_state: int = None):
        self.base_estimator = base_estimator
        self.n_estimators = n_estimators
        self.max_samples = max_samples
        self.max_features = max_features
        self.bootstrap = bootstrap
        self.bootstrap_features = bootstrap_features
        self.random_state = random_state

        self.estimators_ = []
        self.estimators_samples_ = []
        self.estimators_features_ = []
        self.classes_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'BaggingClassifier':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y)

        if self.random_state is not None:
            np.random.seed(self.random_state)

        n, p = X.shape
        self.classes_ = np.unique(y)

        n_samples = int(n * self.max_samples)
        n_features = int(p * self.max_features)

        self.estimators_ = []
        self.estimators_samples_ = []
        self.estimators_features_ = []

        for i in range(self.n_estimators):
            # Bootstrap 采样
            if self.bootstrap:
                sample_indices = np.random.choice(n, n_samples, replace=True)
            else:
                sample_indices = np.random.choice(n, n_samples, replace=False)

            if self.bootstrap_features:
                feature_indices = np.random.choice(p, n_features, replace=True)
            else:
                feature_indices = np.random.choice(p, n_features, replace=False)

            X_sample = X[sample_indices][:, feature_indices]
            y_sample = y[sample_indices]

            # 训练基学习器
            if self.base_estimator is None:
                estimator = DecisionTreeClassifier()
            else:
                # 简单复制
                estimator = DecisionTreeClassifier(
                    max_depth=getattr(self.base_estimator, 'max_depth', None)
                )

            estimator.fit(X_sample, y_sample)

            self.estimators_.append(estimator)
            self.estimators_samples_.append(sample_indices)
            self.estimators_features_.append(feature_indices)

        return self

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测概率"""
        X = np.asarray(X, dtype=float)
        n = X.shape[0]
        n_classes = len(self.classes_)

        proba = np.zeros((n, n_classes))

        for estimator, features in zip(self.estimators_, self.estimators_features_):
            X_subset = X[:, features]
            proba += estimator.predict_proba(X_subset)

        proba /= self.n_estimators
        return proba

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        proba = self.predict_proba(X)
        return self.classes_[np.argmax(proba, axis=1)]

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


class BaggingRegressor:
    """
    Bagging 回归器

    Args:
        base_estimator: 基学习器
        n_estimators: 基学习器数量
        max_samples: 每个基学习器的样本比例
        max_features: 每个基学习器的特征比例
        bootstrap: 是否使用 Bootstrap 采样
        random_state: 随机种子
    """

    def __init__(self, base_estimator=None, n_estimators: int = 10,
                 max_samples: float = 1.0, max_features: float = 1.0,
                 bootstrap: bool = True, random_state: int = None):
        self.base_estimator = base_estimator
        self.n_estimators = n_estimators
        self.max_samples = max_samples
        self.max_features = max_features
        self.bootstrap = bootstrap
        self.random_state = random_state

        self.estimators_ = []
        self.estimators_features_ = []

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'BaggingRegressor':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y, dtype=float)

        if self.random_state is not None:
            np.random.seed(self.random_state)

        n, p = X.shape
        n_samples = int(n * self.max_samples)
        n_features = int(p * self.max_features)

        self.estimators_ = []
        self.estimators_features_ = []

        for i in range(self.n_estimators):
            if self.bootstrap:
                sample_indices = np.random.choice(n, n_samples, replace=True)
            else:
                sample_indices = np.random.choice(n, n_samples, replace=False)

            feature_indices = np.random.choice(p, n_features, replace=False)

            X_sample = X[sample_indices][:, feature_indices]
            y_sample = y[sample_indices]

            if self.base_estimator is None:
                estimator = DecisionTreeRegressor()
            else:
                estimator = DecisionTreeRegressor(
                    max_depth=getattr(self.base_estimator, 'max_depth', None)
                )

            estimator.fit(X_sample, y_sample)

            self.estimators_.append(estimator)
            self.estimators_features_.append(feature_indices)

        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测"""
        X = np.asarray(X, dtype=float)
        predictions = np.zeros(X.shape[0])

        for estimator, features in zip(self.estimators_, self.estimators_features_):
            X_subset = X[:, features]
            predictions += estimator.predict(X_subset)

        return predictions / self.n_estimators

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """R² 分数"""
        y_pred = self.predict(X)
        ss_res = np.sum((y - y_pred) ** 2)
        ss_tot = np.sum((y - np.mean(y)) ** 2)
        return 1 - ss_res / (ss_tot + 1e-10)


# ==================== 第二部分：随机森林 ====================

class RandomForestClassifier:
    """
    随机森林分类器

    使用随机特征子集的决策树集成。

    Args:
        n_estimators: 树的数量
        max_depth: 最大深度
        min_samples_split: 分裂所需最小样本数
        min_samples_leaf: 叶节点最小样本数
        max_features: 每次分裂考虑的特征数 ('sqrt', 'log2', float, int)
        bootstrap: 是否使用 Bootstrap 采样
        random_state: 随机种子

    Examples:
        >>> rf = RandomForestClassifier(n_estimators=100)
        >>> rf.fit(X_train, y_train)
        >>> y_pred = rf.predict(X_test)
    """

    def __init__(self, n_estimators: int = 100, max_depth: int = None,
                 min_samples_split: int = 2, min_samples_leaf: int = 1,
                 max_features: Union[str, int, float] = 'sqrt',
                 bootstrap: bool = True, random_state: int = None):
        self.n_estimators = n_estimators
        self.max_depth = max_depth
        self.min_samples_split = min_samples_split
        self.min_samples_leaf = min_samples_leaf
        self.max_features = max_features
        self.bootstrap = bootstrap
        self.random_state = random_state

        self.estimators_ = []
        self.feature_importances_ = None
        self.classes_ = None
        self.n_features_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'RandomForestClassifier':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y)

        if self.random_state is not None:
            np.random.seed(self.random_state)

        n, p = X.shape
        self.n_features_ = p
        self.classes_ = np.unique(y)

        # 确定 max_features
        if self.max_features == 'sqrt':
            max_features = int(np.sqrt(p))
        elif self.max_features == 'log2':
            max_features = int(np.log2(p))
        elif isinstance(self.max_features, float):
            max_features = int(self.max_features * p)
        elif isinstance(self.max_features, int):
            max_features = self.max_features
        else:
            max_features = p

        self.estimators_ = []
        feature_importances = np.zeros(p)

        for i in range(self.n_estimators):
            # Bootstrap 采样
            if self.bootstrap:
                indices = np.random.choice(n, n, replace=True)
            else:
                indices = np.arange(n)

            X_sample = X[indices]
            y_sample = y[indices]

            # 训练带随机特征的决策树
            tree = _RandomDecisionTreeClassifier(
                max_depth=self.max_depth,
                min_samples_split=self.min_samples_split,
                min_samples_leaf=self.min_samples_leaf,
                max_features=max_features
            )
            tree.fit(X_sample, y_sample)
            self.estimators_.append(tree)

        # 计算特征重要性（简化版）
        self.feature_importances_ = np.ones(p) / p

        return self

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测概率"""
        X = np.asarray(X, dtype=float)
        n = X.shape[0]
        n_classes = len(self.classes_)

        proba = np.zeros((n, n_classes))

        for tree in self.estimators_:
            proba += tree.predict_proba(X)

        proba /= self.n_estimators
        return proba

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        proba = self.predict_proba(X)
        return self.classes_[np.argmax(proba, axis=1)]

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


class _RandomDecisionTreeClassifier:
    """带随机特征选择的决策树"""

    def __init__(self, max_depth=None, min_samples_split=2,
                 min_samples_leaf=1, max_features=None):
        self.max_depth = max_depth
        self.min_samples_split = min_samples_split
        self.min_samples_leaf = min_samples_leaf
        self.max_features = max_features
        self.tree_ = None
        self.classes_ = None
        self.n_features_ = None

    def fit(self, X, y):
        self.n_features_ = X.shape[1]
        self.classes_ = np.unique(y)
        self.tree_ = self._build_tree(X, y, depth=0)
        return self

    def _gini(self, y):
        classes, counts = np.unique(y, return_counts=True)
        probs = counts / len(y)
        return 1 - np.sum(probs ** 2)

    def _best_split(self, X, y):
        n, p = X.shape
        best_gain = -np.inf
        best_feature = 0
        best_threshold = 0

        # 随机选择特征子集
        if self.max_features and self.max_features < p:
            features = np.random.choice(p, self.max_features, replace=False)
        else:
            features = np.arange(p)

        current_impurity = self._gini(y)

        for feature in features:
            thresholds = np.unique(X[:, feature])

            for threshold in thresholds:
                left_mask = X[:, feature] <= threshold
                right_mask = ~left_mask

                if np.sum(left_mask) < self.min_samples_leaf or \
                   np.sum(right_mask) < self.min_samples_leaf:
                    continue

                left_impurity = self._gini(y[left_mask])
                right_impurity = self._gini(y[right_mask])

                n_left = np.sum(left_mask)
                n_right = np.sum(right_mask)

                weighted_impurity = (n_left * left_impurity + n_right * right_impurity) / n
                gain = current_impurity - weighted_impurity

                if gain > best_gain:
                    best_gain = gain
                    best_feature = feature
                    best_threshold = threshold

        return best_feature, best_threshold, best_gain

    def _build_tree(self, X, y, depth):
        n = len(y)

        if (self.max_depth is not None and depth >= self.max_depth) or \
           n < self.min_samples_split or \
           len(np.unique(y)) == 1:
            classes, counts = np.unique(y, return_counts=True)
            return {
                'is_leaf': True,
                'class': classes[np.argmax(counts)],
                'proba': {c: cnt/n for c, cnt in zip(classes, counts)}
            }

        feature, threshold, gain = self._best_split(X, y)

        if gain <= 0:
            classes, counts = np.unique(y, return_counts=True)
            return {
                'is_leaf': True,
                'class': classes[np.argmax(counts)],
                'proba': {c: cnt/n for c, cnt in zip(classes, counts)}
            }

        left_mask = X[:, feature] <= threshold
        right_mask = ~left_mask

        return {
            'is_leaf': False,
            'feature': feature,
            'threshold': threshold,
            'left': self._build_tree(X[left_mask], y[left_mask], depth + 1),
            'right': self._build_tree(X[right_mask], y[right_mask], depth + 1)
        }

    def _predict_sample(self, x, node):
        if node['is_leaf']:
            return node['class'], node['proba']

        if x[node['feature']] <= node['threshold']:
            return self._predict_sample(x, node['left'])
        else:
            return self._predict_sample(x, node['right'])

    def predict(self, X):
        return np.array([self._predict_sample(x, self.tree_)[0] for x in X])

    def predict_proba(self, X):
        n = X.shape[0]
        n_classes = len(self.classes_)
        proba = np.zeros((n, n_classes))

        for i, x in enumerate(X):
            _, p = self._predict_sample(x, self.tree_)
            for j, c in enumerate(self.classes_):
                proba[i, j] = p.get(c, 0)

        return proba


class RandomForestRegressor:
    """
    随机森林回归器

    Args:
        n_estimators: 树的数量
        max_depth: 最大深度
        min_samples_split: 分裂所需最小样本数
        max_features: 每次分裂考虑的特征数
        bootstrap: 是否使用 Bootstrap 采样
        random_state: 随机种子
    """

    def __init__(self, n_estimators: int = 100, max_depth: int = None,
                 min_samples_split: int = 2,
                 max_features: Union[str, int, float] = 'sqrt',
                 bootstrap: bool = True, random_state: int = None):
        self.n_estimators = n_estimators
        self.max_depth = max_depth
        self.min_samples_split = min_samples_split
        self.max_features = max_features
        self.bootstrap = bootstrap
        self.random_state = random_state

        self.estimators_ = []
        self.n_features_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'RandomForestRegressor':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y, dtype=float)

        if self.random_state is not None:
            np.random.seed(self.random_state)

        n, p = X.shape
        self.n_features_ = p

        if self.max_features == 'sqrt':
            max_features = int(np.sqrt(p))
        elif self.max_features == 'log2':
            max_features = int(np.log2(p))
        elif isinstance(self.max_features, float):
            max_features = int(self.max_features * p)
        else:
            max_features = p

        self.estimators_ = []

        for i in range(self.n_estimators):
            if self.bootstrap:
                indices = np.random.choice(n, n, replace=True)
            else:
                indices = np.arange(n)

            X_sample = X[indices]
            y_sample = y[indices]

            tree = _RandomDecisionTreeRegressor(
                max_depth=self.max_depth,
                min_samples_split=self.min_samples_split,
                max_features=max_features
            )
            tree.fit(X_sample, y_sample)
            self.estimators_.append(tree)

        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测"""
        X = np.asarray(X, dtype=float)
        predictions = np.zeros(X.shape[0])

        for tree in self.estimators_:
            predictions += tree.predict(X)

        return predictions / self.n_estimators

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """R² 分数"""
        y_pred = self.predict(X)
        ss_res = np.sum((y - y_pred) ** 2)
        ss_tot = np.sum((y - np.mean(y)) ** 2)
        return 1 - ss_res / (ss_tot + 1e-10)


class _RandomDecisionTreeRegressor:
    """带随机特征选择的回归树"""

    def __init__(self, max_depth=None, min_samples_split=2, max_features=None):
        self.max_depth = max_depth
        self.min_samples_split = min_samples_split
        self.max_features = max_features
        self.tree_ = None

    def fit(self, X, y):
        self.tree_ = self._build_tree(X, y, depth=0)
        return self

    def _mse(self, y):
        if len(y) == 0:
            return 0
        return np.mean((y - np.mean(y)) ** 2)

    def _best_split(self, X, y):
        n, p = X.shape
        best_mse = np.inf
        best_feature = 0
        best_threshold = 0

        if self.max_features and self.max_features < p:
            features = np.random.choice(p, self.max_features, replace=False)
        else:
            features = np.arange(p)

        for feature in features:
            thresholds = np.unique(X[:, feature])

            for threshold in thresholds:
                left_mask = X[:, feature] <= threshold
                right_mask = ~left_mask

                if np.sum(left_mask) < 1 or np.sum(right_mask) < 1:
                    continue

                left_mse = self._mse(y[left_mask])
                right_mse = self._mse(y[right_mask])

                n_left = np.sum(left_mask)
                n_right = np.sum(right_mask)

                weighted_mse = (n_left * left_mse + n_right * right_mse) / n

                if weighted_mse < best_mse:
                    best_mse = weighted_mse
                    best_feature = feature
                    best_threshold = threshold

        return best_feature, best_threshold, best_mse

    def _build_tree(self, X, y, depth):
        n = len(y)

        if (self.max_depth is not None and depth >= self.max_depth) or \
           n < self.min_samples_split:
            return {'is_leaf': True, 'value': np.mean(y)}

        feature, threshold, mse = self._best_split(X, y)

        if mse >= self._mse(y):
            return {'is_leaf': True, 'value': np.mean(y)}

        left_mask = X[:, feature] <= threshold
        right_mask = ~left_mask

        return {
            'is_leaf': False,
            'feature': feature,
            'threshold': threshold,
            'left': self._build_tree(X[left_mask], y[left_mask], depth + 1),
            'right': self._build_tree(X[right_mask], y[right_mask], depth + 1)
        }

    def _predict_sample(self, x, node):
        if node['is_leaf']:
            return node['value']

        if x[node['feature']] <= node['threshold']:
            return self._predict_sample(x, node['left'])
        else:
            return self._predict_sample(x, node['right'])

    def predict(self, X):
        return np.array([self._predict_sample(x, self.tree_) for x in X])


# ==================== 第三部分：AdaBoost ====================

class AdaBoostClassifier:
    """
    AdaBoost 分类器

    自适应提升算法。

    Args:
        base_estimator: 基学习器
        n_estimators: 基学习器数量
        learning_rate: 学习率
        random_state: 随机种子

    Examples:
        >>> model = AdaBoostClassifier(n_estimators=50)
        >>> model.fit(X_train, y_train)
        >>> y_pred = model.predict(X_test)
    """

    def __init__(self, base_estimator=None, n_estimators: int = 50,
                 learning_rate: float = 1.0, random_state: int = None):
        self.base_estimator = base_estimator
        self.n_estimators = n_estimators
        self.learning_rate = learning_rate
        self.random_state = random_state

        self.estimators_ = []
        self.estimator_weights_ = []
        self.classes_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'AdaBoostClassifier':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y)

        if self.random_state is not None:
            np.random.seed(self.random_state)

        n = X.shape[0]
        self.classes_ = np.unique(y)

        # 初始化样本权重
        sample_weights = np.ones(n) / n

        self.estimators_ = []
        self.estimator_weights_ = []

        for i in range(self.n_estimators):
            # 训练弱学习器
            if self.base_estimator is None:
                estimator = DecisionTreeClassifier(max_depth=1)
            else:
                estimator = DecisionTreeClassifier(
                    max_depth=getattr(self.base_estimator, 'max_depth', 1)
                )

            # 加权采样
            indices = np.random.choice(n, n, replace=True, p=sample_weights)
            estimator.fit(X[indices], y[indices])

            # 计算错误率
            predictions = estimator.predict(X)
            incorrect = predictions != y
            error = np.sum(sample_weights * incorrect)

            if error >= 0.5:
                break

            if error == 0:
                self.estimators_.append(estimator)
                self.estimator_weights_.append(1.0)
                break

            # 计算学习器权重
            alpha = self.learning_rate * 0.5 * np.log((1 - error) / (error + 1e-10))

            # 更新样本权重
            sample_weights *= np.exp(alpha * (2 * incorrect - 1))
            sample_weights /= np.sum(sample_weights)

            self.estimators_.append(estimator)
            self.estimator_weights_.append(alpha)

        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        X = np.asarray(X, dtype=float)
        n = X.shape[0]
        n_classes = len(self.classes_)

        # 加权投票
        class_votes = np.zeros((n, n_classes))

        for estimator, weight in zip(self.estimators_, self.estimator_weights_):
            predictions = estimator.predict(X)
            for j, c in enumerate(self.classes_):
                class_votes[:, j] += weight * (predictions == c)

        return self.classes_[np.argmax(class_votes, axis=1)]

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测概率"""
        X = np.asarray(X, dtype=float)
        n = X.shape[0]
        n_classes = len(self.classes_)

        class_votes = np.zeros((n, n_classes))

        for estimator, weight in zip(self.estimators_, self.estimator_weights_):
            predictions = estimator.predict(X)
            for j, c in enumerate(self.classes_):
                class_votes[:, j] += weight * (predictions == c)

        # 归一化
        proba = class_votes / (np.sum(class_votes, axis=1, keepdims=True) + 1e-10)
        return proba

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


class AdaBoostRegressor:
    """
    AdaBoost 回归器

    使用 AdaBoost.R2 算法。

    Args:
        base_estimator: 基学习器
        n_estimators: 基学习器数量
        learning_rate: 学习率
        loss: 损失函数 ('linear', 'square', 'exponential')
        random_state: 随机种子
    """

    def __init__(self, base_estimator=None, n_estimators: int = 50,
                 learning_rate: float = 1.0, loss: str = 'linear',
                 random_state: int = None):
        self.base_estimator = base_estimator
        self.n_estimators = n_estimators
        self.learning_rate = learning_rate
        self.loss = loss
        self.random_state = random_state

        self.estimators_ = []
        self.estimator_weights_ = []

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'AdaBoostRegressor':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y, dtype=float)

        if self.random_state is not None:
            np.random.seed(self.random_state)

        n = X.shape[0]
        sample_weights = np.ones(n) / n

        self.estimators_ = []
        self.estimator_weights_ = []

        for i in range(self.n_estimators):
            if self.base_estimator is None:
                estimator = DecisionTreeRegressor(max_depth=3)
            else:
                estimator = DecisionTreeRegressor(
                    max_depth=getattr(self.base_estimator, 'max_depth', 3)
                )

            indices = np.random.choice(n, n, replace=True, p=sample_weights)
            estimator.fit(X[indices], y[indices])

            predictions = estimator.predict(X)
            errors = np.abs(y - predictions)
            max_error = np.max(errors)

            if max_error > 0:
                errors = errors / max_error

            if self.loss == 'linear':
                loss = errors
            elif self.loss == 'square':
                loss = errors ** 2
            else:  # exponential
                loss = 1 - np.exp(-errors)

            avg_loss = np.sum(sample_weights * loss)

            if avg_loss >= 0.5:
                break

            beta = avg_loss / (1 - avg_loss + 1e-10)
            alpha = self.learning_rate * np.log(1 / (beta + 1e-10))

            sample_weights *= beta ** (1 - loss)
            sample_weights /= np.sum(sample_weights)

            self.estimators_.append(estimator)
            self.estimator_weights_.append(alpha)

        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测"""
        X = np.asarray(X, dtype=float)

        predictions = np.zeros(X.shape[0])
        total_weight = 0

        for estimator, weight in zip(self.estimators_, self.estimator_weights_):
            predictions += weight * estimator.predict(X)
            total_weight += weight

        return predictions / (total_weight + 1e-10)

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """R² 分数"""
        y_pred = self.predict(X)
        ss_res = np.sum((y - y_pred) ** 2)
        ss_tot = np.sum((y - np.mean(y)) ** 2)
        return 1 - ss_res / (ss_tot + 1e-10)


# ==================== 第四部分：梯度提升 ====================

class GradientBoostingClassifier:
    """
    梯度提升分类器

    使用梯度提升方法拟合决策树。

    Args:
        n_estimators: 树的数量
        learning_rate: 学习率
        max_depth: 树的最大深度
        min_samples_split: 分裂所需最小样本数
        random_state: 随机种子

    Examples:
        >>> model = GradientBoostingClassifier(n_estimators=100)
        >>> model.fit(X_train, y_train)
        >>> y_pred = model.predict(X_test)
    """

    def __init__(self, n_estimators: int = 100, learning_rate: float = 0.1,
                 max_depth: int = 3, min_samples_split: int = 2,
                 random_state: int = None):
        self.n_estimators = n_estimators
        self.learning_rate = learning_rate
        self.max_depth = max_depth
        self.min_samples_split = min_samples_split
        self.random_state = random_state

        self.estimators_ = []
        self.init_prediction_ = None
        self.classes_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'GradientBoostingClassifier':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y)

        if self.random_state is not None:
            np.random.seed(self.random_state)

        self.classes_ = np.unique(y)
        n_classes = len(self.classes_)

        if n_classes == 2:
            return self._fit_binary(X, y)
        else:
            return self._fit_multiclass(X, y)

    def _fit_binary(self, X: np.ndarray, y: np.ndarray) -> 'GradientBoostingClassifier':
        """二分类"""
        n = X.shape[0]
        y_binary = (y == self.classes_[1]).astype(float)

        # 初始预测（log-odds）
        p = np.mean(y_binary)
        self.init_prediction_ = np.log(p / (1 - p + 1e-10))
        F = np.full(n, self.init_prediction_)

        self.estimators_ = []

        for i in range(self.n_estimators):
            # 概率
            prob = 1 / (1 + np.exp(-F))

            # 负梯度（残差）
            residuals = y_binary - prob

            # 拟合树
            tree = DecisionTreeRegressor(
                max_depth=self.max_depth,
                min_samples_split=self.min_samples_split
            )
            tree.fit(X, residuals)

            # 更新预测
            update = tree.predict(X)
            F += self.learning_rate * update

            self.estimators_.append(tree)

        return self

    def _fit_multiclass(self, X: np.ndarray, y: np.ndarray) -> 'GradientBoostingClassifier':
        """多分类（简化版）"""
        # 使用 OvR 策略
        n = X.shape[0]
        n_classes = len(self.classes_)

        self.estimators_ = [[] for _ in range(n_classes)]
        self.init_prediction_ = np.zeros(n_classes)

        for k, c in enumerate(self.classes_):
            y_binary = (y == c).astype(float)
            p = np.mean(y_binary)
            self.init_prediction_[k] = np.log(p / (1 - p + 1e-10))
            F = np.full(n, self.init_prediction_[k])

            for i in range(self.n_estimators):
                prob = 1 / (1 + np.exp(-F))
                residuals = y_binary - prob

                tree = DecisionTreeRegressor(
                    max_depth=self.max_depth,
                    min_samples_split=self.min_samples_split
                )
                tree.fit(X, residuals)

                F += self.learning_rate * tree.predict(X)
                self.estimators_[k].append(tree)

        return self

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测概率"""
        X = np.asarray(X, dtype=float)
        n = X.shape[0]
        n_classes = len(self.classes_)

        if n_classes == 2:
            F = np.full(n, self.init_prediction_)
            for tree in self.estimators_:
                F += self.learning_rate * tree.predict(X)

            prob_1 = 1 / (1 + np.exp(-F))
            return np.column_stack([1 - prob_1, prob_1])
        else:
            F = np.zeros((n, n_classes))
            for k in range(n_classes):
                F[:, k] = self.init_prediction_[k]
                for tree in self.estimators_[k]:
                    F[:, k] += self.learning_rate * tree.predict(X)

            # Softmax
            exp_F = np.exp(F - np.max(F, axis=1, keepdims=True))
            return exp_F / np.sum(exp_F, axis=1, keepdims=True)

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        proba = self.predict_proba(X)
        return self.classes_[np.argmax(proba, axis=1)]

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


class GradientBoostingRegressor:
    """
    梯度提升回归器

    Args:
        n_estimators: 树的数量
        learning_rate: 学习率
        max_depth: 树的最大深度
        min_samples_split: 分裂所需最小样本数
        loss: 损失函数 ('ls', 'lad', 'huber')
        random_state: 随机种子
    """

    def __init__(self, n_estimators: int = 100, learning_rate: float = 0.1,
                 max_depth: int = 3, min_samples_split: int = 2,
                 loss: str = 'ls', random_state: int = None):
        self.n_estimators = n_estimators
        self.learning_rate = learning_rate
        self.max_depth = max_depth
        self.min_samples_split = min_samples_split
        self.loss = loss
        self.random_state = random_state

        self.estimators_ = []
        self.init_prediction_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'GradientBoostingRegressor':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y, dtype=float)

        if self.random_state is not None:
            np.random.seed(self.random_state)

        n = X.shape[0]

        # 初始预测
        if self.loss == 'lad':
            self.init_prediction_ = np.median(y)
        else:
            self.init_prediction_ = np.mean(y)

        F = np.full(n, self.init_prediction_)

        self.estimators_ = []

        for i in range(self.n_estimators):
            # 计算负梯度
            if self.loss == 'ls':
                residuals = y - F
            elif self.loss == 'lad':
                residuals = np.sign(y - F)
            else:  # huber
                diff = y - F
                delta = np.percentile(np.abs(diff), 90)
                residuals = np.where(np.abs(diff) <= delta,
                                    diff,
                                    delta * np.sign(diff))

            # 拟合树
            tree = DecisionTreeRegressor(
                max_depth=self.max_depth,
                min_samples_split=self.min_samples_split
            )
            tree.fit(X, residuals)

            # 更新预测
            F += self.learning_rate * tree.predict(X)

            self.estimators_.append(tree)

        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测"""
        X = np.asarray(X, dtype=float)

        F = np.full(X.shape[0], self.init_prediction_)

        for tree in self.estimators_:
            F += self.learning_rate * tree.predict(X)

        return F

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """R² 分数"""
        y_pred = self.predict(X)
        ss_res = np.sum((y - y_pred) ** 2)
        ss_tot = np.sum((y - np.mean(y)) ** 2)
        return 1 - ss_res / (ss_tot + 1e-10)


# ==================== 第五部分：投票分类器 ====================

_XGB_NUMERIC_EPS = 1e-12


def _xgb_sigmoid(values: np.ndarray) -> np.ndarray:
    values = np.asarray(values, dtype=float)
    return 1.0 / (1.0 + np.exp(-np.clip(values, -500.0, 500.0)))


def _xgb_softmax(values: np.ndarray) -> np.ndarray:
    values = np.asarray(values, dtype=float)
    shifted = values - np.max(values, axis=1, keepdims=True)
    exp_values = np.exp(np.clip(shifted, -500.0, 500.0))
    return exp_values / np.sum(exp_values, axis=1, keepdims=True)


def _xgb_binary_log_loss(scores: np.ndarray, targets: np.ndarray) -> float:
    proba = np.clip(_xgb_sigmoid(scores), _XGB_NUMERIC_EPS, 1.0 - _XGB_NUMERIC_EPS)
    return float(-np.mean(targets * np.log(proba) + (1.0 - targets) * np.log(1.0 - proba)))


def _xgb_multiclass_log_loss(probabilities: np.ndarray, targets: np.ndarray) -> float:
    row_index = np.arange(targets.shape[0], dtype=int)
    chosen = np.clip(probabilities[row_index, targets], _XGB_NUMERIC_EPS, 1.0)
    return float(-np.mean(np.log(chosen)))


def _xgb_validate_common_params(
    n_estimators: int,
    learning_rate: float,
    max_depth: int,
    reg_lambda: float,
    reg_alpha: float,
    gamma: float,
    subsample: float,
    colsample_bytree: float,
    min_child_weight: float,
) -> None:
    if n_estimators < 1:
        raise ValueError("n_estimators must be at least 1")
    if learning_rate <= 0.0:
        raise ValueError("learning_rate must be positive")
    if max_depth < 1:
        raise ValueError("max_depth must be at least 1")
    if reg_lambda < 0.0:
        raise ValueError("reg_lambda must be non-negative")
    if reg_alpha < 0.0:
        raise ValueError("reg_alpha must be non-negative")
    if gamma < 0.0:
        raise ValueError("gamma must be non-negative")
    if subsample <= 0.0 or subsample > 1.0:
        raise ValueError("subsample must be in (0, 1]")
    if colsample_bytree <= 0.0 or colsample_bytree > 1.0:
        raise ValueError("colsample_bytree must be in (0, 1]")
    if min_child_weight <= 0.0:
        raise ValueError("min_child_weight must be positive")


def _xgb_prepare_features(X: np.ndarray) -> np.ndarray:
    X = np.asarray(X, dtype=float)
    if X.ndim == 1:
        X = X.reshape(-1, 1)
    if X.ndim != 2:
        raise ValueError("X must be a 2D array")
    if X.shape[0] < 1 or X.shape[1] < 1:
        raise ValueError("X must contain at least one sample and one feature")
    return X


def _xgb_prepare_targets(y: np.ndarray, dtype=float) -> np.ndarray:
    y = np.asarray(y, dtype=dtype)
    if y.ndim == 2 and y.shape[1] == 1:
        y = y.ravel()
    if y.ndim != 1:
        raise ValueError("y must be a 1D array")
    if y.shape[0] < 1:
        raise ValueError("y must contain at least one sample")
    return y


def _xgb_feature_subset_count(n_features: int, colsample_bytree: float) -> int:
    count = int(np.ceil(n_features * colsample_bytree))
    return min(max(count, 1), n_features)


def _xgb_subsample_indices(n_samples: int, ratio: float, rng) -> np.ndarray:
    sample_count = int(n_samples * ratio)
    sample_count = min(max(sample_count, 1), n_samples)
    if sample_count == n_samples:
        return np.arange(n_samples, dtype=int)
    return np.asarray(rng.permutation(n_samples)[:sample_count], dtype=int)


def _xgb_select_features(n_features: int, count: int, rng) -> np.ndarray:
    if count >= n_features:
        return np.arange(n_features, dtype=int)
    return np.asarray(rng.permutation(n_features)[:count], dtype=int)


class _XGBoostTreeNode:
    __slots__ = (
        "feature_idx",
        "threshold",
        "left",
        "right",
        "value",
        "gain",
        "sum_grad",
        "sum_hess",
        "n_samples",
    )

    def __init__(
        self,
        *,
        value: float,
        sum_grad: float,
        sum_hess: float,
        n_samples: int,
        feature_idx: int = -1,
        threshold: float = 0.0,
        gain: float = 0.0,
        left=None,
        right=None,
    ):
        self.feature_idx = feature_idx
        self.threshold = threshold
        self.left = left
        self.right = right
        self.value = value
        self.gain = gain
        self.sum_grad = sum_grad
        self.sum_hess = sum_hess
        self.n_samples = n_samples

    @property
    def is_leaf(self) -> bool:
        return self.feature_idx < 0 or self.left is None or self.right is None


class _XGBoostTree:
    def __init__(
        self,
        *,
        max_depth: int,
        reg_lambda: float,
        reg_alpha: float,
        gamma: float,
        min_child_weight: float,
    ):
        self.max_depth = max_depth
        self.reg_lambda = reg_lambda
        self.reg_alpha = reg_alpha
        self.gamma = gamma
        self.min_child_weight = min_child_weight

        self.root_ = None
        self.feature_ids_ = None
        self.feature_gains_ = None
        self.n_features_ = 0

    def _soft_threshold(self, values):
        values = np.asarray(values, dtype=float)
        return np.where(
            values > self.reg_alpha,
            values - self.reg_alpha,
            np.where(values < -self.reg_alpha, values + self.reg_alpha, 0.0),
        )

    def _split_score_scalar(self, sum_grad: float, sum_hess: float) -> float:
        regularized_grad = float(self._soft_threshold(sum_grad))
        denom = sum_hess + self.reg_lambda
        if abs(regularized_grad) < 1e-15 or denom < 1e-15:
            return 0.0
        return (regularized_grad * regularized_grad) / denom

    def _split_score_array(self, sum_grad: np.ndarray, sum_hess: np.ndarray) -> np.ndarray:
        regularized_grad = self._soft_threshold(sum_grad)
        denom = np.asarray(sum_hess, dtype=float) + self.reg_lambda
        scores = np.zeros_like(regularized_grad, dtype=float)
        valid = (np.abs(regularized_grad) >= 1e-15) & (denom >= 1e-15)
        scores[valid] = (regularized_grad[valid] * regularized_grad[valid]) / denom[valid]
        return scores

    def _leaf_weight(self, sum_grad: float, sum_hess: float) -> float:
        regularized_grad = float(self._soft_threshold(sum_grad))
        denom = sum_hess + self.reg_lambda
        if abs(regularized_grad) < 1e-15 or denom < 1e-15:
            return 0.0
        return -regularized_grad / denom

    def _find_best_split(
        self,
        X: np.ndarray,
        gradients: np.ndarray,
        hessians: np.ndarray,
        sample_indices: np.ndarray,
        sum_grad: float,
        sum_hess: float,
    ):
        if sample_indices.size < 2:
            return None

        parent_score = self._split_score_scalar(sum_grad, sum_hess)
        best_feature = -1
        best_threshold = 0.0
        best_gain = 0.0

        for feature in self.feature_ids_:
            feature_values = X[sample_indices, feature]
            order = np.argsort(feature_values, kind="mergesort")
            sorted_values = feature_values[order]
            sorted_indices = sample_indices[order]

            if sorted_indices.size < 2:
                continue

            grad_sorted = gradients[sorted_indices]
            hess_sorted = hessians[sorted_indices]
            left_grad = np.cumsum(grad_sorted)[:-1]
            left_hess = np.cumsum(hess_sorted)[:-1]
            right_grad = sum_grad - left_grad
            right_hess = sum_hess - left_hess

            valid = (
                (np.abs(np.diff(sorted_values)) >= 1e-15)
                & (left_hess >= self.min_child_weight)
                & (right_hess >= self.min_child_weight)
            )
            if not np.any(valid):
                continue

            gains = 0.5 * (
                self._split_score_array(left_grad, left_hess)
                + self._split_score_array(right_grad, right_hess)
                - parent_score
            ) - self.gamma
            gains[~valid] = -np.inf

            split_pos = int(np.argmax(gains))
            gain = float(gains[split_pos])
            if not np.isfinite(gain) or gain <= best_gain + 1e-15:
                continue

            best_gain = gain
            best_feature = int(feature)
            best_threshold = float(
                sorted_values[split_pos]
                + (sorted_values[split_pos + 1] - sorted_values[split_pos]) * 0.5
            )

        if best_feature < 0 or best_gain <= 1e-15:
            return None
        return best_feature, best_threshold, best_gain

    def _build_node(
        self,
        X: np.ndarray,
        gradients: np.ndarray,
        hessians: np.ndarray,
        sample_indices: np.ndarray,
        depth: int,
    ) -> _XGBoostTreeNode:
        sum_grad = float(np.sum(gradients[sample_indices], dtype=float))
        sum_hess = float(np.sum(hessians[sample_indices], dtype=float))
        if sum_hess < 1e-15:
            sum_hess = 1e-15

        node = _XGBoostTreeNode(
            value=self._leaf_weight(sum_grad, sum_hess),
            sum_grad=sum_grad,
            sum_hess=sum_hess,
            n_samples=int(sample_indices.size),
        )

        if (
            depth >= self.max_depth
            or sample_indices.size < 2
            or sum_hess < self.min_child_weight
        ):
            return node

        split = self._find_best_split(X, gradients, hessians, sample_indices, sum_grad, sum_hess)
        if split is None:
            return node

        feature_idx, threshold, gain = split
        left_mask = X[sample_indices, feature_idx] <= threshold
        if np.all(left_mask) or not np.any(left_mask):
            return node

        left_indices = sample_indices[left_mask]
        right_indices = sample_indices[~left_mask]
        if left_indices.size < 1 or right_indices.size < 1:
            return node

        node.feature_idx = feature_idx
        node.threshold = threshold
        node.gain = gain
        node.value = 0.0
        node.left = self._build_node(X, gradients, hessians, left_indices, depth + 1)
        node.right = self._build_node(X, gradients, hessians, right_indices, depth + 1)
        self.feature_gains_[feature_idx] += gain
        return node

    def fit(
        self,
        X: np.ndarray,
        gradients: np.ndarray,
        hessians: np.ndarray,
        sample_indices: np.ndarray,
        feature_ids: np.ndarray,
    ) -> "_XGBoostTree":
        self.n_features_ = X.shape[1]
        self.feature_ids_ = np.asarray(feature_ids, dtype=int)
        self.feature_gains_ = np.zeros(self.n_features_, dtype=float)
        sample_indices = np.asarray(sample_indices, dtype=int)
        if sample_indices.size < 1:
            self.root_ = _XGBoostTreeNode(value=0.0, sum_grad=0.0, sum_hess=1.0, n_samples=0)
            return self

        self.root_ = self._build_node(X, gradients, hessians, sample_indices, depth=0)
        return self

    def _predict_row(self, row: np.ndarray, node: _XGBoostTreeNode) -> float:
        while not node.is_leaf:
            if row[node.feature_idx] <= node.threshold:
                node = node.left
            else:
                node = node.right
        return node.value

    def predict(self, X: np.ndarray) -> np.ndarray:
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)
        if self.root_ is None:
            raise RuntimeError("Tree has not been fitted")
        return np.asarray([self._predict_row(row, self.root_) for row in X], dtype=float)


class XGBoostRegressor:
    """Simplified self-implemented XGBoost regressor."""

    def __init__(
        self,
        n_estimators: int = 100,
        learning_rate: float = 0.3,
        max_depth: int = 6,
        reg_lambda: float = 1.0,
        reg_alpha: float = 0.0,
        gamma: float = 0.0,
        subsample: float = 1.0,
        colsample_bytree: float = 1.0,
        min_child_weight: float = 1.0,
        random_state: int = None,
    ):
        self.n_estimators = n_estimators
        self.learning_rate = learning_rate
        self.max_depth = max_depth
        self.reg_lambda = reg_lambda
        self.reg_alpha = reg_alpha
        self.gamma = gamma
        self.subsample = subsample
        self.colsample_bytree = colsample_bytree
        self.min_child_weight = min_child_weight
        self.random_state = random_state

        self.estimators_ = []
        self.feature_importances_ = None
        self.loss_history_ = []
        self.init_prediction_ = 0.0
        self.n_features_in_ = 0

    def fit(self, X: np.ndarray, y: np.ndarray) -> "XGBoostRegressor":
        _xgb_validate_common_params(
            self.n_estimators,
            self.learning_rate,
            self.max_depth,
            self.reg_lambda,
            self.reg_alpha,
            self.gamma,
            self.subsample,
            self.colsample_bytree,
            self.min_child_weight,
        )

        X = _xgb_prepare_features(X)
        y = _xgb_prepare_targets(y, dtype=float)
        if X.shape[0] != y.shape[0]:
            raise ValueError("X and y must contain the same number of samples")

        rng = np.random.default_rng(self.random_state)
        n_samples, n_features = X.shape
        feature_count = _xgb_feature_subset_count(n_features, self.colsample_bytree)

        self.n_features_in_ = n_features
        self.init_prediction_ = float(np.mean(y))
        self.estimators_ = []
        self.loss_history_ = []
        feature_gains = np.zeros(n_features, dtype=float)
        scores = np.full(n_samples, self.init_prediction_, dtype=float)

        for _ in range(self.n_estimators):
            gradients = scores - y
            hessians = np.ones(n_samples, dtype=float)
            sample_indices = _xgb_subsample_indices(n_samples, self.subsample, rng)
            feature_ids = _xgb_select_features(n_features, feature_count, rng)

            tree = _XGBoostTree(
                max_depth=self.max_depth,
                reg_lambda=self.reg_lambda,
                reg_alpha=self.reg_alpha,
                gamma=self.gamma,
                min_child_weight=self.min_child_weight,
            )
            tree.fit(X, gradients, hessians, sample_indices, feature_ids)
            scores += self.learning_rate * tree.predict(X)

            self.estimators_.append(tree)
            self.loss_history_.append(float(np.mean((scores - y) ** 2)))
            feature_gains += tree.feature_gains_

        total_gain = np.sum(feature_gains)
        if total_gain > 0.0:
            self.feature_importances_ = feature_gains / total_gain
        else:
            self.feature_importances_ = np.zeros(n_features, dtype=float)

        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        if self.n_features_in_ < 1:
            raise RuntimeError("Model has not been fitted")
        X = _xgb_prepare_features(X)
        if X.shape[1] != self.n_features_in_:
            raise ValueError("X has a different number of features than the fitted model")

        scores = np.full(X.shape[0], self.init_prediction_, dtype=float)
        for tree in self.estimators_:
            scores += self.learning_rate * tree.predict(X)
        return scores

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        y = _xgb_prepare_targets(y, dtype=float)
        y_pred = self.predict(X)
        ss_res = np.sum((y - y_pred) ** 2)
        ss_tot = np.sum((y - np.mean(y)) ** 2)
        return 1 - ss_res / (ss_tot + 1e-10)


class XGBoostClassifier:
    """Simplified self-implemented XGBoost classifier."""

    def __init__(
        self,
        n_estimators: int = 100,
        learning_rate: float = 0.3,
        max_depth: int = 6,
        reg_lambda: float = 1.0,
        reg_alpha: float = 0.0,
        gamma: float = 0.0,
        subsample: float = 1.0,
        colsample_bytree: float = 1.0,
        min_child_weight: float = 1.0,
        random_state: int = None,
    ):
        self.n_estimators = n_estimators
        self.learning_rate = learning_rate
        self.max_depth = max_depth
        self.reg_lambda = reg_lambda
        self.reg_alpha = reg_alpha
        self.gamma = gamma
        self.subsample = subsample
        self.colsample_bytree = colsample_bytree
        self.min_child_weight = min_child_weight
        self.random_state = random_state

        self.classes_ = None
        self.estimators_ = []
        self.feature_importances_ = None
        self.loss_history_ = []
        self.init_prediction_ = 0.0
        self.init_predictions_ = None
        self.n_features_in_ = 0

    def _raw_scores(self, X: np.ndarray):
        if self.classes_ is None or self.n_features_in_ < 1:
            raise RuntimeError("Model has not been fitted")
        X = _xgb_prepare_features(X)
        if X.shape[1] != self.n_features_in_:
            raise ValueError("X has a different number of features than the fitted model")

        n_samples = X.shape[0]
        if len(self.classes_) == 2:
            scores = np.full(n_samples, self.init_prediction_, dtype=float)
            for tree in self.estimators_:
                scores += self.learning_rate * tree.predict(X)
            return scores

        scores = np.tile(self.init_predictions_, (n_samples, 1))
        for class_index, trees in enumerate(self.estimators_):
            for tree in trees:
                scores[:, class_index] += self.learning_rate * tree.predict(X)
        return scores

    def fit(self, X: np.ndarray, y: np.ndarray) -> "XGBoostClassifier":
        _xgb_validate_common_params(
            self.n_estimators,
            self.learning_rate,
            self.max_depth,
            self.reg_lambda,
            self.reg_alpha,
            self.gamma,
            self.subsample,
            self.colsample_bytree,
            self.min_child_weight,
        )

        X = _xgb_prepare_features(X)
        y = _xgb_prepare_targets(y, dtype=object)
        if X.shape[0] != y.shape[0]:
            raise ValueError("X and y must contain the same number of samples")

        self.classes_, y_encoded = np.unique(y, return_inverse=True)
        if self.classes_.size < 2:
            raise ValueError("XGBoostClassifier requires at least two classes")

        rng = np.random.default_rng(self.random_state)
        n_samples, n_features = X.shape
        n_classes = self.classes_.size
        feature_count = _xgb_feature_subset_count(n_features, self.colsample_bytree)
        feature_gains = np.zeros(n_features, dtype=float)

        self.n_features_in_ = n_features
        self.loss_history_ = []

        if n_classes == 2:
            y_binary = y_encoded.astype(float)
            positive_rate = np.clip(np.mean(y_binary), 1e-7, 1.0 - 1e-7)
            self.init_prediction_ = float(np.log(positive_rate / (1.0 - positive_rate)))
            self.init_predictions_ = None
            self.estimators_ = []
            scores = np.full(n_samples, self.init_prediction_, dtype=float)

            for _ in range(self.n_estimators):
                probabilities = _xgb_sigmoid(scores)
                gradients = probabilities - y_binary
                hessians = np.maximum(probabilities * (1.0 - probabilities), _XGB_NUMERIC_EPS)
                sample_indices = _xgb_subsample_indices(n_samples, self.subsample, rng)
                feature_ids = _xgb_select_features(n_features, feature_count, rng)

                tree = _XGBoostTree(
                    max_depth=self.max_depth,
                    reg_lambda=self.reg_lambda,
                    reg_alpha=self.reg_alpha,
                    gamma=self.gamma,
                    min_child_weight=self.min_child_weight,
                )
                tree.fit(X, gradients, hessians, sample_indices, feature_ids)
                scores += self.learning_rate * tree.predict(X)

                self.estimators_.append(tree)
                self.loss_history_.append(_xgb_binary_log_loss(scores, y_binary))
                feature_gains += tree.feature_gains_
        else:
            class_counts = np.bincount(y_encoded, minlength=n_classes).astype(float)
            frequencies = np.clip(class_counts / n_samples, 1e-7, None)
            self.init_prediction_ = 0.0
            self.init_predictions_ = np.log(frequencies)
            self.estimators_ = [[] for _ in range(n_classes)]
            scores = np.tile(self.init_predictions_, (n_samples, 1))

            for _ in range(self.n_estimators):
                probabilities = _xgb_softmax(scores)

                for class_index in range(n_classes):
                    targets = (y_encoded == class_index).astype(float)
                    gradients = probabilities[:, class_index] - targets
                    hessians = np.maximum(
                        probabilities[:, class_index] * (1.0 - probabilities[:, class_index]),
                        _XGB_NUMERIC_EPS,
                    )
                    sample_indices = _xgb_subsample_indices(n_samples, self.subsample, rng)
                    feature_ids = _xgb_select_features(n_features, feature_count, rng)

                    tree = _XGBoostTree(
                        max_depth=self.max_depth,
                        reg_lambda=self.reg_lambda,
                        reg_alpha=self.reg_alpha,
                        gamma=self.gamma,
                        min_child_weight=self.min_child_weight,
                    )
                    tree.fit(X, gradients, hessians, sample_indices, feature_ids)
                    scores[:, class_index] += self.learning_rate * tree.predict(X)

                    self.estimators_[class_index].append(tree)
                    feature_gains += tree.feature_gains_

                self.loss_history_.append(_xgb_multiclass_log_loss(_xgb_softmax(scores), y_encoded))

        total_gain = np.sum(feature_gains)
        if total_gain > 0.0:
            self.feature_importances_ = feature_gains / total_gain
        else:
            self.feature_importances_ = np.zeros(n_features, dtype=float)

        return self

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        scores = self._raw_scores(X)
        if len(self.classes_) == 2:
            positive = _xgb_sigmoid(scores)
            return np.column_stack([1.0 - positive, positive])
        return _xgb_softmax(scores)

    def predict(self, X: np.ndarray) -> np.ndarray:
        probabilities = self.predict_proba(X)
        return self.classes_[np.argmax(probabilities, axis=1)]

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        y = _xgb_prepare_targets(y, dtype=object)
        return np.mean(self.predict(X) == y)


class VotingClassifier:
    """
    投票分类器

    组合多个分类器的预测。

    Args:
        estimators: 分类器列表 [(name, estimator), ...]
        voting: 投票方式 ('hard', 'soft')
        weights: 分类器权重

    Examples:
        >>> model = VotingClassifier([
        ...     ('rf', RandomForestClassifier()),
        ...     ('gb', GradientBoostingClassifier())
        ... ])
        >>> model.fit(X_train, y_train)
    """

    def __init__(self, estimators: List[Tuple], voting: str = 'hard',
                 weights: List[float] = None):
        self.estimators = estimators
        self.voting = voting
        self.weights = weights

        self.estimators_ = []
        self.classes_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'VotingClassifier':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y)

        self.classes_ = np.unique(y)

        self.estimators_ = []
        for name, estimator in self.estimators:
            fitted = estimator.fit(X, y)
            self.estimators_.append((name, fitted))

        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        if self.voting == 'soft':
            proba = self.predict_proba(X)
            return self.classes_[np.argmax(proba, axis=1)]
        else:
            X = np.asarray(X, dtype=float)
            n = X.shape[0]
            n_classes = len(self.classes_)

            votes = np.zeros((n, n_classes))

            for i, (name, estimator) in enumerate(self.estimators_):
                predictions = estimator.predict(X)
                weight = self.weights[i] if self.weights else 1.0

                for j, c in enumerate(self.classes_):
                    votes[:, j] += weight * (predictions == c)

            return self.classes_[np.argmax(votes, axis=1)]

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测概率（软投票）"""
        X = np.asarray(X, dtype=float)
        n = X.shape[0]
        n_classes = len(self.classes_)

        proba = np.zeros((n, n_classes))

        for i, (name, estimator) in enumerate(self.estimators_):
            weight = self.weights[i] if self.weights else 1.0
            proba += weight * estimator.predict_proba(X)

        total_weight = np.sum(self.weights) if self.weights else len(self.estimators_)
        return proba / total_weight

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


class StackingClassifier:
    """
    堆叠分类器

    使用元学习器组合基学习器。

    Args:
        estimators: 基学习器列表
        final_estimator: 元学习器
        cv: 交叉验证折数

    Examples:
        >>> model = StackingClassifier(
        ...     estimators=[('rf', RandomForestClassifier())],
        ...     final_estimator=LogisticRegression()
        ... )
    """

    def __init__(self, estimators: List[Tuple], final_estimator=None,
                 cv: int = 5):
        self.estimators = estimators
        self.final_estimator = final_estimator
        self.cv = cv

        self.estimators_ = []
        self.final_estimator_ = None
        self.classes_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'StackingClassifier':
        """拟合模型"""
        from hala.ml.supervised import LogisticRegression

        X = np.asarray(X, dtype=float)
        y = np.asarray(y)
        n = X.shape[0]

        self.classes_ = np.unique(y)
        n_estimators = len(self.estimators)

        # 生成元特征
        meta_features = np.zeros((n, n_estimators * len(self.classes_)))

        # 交叉验证生成预测
        fold_size = n // self.cv
        indices = np.arange(n)
        np.random.shuffle(indices)

        for fold in range(self.cv):
            start = fold * fold_size
            end = start + fold_size if fold < self.cv - 1 else n

            val_indices = indices[start:end]
            train_indices = np.concatenate([indices[:start], indices[end:]])

            X_train, y_train = X[train_indices], y[train_indices]
            X_val = X[val_indices]

            for i, (name, estimator) in enumerate(self.estimators):
                est = estimator.__class__()
                est.fit(X_train, y_train)

                proba = est.predict_proba(X_val)
                start_col = i * len(self.classes_)
                end_col = (i + 1) * len(self.classes_)
                meta_features[val_indices, start_col:end_col] = proba

        # 训练最终模型
        self.estimators_ = []
        for name, estimator in self.estimators:
            est = estimator.__class__()
            est.fit(X, y)
            self.estimators_.append((name, est))

        if self.final_estimator is None:
            self.final_estimator_ = LogisticRegression()
        else:
            self.final_estimator_ = self.final_estimator.__class__()

        self.final_estimator_.fit(meta_features, y)

        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        X = np.asarray(X, dtype=float)
        n = X.shape[0]

        meta_features = np.zeros((n, len(self.estimators_) * len(self.classes_)))

        for i, (name, estimator) in enumerate(self.estimators_):
            proba = estimator.predict_proba(X)
            start_col = i * len(self.classes_)
            end_col = (i + 1) * len(self.classes_)
            meta_features[:, start_col:end_col] = proba

        return self.final_estimator_.predict(meta_features)

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


# ==================== 导出 ====================

__all__ = [
    # Bagging
    'BaggingClassifier', 'BaggingRegressor',

    # 随机森林
    'RandomForestClassifier', 'RandomForestRegressor',

    # AdaBoost
    'AdaBoostClassifier', 'AdaBoostRegressor',

    # 梯度提升
    'GradientBoostingClassifier', 'GradientBoostingRegressor',

    # XGBoost
    'XGBoostClassifier', 'XGBoostRegressor',

    # Voting / Stacking
    'VotingClassifier', 'StackingClassifier',

    # 投票和堆叠
    'VotingClassifier', 'StackingClassifier',
]
