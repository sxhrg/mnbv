"""
HaLa 监督学习库

完全对标 scikit-learn 的监督学习功能。

分类算法：
- 逻辑回归
- K近邻
- 朴素贝叶斯
- 支持向量机
- 决策树
- 线性判别分析

回归算法：
- 线性回归
- 岭回归
- Lasso回归
- 弹性网
- K近邻回归
- 决策树回归

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Callable, Dict, NamedTuple


# ==================== 结果类型定义 ====================

class ClassificationResult(NamedTuple):
    """分类结果"""
    predictions: np.ndarray      # 预测标签
    probabilities: np.ndarray    # 预测概率
    accuracy: float              # 准确率


class RegressionResult(NamedTuple):
    """回归结果"""
    predictions: np.ndarray      # 预测值
    r2_score: float              # R² 分数
    mse: float                   # 均方误差


# ==================== 第一部分：线性模型 ====================

class LinearRegression:
    """
    普通最小二乘线性回归

    y = Xβ + ε

    使用正规方程求解：β = (X'X)⁻¹X'y

    Args:
        fit_intercept: 是否拟合截距

    Examples:
        >>> model = LinearRegression()
        >>> model.fit(X_train, y_train)
        >>> y_pred = model.predict(X_test)
    """

    def __init__(self, fit_intercept: bool = True,
                 solver: str = 'normal',
                 max_iter: int = 1000,
                 tol: float = 1e-6,
                 learning_rate: float = 0.01,
                 batch_size: int = 0,
                 random_seed: int = 42,
                 backend: Optional[str] = None):
        self.fit_intercept = fit_intercept
        self.solver = solver
        self.max_iter = max_iter
        self.tol = tol
        self.learning_rate = learning_rate
        self.batch_size = batch_size
        self.random_seed = random_seed
        self.backend = backend
        self.coef_ = None
        self.intercept_ = 0.0
        self.fit_report_ = None
        self.training_backend_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'LinearRegression':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y, dtype=float)
        self.fit_report_ = None
        self.training_backend_ = None

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        if self.solver == 'autodiff':
            return self._fit_autodiff(X, y)
        if self.solver != 'normal':
            raise ValueError("solver must be either 'normal' or 'autodiff'")

        n, p = X.shape
        self.training_backend_ = 'python'

        if self.fit_intercept:
            X = np.column_stack([np.ones(n), X])

        # 正规方程
        XtX = X.T @ X
        Xty = X.T @ y

        # 添加微小正则化以数值稳定性
        XtX += 1e-10 * np.eye(XtX.shape[0])

        beta = np.linalg.solve(XtX, Xty)

        if self.fit_intercept:
            self.intercept_ = beta[0]
            self.coef_ = beta[1:]
        else:
            self.coef_ = beta

        return self

    def _autodiff_train_config(self) -> Dict[str, Union[float, int]]:
        """Build a stable autodiff training config for linear regression."""
        if float(self.learning_rate) <= 0.0:
            raise ValueError("learning_rate must be positive")
        if int(self.max_iter) <= 0:
            raise ValueError("max_iter must be positive")
        if float(self.tol) < 0.0:
            raise ValueError("tol must be non-negative")
        if int(self.batch_size) < 0:
            raise ValueError("batch_size must be non-negative")
        if int(self.random_seed) < 0:
            raise ValueError("random_seed must be non-negative")

        return {
            'learning_rate': float(self.learning_rate),
            'max_iterations': int(self.max_iter),
            'tolerance': float(self.tol),
            'reg_lambda': 0.0,
            'batch_size': int(self.batch_size),
            'random_seed': int(self.random_seed),
            'fit_intercept': bool(self.fit_intercept),
        }

    def _fit_autodiff(self, X: np.ndarray, y: np.ndarray) -> 'LinearRegression':
        """Fit through the shared autodiff training surface."""
        from .autodiff import hala_ml_autodiff_linear_reg_fit

        fit_result = hala_ml_autodiff_linear_reg_fit(
            X,
            y,
            config=self._autodiff_train_config(),
            backend=self.backend,
        )
        self.coef_ = np.asarray(fit_result.coef_, dtype=float).reshape(-1)
        self.intercept_ = float(fit_result.intercept_)
        self.fit_report_ = fit_result.report
        self.training_backend_ = fit_result.report.backend
        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        return X @ self.coef_ + self.intercept_

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """R² 分数"""
        y_pred = self.predict(X)
        ss_res = np.sum((y - y_pred) ** 2)
        ss_tot = np.sum((y - np.mean(y)) ** 2)
        return 1 - ss_res / (ss_tot + 1e-10)


class Ridge:
    """
    岭回归（L2 正则化）

    最小化: ||y - Xβ||² + α||β||²

    Args:
        alpha: 正则化强度
        fit_intercept: 是否拟合截距

    Examples:
        >>> model = Ridge(alpha=1.0)
        >>> model.fit(X_train, y_train)
    """

    def __init__(self, alpha: float = 1.0, fit_intercept: bool = True):
        self.alpha = alpha
        self.fit_intercept = fit_intercept
        self.coef_ = None
        self.intercept_ = 0.0

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'Ridge':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y, dtype=float)

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n, p = X.shape

        if self.fit_intercept:
            X_mean = np.mean(X, axis=0)
            y_mean = np.mean(y)
            X_centered = X - X_mean
            y_centered = y - y_mean
        else:
            X_centered = X
            y_centered = y

        # 岭回归解
        XtX = X_centered.T @ X_centered
        Xty = X_centered.T @ y_centered

        # (X'X + αI)β = X'y
        A = XtX + self.alpha * np.eye(p)
        self.coef_ = np.linalg.solve(A, Xty)

        if self.fit_intercept:
            self.intercept_ = y_mean - X_mean @ self.coef_

        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        return X @ self.coef_ + self.intercept_

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """R² 分数"""
        y_pred = self.predict(X)
        ss_res = np.sum((y - y_pred) ** 2)
        ss_tot = np.sum((y - np.mean(y)) ** 2)
        return 1 - ss_res / (ss_tot + 1e-10)


class Lasso:
    """
    Lasso 回归（L1 正则化）

    最小化: (1/2n)||y - Xβ||² + α||β||₁

    使用坐标下降法求解。

    Args:
        alpha: 正则化强度
        max_iter: 最大迭代次数
        tol: 收敛容差
        fit_intercept: 是否拟合截距

    Examples:
        >>> model = Lasso(alpha=0.1)
        >>> model.fit(X_train, y_train)
    """

    def __init__(self, alpha: float = 1.0, max_iter: int = 1000,
                 tol: float = 1e-4, fit_intercept: bool = True):
        self.alpha = alpha
        self.max_iter = max_iter
        self.tol = tol
        self.fit_intercept = fit_intercept
        self.coef_ = None
        self.intercept_ = 0.0

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'Lasso':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y, dtype=float)

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n, p = X.shape

        if self.fit_intercept:
            X_mean = np.mean(X, axis=0)
            y_mean = np.mean(y)
            X_centered = X - X_mean
            y_centered = y - y_mean
        else:
            X_centered = X
            y_centered = y

        # 初始化
        beta = np.zeros(p)
        residual = y_centered.copy()

        # 预计算
        X_sq = np.sum(X_centered ** 2, axis=0)

        # 坐标下降
        for iteration in range(self.max_iter):
            beta_old = beta.copy()

            for j in range(p):
                # 更新残差（加回当前系数的贡献）
                residual = residual + X_centered[:, j] * beta[j]

                # 计算未正则化的解
                rho = X_centered[:, j] @ residual

                # 软阈值
                if X_sq[j] > 0:
                    beta[j] = self._soft_threshold(rho, n * self.alpha) / X_sq[j]
                else:
                    beta[j] = 0

                # 更新残差
                residual = residual - X_centered[:, j] * beta[j]

            # 检查收敛
            if np.max(np.abs(beta - beta_old)) < self.tol:
                break

        self.coef_ = beta

        if self.fit_intercept:
            self.intercept_ = y_mean - X_mean @ self.coef_

        return self

    def _soft_threshold(self, x: float, threshold: float) -> float:
        """软阈值函数"""
        if x > threshold:
            return x - threshold
        elif x < -threshold:
            return x + threshold
        else:
            return 0.0

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        return X @ self.coef_ + self.intercept_

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """R² 分数"""
        y_pred = self.predict(X)
        ss_res = np.sum((y - y_pred) ** 2)
        ss_tot = np.sum((y - np.mean(y)) ** 2)
        return 1 - ss_res / (ss_tot + 1e-10)


class ElasticNet:
    """
    弹性网（L1 + L2 正则化）

    最小化: (1/2n)||y - Xβ||² + α*ρ||β||₁ + (α(1-ρ)/2)||β||²

    Args:
        alpha: 正则化强度
        l1_ratio: L1 比例 (0 = Ridge, 1 = Lasso)
        max_iter: 最大迭代次数
        tol: 收敛容差
        fit_intercept: 是否拟合截距
    """

    def __init__(self, alpha: float = 1.0, l1_ratio: float = 0.5,
                 max_iter: int = 1000, tol: float = 1e-4,
                 fit_intercept: bool = True):
        self.alpha = alpha
        self.l1_ratio = l1_ratio
        self.max_iter = max_iter
        self.tol = tol
        self.fit_intercept = fit_intercept
        self.coef_ = None
        self.intercept_ = 0.0

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'ElasticNet':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y, dtype=float)

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n, p = X.shape

        if self.fit_intercept:
            X_mean = np.mean(X, axis=0)
            y_mean = np.mean(y)
            X_centered = X - X_mean
            y_centered = y - y_mean
        else:
            X_centered = X
            y_centered = y

        beta = np.zeros(p)
        residual = y_centered.copy()

        X_sq = np.sum(X_centered ** 2, axis=0)
        l1_penalty = n * self.alpha * self.l1_ratio
        l2_penalty = n * self.alpha * (1 - self.l1_ratio)

        for iteration in range(self.max_iter):
            beta_old = beta.copy()

            for j in range(p):
                residual = residual + X_centered[:, j] * beta[j]
                rho = X_centered[:, j] @ residual

                if X_sq[j] + l2_penalty > 0:
                    beta[j] = self._soft_threshold(rho, l1_penalty) / (X_sq[j] + l2_penalty)
                else:
                    beta[j] = 0

                residual = residual - X_centered[:, j] * beta[j]

            if np.max(np.abs(beta - beta_old)) < self.tol:
                break

        self.coef_ = beta

        if self.fit_intercept:
            self.intercept_ = y_mean - X_mean @ self.coef_

        return self

    def _soft_threshold(self, x: float, threshold: float) -> float:
        """软阈值函数"""
        if x > threshold:
            return x - threshold
        elif x < -threshold:
            return x + threshold
        else:
            return 0.0

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        return X @ self.coef_ + self.intercept_

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """R² 分数"""
        y_pred = self.predict(X)
        ss_res = np.sum((y - y_pred) ** 2)
        ss_tot = np.sum((y - np.mean(y)) ** 2)
        return 1 - ss_res / (ss_tot + 1e-10)


# ==================== 第二部分：逻辑回归 ====================

class LogisticRegression:
    """
    逻辑回归分类器

    使用梯度下降或 Newton-Raphson 方法。

    Args:
        penalty: 正则化类型 ('l2', 'l1', 'elasticnet', None)
        C: 正则化强度的倒数
        max_iter: 最大迭代次数
        tol: 收敛容差
        solver: 优化算法 ('gradient', 'newton', 'autodiff')
        multi_class: 多分类策略 ('ovr', 'multinomial')

    Examples:
        >>> model = LogisticRegression()
        >>> model.fit(X_train, y_train)
        >>> y_pred = model.predict(X_test)
    """

    def __init__(self, penalty: str = 'l2', C: float = 1.0,
                 max_iter: int = 100, tol: float = 1e-4,
                 solver: str = 'gradient', multi_class: str = 'ovr',
                 fit_intercept: bool = True,
                 learning_rate: float = 0.1,
                 batch_size: int = 0,
                 random_seed: int = 42,
                 backend: Optional[str] = None):
        self.penalty = penalty
        self.C = C
        self.max_iter = max_iter
        self.tol = tol
        self.solver = solver
        self.multi_class = multi_class
        self.fit_intercept = fit_intercept
        self.learning_rate = learning_rate
        self.batch_size = batch_size
        self.random_seed = random_seed
        self.backend = backend
        self.coef_ = None
        self.intercept_ = None
        self.classes_ = None
        self.fit_report_ = None
        self.training_backend_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'LogisticRegression':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y)
        self.fit_report_ = None
        self.training_backend_ = None

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n, p = X.shape
        self.classes_ = np.unique(y)
        n_classes = len(self.classes_)

        if self.multi_class not in ('ovr', 'multinomial'):
            raise ValueError("multi_class must be either 'ovr' or 'multinomial'")
        if self.penalty == 'l2' and float(self.C) <= 0.0:
            raise ValueError("C must be positive")
        if self.solver != 'newton' and float(self.learning_rate) <= 0.0:
            raise ValueError("learning_rate must be positive")

        if self.solver == 'autodiff':
            return self._fit_autodiff(X, y)

        self.training_backend_ = 'python'

        if n_classes == 2:
            # 二分类
            y_binary = (y == self.classes_[1]).astype(float)
            self.coef_, self.intercept_ = self._fit_binary(X, y_binary)
            self.coef_ = self.coef_.reshape(1, -1)
            self.intercept_ = np.array([self.intercept_])
        else:
            # 多分类 (OvR)
            if self.multi_class == 'multinomial':
                y_encoded = np.searchsorted(self.classes_, y).astype(np.int64)
                self.coef_, self.intercept_ = self._fit_multinomial(X, y_encoded)
            else:
                self.coef_ = np.zeros((n_classes, p))
                self.intercept_ = np.zeros(n_classes)

                for i, c in enumerate(self.classes_):
                    y_binary = (y == c).astype(float)
                    coef, intercept = self._fit_binary(X, y_binary)
                    self.coef_[i] = coef
                    self.intercept_[i] = intercept

        return self

    def _autodiff_train_config(self, sample_count: int) -> Dict[str, Union[float, int]]:
        """Build a stable autodiff training config from estimator parameters."""
        if self.penalty not in ('l2', None, 'none'):
            raise ValueError(
                "solver='autodiff' supports only penalty='l2' or no penalty"
            )
        if self.penalty == 'l2' and self.C <= 0.0:
            raise ValueError("C must be positive")
        if float(self.learning_rate) <= 0.0:
            raise ValueError("learning_rate must be positive")
        if int(self.max_iter) <= 0:
            raise ValueError("max_iter must be positive")
        if float(self.tol) < 0.0:
            raise ValueError("tol must be non-negative")
        if int(self.batch_size) < 0:
            raise ValueError("batch_size must be non-negative")
        if int(self.random_seed) < 0:
            raise ValueError("random_seed must be non-negative")

        reg_lambda = 0.0
        if self.penalty == 'l2':
            reg_lambda = 1.0 / (float(max(sample_count, 1)) * float(self.C))

        return {
            'learning_rate': float(self.learning_rate),
            'max_iterations': int(self.max_iter),
            'tolerance': float(self.tol),
            'reg_lambda': float(reg_lambda),
            'batch_size': int(self.batch_size),
            'random_seed': int(self.random_seed),
            'fit_intercept': bool(self.fit_intercept),
        }

    def _fit_autodiff(self, X: np.ndarray, y: np.ndarray) -> 'LogisticRegression':
        """Fit through the shared autodiff training surface."""
        if self.multi_class not in ('ovr', 'multinomial'):
            raise ValueError("multi_class must be either 'ovr' or 'multinomial'")

        from .autodiff import (
            hala_ml_autodiff_binary_logistic_reg_fit,
            hala_ml_autodiff_multiclass_logistic_reg_fit,
        )

        n_classes = len(self.classes_)
        config = self._autodiff_train_config(X.shape[0])

        if n_classes == 2:
            y_binary = (y == self.classes_[1]).astype(np.float64)
            fit_result = hala_ml_autodiff_binary_logistic_reg_fit(
                X,
                y_binary,
                config=config,
                backend=self.backend,
            )
            self.coef_ = np.asarray(fit_result.coef_, dtype=float).reshape(1, -1)
            self.intercept_ = np.asarray([fit_result.intercept_], dtype=float)
            self.fit_report_ = fit_result.report
            self.training_backend_ = fit_result.report.backend
            return self

        if self.multi_class == 'multinomial':
            y_encoded = np.searchsorted(self.classes_, y).astype(np.float64)
            fit_result = hala_ml_autodiff_multiclass_logistic_reg_fit(
                X,
                y_encoded,
                n_classes,
                config=config,
                backend=self.backend,
            )
            self.coef_ = np.asarray(fit_result.coef_, dtype=float)
            self.intercept_ = np.asarray(fit_result.intercept_, dtype=float)
            self.fit_report_ = fit_result.report
            self.training_backend_ = fit_result.report.backend
            return self

        self.coef_ = np.zeros((n_classes, X.shape[1]), dtype=float)
        self.intercept_ = np.zeros(n_classes, dtype=float)
        reports = []
        for i, cls in enumerate(self.classes_):
            y_binary = (y == cls).astype(np.float64)
            fit_result = hala_ml_autodiff_binary_logistic_reg_fit(
                X,
                y_binary,
                config=config,
                backend=self.backend,
            )
            self.coef_[i] = np.asarray(fit_result.coef_, dtype=float).reshape(-1)
            self.intercept_[i] = float(fit_result.intercept_)
            reports.append(fit_result.report)

        self.fit_report_ = tuple(reports)
        self.training_backend_ = reports[0].backend if reports else None
        return self

    def _fit_binary(self, X: np.ndarray, y: np.ndarray) -> Tuple[np.ndarray, float]:
        """拟合二分类问题"""
        n, p = X.shape

        if self.fit_intercept:
            X = np.column_stack([np.ones(n), X])
            p += 1

        # 初始化
        beta = np.zeros(p)

        if self.solver == 'newton':
            beta = self._fit_newton(X, y, beta)
        else:
            beta = self._fit_gradient(X, y, beta)

        if self.fit_intercept:
            return beta[1:], beta[0]
        else:
            return beta, 0.0

    def _sigmoid(self, z: np.ndarray) -> np.ndarray:
        """Sigmoid 函数"""
        # 数值稳定
        z = np.clip(z, -500, 500)
        return 1 / (1 + np.exp(-z))

    def _softmax(self, z: np.ndarray) -> np.ndarray:
        """Row-wise softmax with max-shift stabilization."""
        shifted = z - np.max(z, axis=1, keepdims=True)
        exp_shifted = np.exp(shifted)
        return exp_shifted / np.sum(exp_shifted, axis=1, keepdims=True)

    def _regularized_feature_slice(self) -> slice:
        """Return the coefficient slice that should receive L2 regularization."""
        return slice(1, None) if self.fit_intercept else slice(0, None)

    def _fit_gradient(self, X: np.ndarray, y: np.ndarray,
                      beta: np.ndarray) -> np.ndarray:
        """梯度下降"""
        n = len(y)
        lr = float(self.learning_rate)
        regularized = self._regularized_feature_slice()

        for iteration in range(self.max_iter):
            p = self._sigmoid(X @ beta)

            # 梯度
            gradient = X.T @ (p - y) / n

            # L2 正则化
            if self.penalty == 'l2':
                gradient[regularized] += beta[regularized] / (n * self.C)

            # 更新
            beta_new = beta - lr * gradient

            # 收敛检查
            if np.max(np.abs(beta_new - beta)) < self.tol:
                beta = beta_new
                break

            beta = beta_new

        return beta

    def _fit_newton(self, X: np.ndarray, y: np.ndarray,
                    beta: np.ndarray) -> np.ndarray:
        """Newton-Raphson"""
        n, p = X.shape
        regularized = self._regularized_feature_slice()

        for iteration in range(self.max_iter):
            prob = self._sigmoid(X @ beta)

            # 梯度
            gradient = X.T @ (prob - y) / n

            # Hessian
            W = np.diag(prob * (1 - prob))
            hessian = X.T @ W @ X / n

            # L2 正则化
            if self.penalty == 'l2':
                gradient[regularized] += beta[regularized] / (n * self.C)
                regularized_indices = np.arange(p)[regularized]
                hessian[regularized_indices, regularized_indices] += 1.0 / (n * self.C)

            # 更新
            try:
                delta = np.linalg.solve(hessian + 1e-8 * np.eye(p), gradient)
            except:
                delta = np.linalg.lstsq(hessian, gradient, rcond=None)[0]

            beta_new = beta - delta

            if np.max(np.abs(delta)) < self.tol:
                beta = beta_new
                break

            beta = beta_new

        return beta

    def _fit_multinomial(self, X: np.ndarray, y: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        """Train a true multinomial logistic model using a baseline class."""
        n, p = X.shape
        n_classes = len(self.classes_)

        if self.fit_intercept:
            X = np.column_stack([np.ones(n), X])
            p += 1

        parameters = np.zeros((n_classes - 1, p), dtype=float)
        if self.solver == 'newton':
            parameters = self._fit_multinomial_newton(X, y, parameters)
        else:
            parameters = self._fit_multinomial_gradient(X, y, parameters)

        full_parameters = np.zeros((n_classes, p), dtype=float)
        full_parameters[1:, :] = parameters

        if self.fit_intercept:
            return full_parameters[:, 1:], full_parameters[:, 0]
        return full_parameters, np.zeros(n_classes, dtype=float)

    def _fit_multinomial_gradient(
            self,
            X: np.ndarray,
            y: np.ndarray,
            parameters: np.ndarray) -> np.ndarray:
        """Gradient-descent optimizer for multinomial softmax regression."""
        n = len(y)
        n_classes = len(self.classes_)
        learning_rate = float(self.learning_rate)
        regularized = self._regularized_feature_slice()
        encoded = np.zeros((n, n_classes), dtype=float)
        encoded[np.arange(n), y.astype(np.int64)] = 1.0

        for iteration in range(self.max_iter):
            scores = np.zeros((n, n_classes), dtype=float)
            scores[:, 1:] = X @ parameters.T
            probabilities = self._softmax(scores)
            gradient = ((probabilities - encoded).T @ X)[1:, :] / n

            if self.penalty == 'l2':
                gradient[:, regularized] += parameters[:, regularized] / (n * self.C)

            parameters_new = parameters - learning_rate * gradient
            if np.max(np.abs(parameters_new - parameters)) < self.tol:
                parameters = parameters_new
                break

            parameters = parameters_new

        return parameters

    def _fit_multinomial_newton(
            self,
            X: np.ndarray,
            y: np.ndarray,
            parameters: np.ndarray) -> np.ndarray:
        """Newton updates for multinomial softmax regression."""
        n, p = X.shape
        n_classes = len(self.classes_)
        n_active_classes = n_classes - 1
        regularized = self._regularized_feature_slice()
        encoded = np.zeros((n, n_classes), dtype=float)
        encoded[np.arange(n), y.astype(np.int64)] = 1.0
        encoded = encoded[:, 1:]
        regularization_block = np.zeros((p, p), dtype=float)
        if self.penalty == 'l2':
            regularized_indices = np.arange(p)[regularized]
            regularization_block[regularized_indices, regularized_indices] = 1.0 / (n * self.C)

        for iteration in range(self.max_iter):
            scores = np.zeros((n, n_classes), dtype=float)
            scores[:, 1:] = X @ parameters.T
            probabilities = self._softmax(scores)[:, 1:]
            gradient = ((probabilities - encoded).T @ X) / n

            if self.penalty == 'l2':
                gradient[:, regularized] += parameters[:, regularized] / (n * self.C)

            hessian = np.zeros((n_active_classes * p, n_active_classes * p), dtype=float)
            for class_i in range(n_active_classes):
                prob_i = probabilities[:, class_i]
                row_start = class_i * p
                row_end = row_start + p
                for class_j in range(n_active_classes):
                    if class_i == class_j:
                        weights = prob_i * (1.0 - probabilities[:, class_j])
                    else:
                        weights = -prob_i * probabilities[:, class_j]

                    block = X.T @ (X * weights[:, None]) / n
                    if self.penalty == 'l2' and class_i == class_j:
                        block += regularization_block

                    col_start = class_j * p
                    col_end = col_start + p
                    hessian[row_start:row_end, col_start:col_end] = block

            try:
                delta = np.linalg.solve(
                    hessian + 1e-8 * np.eye(n_active_classes * p),
                    gradient.reshape(-1),
                )
            except:
                delta = np.linalg.lstsq(hessian, gradient.reshape(-1), rcond=None)[0]

            delta = delta.reshape(n_active_classes, p)
            parameters_new = parameters - delta
            if np.max(np.abs(delta)) < self.tol:
                parameters = parameters_new
                break

            parameters = parameters_new

        return parameters

    def decision_function(self, X: np.ndarray) -> np.ndarray:
        """Return raw binary logit scores or multiclass decision scores."""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        scores = X @ self.coef_.T + self.intercept_
        if len(self.classes_) == 2:
            return scores[:, 0]
        return scores

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测概率"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n_classes = len(self.classes_)
        scores = self.decision_function(X)

        if n_classes == 2:
            prob_1 = self._sigmoid(np.asarray(scores, dtype=float))
            return np.column_stack([1 - prob_1, prob_1])

        scores = np.asarray(scores, dtype=float)
        if self.multi_class == 'multinomial':
            return self._softmax(scores)

        probabilities = self._sigmoid(scores)
        row_sums = np.sum(probabilities, axis=1, keepdims=True)
        normalized = probabilities / np.clip(row_sums, 1.0e-12, None)
        zero_rows = np.squeeze(row_sums <= 1.0e-12, axis=1)
        if np.any(zero_rows):
            normalized[zero_rows] = 1.0 / n_classes
        return normalized

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        proba = self.predict_proba(X)
        return self.classes_[np.argmax(proba, axis=1)]

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


# ==================== 第三部分：K近邻 ====================

class KNeighborsClassifier:
    """
    K近邻分类器

    Args:
        n_neighbors: 邻居数量
        weights: 权重方式 ('uniform', 'distance')
        metric: 距离度量 ('euclidean', 'manhattan', 'minkowski')
        p: Minkowski 距离的 p 参数

    Examples:
        >>> model = KNeighborsClassifier(n_neighbors=5)
        >>> model.fit(X_train, y_train)
        >>> y_pred = model.predict(X_test)
    """

    def __init__(self, n_neighbors: int = 5, weights: str = 'uniform',
                 metric: str = 'euclidean', p: int = 2):
        self.n_neighbors = n_neighbors
        self.weights = weights
        self.metric = metric
        self.p = p
        self.X_train = None
        self.y_train = None
        self.classes_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'KNeighborsClassifier':
        """拟合模型（存储训练数据）"""
        self.X_train = np.asarray(X, dtype=float)
        self.y_train = np.asarray(y)
        self.classes_ = np.unique(y)
        return self

    def _compute_distances(self, X: np.ndarray) -> np.ndarray:
        """计算距离矩阵"""
        n_test = X.shape[0]
        n_train = self.X_train.shape[0]

        if self.metric == 'euclidean':
            # 使用向量化计算
            XX = np.sum(X ** 2, axis=1, keepdims=True)
            YY = np.sum(self.X_train ** 2, axis=1)
            XY = X @ self.X_train.T
            distances = np.sqrt(np.maximum(XX + YY - 2 * XY, 0))
        elif self.metric == 'manhattan':
            distances = np.zeros((n_test, n_train))
            for i in range(n_test):
                distances[i] = np.sum(np.abs(X[i] - self.X_train), axis=1)
        else:  # minkowski
            distances = np.zeros((n_test, n_train))
            for i in range(n_test):
                distances[i] = np.sum(np.abs(X[i] - self.X_train) ** self.p, axis=1) ** (1/self.p)

        return distances

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        distances = self._compute_distances(X)
        n_test = X.shape[0]
        predictions = np.zeros(n_test, dtype=self.y_train.dtype)

        for i in range(n_test):
            # 找到 k 个最近邻
            k_indices = np.argsort(distances[i])[:self.n_neighbors]
            k_labels = self.y_train[k_indices]
            k_distances = distances[i, k_indices]

            if self.weights == 'uniform':
                # 多数投票
                unique, counts = np.unique(k_labels, return_counts=True)
                predictions[i] = unique[np.argmax(counts)]
            else:  # distance
                # 距离加权
                weights = 1 / (k_distances + 1e-10)
                class_weights = {}
                for c in self.classes_:
                    mask = k_labels == c
                    class_weights[c] = np.sum(weights[mask])
                predictions[i] = max(class_weights, key=class_weights.get)

        return predictions

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测概率"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        distances = self._compute_distances(X)
        n_test = X.shape[0]
        n_classes = len(self.classes_)
        proba = np.zeros((n_test, n_classes))

        for i in range(n_test):
            k_indices = np.argsort(distances[i])[:self.n_neighbors]
            k_labels = self.y_train[k_indices]
            k_distances = distances[i, k_indices]

            if self.weights == 'uniform':
                for j, c in enumerate(self.classes_):
                    proba[i, j] = np.sum(k_labels == c) / self.n_neighbors
            else:
                weights = 1 / (k_distances + 1e-10)
                total_weight = np.sum(weights)
                for j, c in enumerate(self.classes_):
                    mask = k_labels == c
                    proba[i, j] = np.sum(weights[mask]) / total_weight

        return proba

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


class KNeighborsRegressor:
    """
    K近邻回归

    Args:
        n_neighbors: 邻居数量
        weights: 权重方式 ('uniform', 'distance')
        metric: 距离度量
    """

    def __init__(self, n_neighbors: int = 5, weights: str = 'uniform',
                 metric: str = 'euclidean'):
        self.n_neighbors = n_neighbors
        self.weights = weights
        self.metric = metric
        self.X_train = None
        self.y_train = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'KNeighborsRegressor':
        """拟合模型"""
        self.X_train = np.asarray(X, dtype=float)
        self.y_train = np.asarray(y, dtype=float)
        return self

    def _compute_distances(self, X: np.ndarray) -> np.ndarray:
        """计算距离矩阵"""
        XX = np.sum(X ** 2, axis=1, keepdims=True)
        YY = np.sum(self.X_train ** 2, axis=1)
        XY = X @ self.X_train.T
        return np.sqrt(np.maximum(XX + YY - 2 * XY, 0))

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        distances = self._compute_distances(X)
        n_test = X.shape[0]
        predictions = np.zeros(n_test)

        for i in range(n_test):
            k_indices = np.argsort(distances[i])[:self.n_neighbors]
            k_values = self.y_train[k_indices]
            k_distances = distances[i, k_indices]

            if self.weights == 'uniform':
                predictions[i] = np.mean(k_values)
            else:
                weights = 1 / (k_distances + 1e-10)
                predictions[i] = np.average(k_values, weights=weights)

        return predictions

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """R² 分数"""
        y_pred = self.predict(X)
        ss_res = np.sum((y - y_pred) ** 2)
        ss_tot = np.sum((y - np.mean(y)) ** 2)
        return 1 - ss_res / (ss_tot + 1e-10)


# ==================== 第四部分：朴素贝叶斯 ====================

class GaussianNB:
    """
    高斯朴素贝叶斯分类器

    假设特征服从高斯分布。

    P(y|X) ∝ P(y) ∏ P(xⱼ|y)

    Examples:
        >>> model = GaussianNB()
        >>> model.fit(X_train, y_train)
        >>> y_pred = model.predict(X_test)
    """

    def __init__(self, var_smoothing: float = 1e-9):
        self.var_smoothing = var_smoothing
        self.classes_ = None
        self.class_prior_ = None
        self.theta_ = None  # 类条件均值
        self.var_ = None    # 类条件方差

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'GaussianNB':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y)

        self.classes_ = np.unique(y)
        n_classes = len(self.classes_)
        n_features = X.shape[1]

        self.theta_ = np.zeros((n_classes, n_features))
        self.var_ = np.zeros((n_classes, n_features))
        self.class_prior_ = np.zeros(n_classes)

        for i, c in enumerate(self.classes_):
            X_c = X[y == c]
            self.class_prior_[i] = len(X_c) / len(y)
            self.theta_[i] = np.mean(X_c, axis=0)
            self.var_[i] = np.var(X_c, axis=0) + self.var_smoothing

        return self

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测概率"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        n_samples = X.shape[0]
        n_classes = len(self.classes_)
        log_proba = np.zeros((n_samples, n_classes))

        for i in range(n_classes):
            # 对数似然
            log_likelihood = -0.5 * np.sum(
                np.log(2 * np.pi * self.var_[i]) +
                (X - self.theta_[i]) ** 2 / self.var_[i],
                axis=1
            )
            log_proba[:, i] = np.log(self.class_prior_[i]) + log_likelihood

        # 归一化
        log_proba -= np.max(log_proba, axis=1, keepdims=True)
        proba = np.exp(log_proba)
        proba /= np.sum(proba, axis=1, keepdims=True)

        return proba

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        proba = self.predict_proba(X)
        return self.classes_[np.argmax(proba, axis=1)]

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


class MultinomialNB:
    """
    多项式朴素贝叶斯分类器

    适用于离散特征（如词频）。

    Args:
        alpha: 拉普拉斯平滑参数
    """

    def __init__(self, alpha: float = 1.0):
        self.alpha = alpha
        self.classes_ = None
        self.class_prior_ = None
        self.feature_prob_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'MultinomialNB':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y)

        self.classes_ = np.unique(y)
        n_classes = len(self.classes_)
        n_features = X.shape[1]

        self.feature_prob_ = np.zeros((n_classes, n_features))
        self.class_prior_ = np.zeros(n_classes)

        for i, c in enumerate(self.classes_):
            X_c = X[y == c]
            self.class_prior_[i] = len(X_c) / len(y)

            # 特征计数（带拉普拉斯平滑）
            feature_count = np.sum(X_c, axis=0) + self.alpha
            total_count = np.sum(feature_count)
            self.feature_prob_[i] = feature_count / total_count

        return self

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测概率"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        n_samples = X.shape[0]
        n_classes = len(self.classes_)
        log_proba = np.zeros((n_samples, n_classes))

        for i in range(n_classes):
            log_proba[:, i] = (np.log(self.class_prior_[i]) +
                               X @ np.log(self.feature_prob_[i]))

        # 归一化
        log_proba -= np.max(log_proba, axis=1, keepdims=True)
        proba = np.exp(log_proba)
        proba /= np.sum(proba, axis=1, keepdims=True)

        return proba

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        proba = self.predict_proba(X)
        return self.classes_[np.argmax(proba, axis=1)]

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


# ==================== 第五部分：支持向量机 ====================

class LinearSVC:
    """
    线性支持向量分类器

    使用随机梯度下降和合页损失。

    Args:
        C: 正则化参数
        max_iter: 最大迭代次数
        tol: 收敛容差

    Examples:
        >>> model = LinearSVC(C=1.0)
        >>> model.fit(X_train, y_train)
        >>> y_pred = model.predict(X_test)
    """

    def __init__(self, C: float = 1.0, max_iter: int = 1000,
                 tol: float = 1e-4, learning_rate: float = 0.01):
        self.C = C
        self.max_iter = max_iter
        self.tol = tol
        self.learning_rate = learning_rate
        self.coef_ = None
        self.intercept_ = 0.0
        self.classes_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'LinearSVC':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y)

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n, p = X.shape
        self.classes_ = np.unique(y)

        # 转换为 {-1, 1}
        y_binary = np.where(y == self.classes_[0], -1, 1)

        # 初始化
        self.coef_ = np.zeros(p)
        self.intercept_ = 0.0

        # 随机梯度下降
        for iteration in range(self.max_iter):
            # 随机打乱
            indices = np.random.permutation(n)

            for i in indices:
                margin = y_binary[i] * (X[i] @ self.coef_ + self.intercept_)

                if margin < 1:
                    # 合页损失梯度
                    self.coef_ = (1 - self.learning_rate / self.C) * self.coef_ + \
                                 self.learning_rate * y_binary[i] * X[i]
                    self.intercept_ += self.learning_rate * y_binary[i]
                else:
                    self.coef_ = (1 - self.learning_rate / self.C) * self.coef_

        return self

    def decision_function(self, X: np.ndarray) -> np.ndarray:
        """决策函数"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)
        return X @ self.coef_ + self.intercept_

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        scores = self.decision_function(X)
        return np.where(scores >= 0, self.classes_[1], self.classes_[0])

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


class LinearSVR:
    """
    线性支持向量回归

    使用 ε-不敏感损失。

    Args:
        C: 正则化参数
        epsilon: 不敏感区宽度
        max_iter: 最大迭代次数
    """

    def __init__(self, C: float = 1.0, epsilon: float = 0.1,
                 max_iter: int = 1000, learning_rate: float = 0.01):
        self.C = C
        self.epsilon = epsilon
        self.max_iter = max_iter
        self.learning_rate = learning_rate
        self.coef_ = None
        self.intercept_ = 0.0

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'LinearSVR':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y, dtype=float)

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n, p = X.shape

        self.coef_ = np.zeros(p)
        self.intercept_ = 0.0

        for iteration in range(self.max_iter):
            indices = np.random.permutation(n)

            for i in indices:
                pred = X[i] @ self.coef_ + self.intercept_
                error = y[i] - pred

                if error > self.epsilon:
                    self.coef_ = (1 - self.learning_rate / self.C) * self.coef_ + \
                                 self.learning_rate * X[i]
                    self.intercept_ += self.learning_rate
                elif error < -self.epsilon:
                    self.coef_ = (1 - self.learning_rate / self.C) * self.coef_ - \
                                 self.learning_rate * X[i]
                    self.intercept_ -= self.learning_rate
                else:
                    self.coef_ = (1 - self.learning_rate / self.C) * self.coef_

        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)
        return X @ self.coef_ + self.intercept_

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """R² 分数"""
        y_pred = self.predict(X)
        ss_res = np.sum((y - y_pred) ** 2)
        ss_tot = np.sum((y - np.mean(y)) ** 2)
        return 1 - ss_res / (ss_tot + 1e-10)


# ==================== 第六部分：决策树 ====================

class DecisionTreeClassifier:
    """
    决策树分类器

    使用 CART 算法（基尼不纯度或信息增益）。

    Args:
        max_depth: 最大深度
        min_samples_split: 分裂所需最小样本数
        min_samples_leaf: 叶节点最小样本数
        criterion: 分裂准则 ('gini', 'entropy')

    Examples:
        >>> model = DecisionTreeClassifier(max_depth=5)
        >>> model.fit(X_train, y_train)
        >>> y_pred = model.predict(X_test)
    """

    def __init__(self, max_depth: int = None, min_samples_split: int = 2,
                 min_samples_leaf: int = 1, criterion: str = 'gini'):
        self.max_depth = max_depth
        self.min_samples_split = min_samples_split
        self.min_samples_leaf = min_samples_leaf
        self.criterion = criterion
        self.tree_ = None
        self.classes_ = None
        self.n_features_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'DecisionTreeClassifier':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y)

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        self.n_features_ = X.shape[1]
        self.classes_ = np.unique(y)

        self.tree_ = self._build_tree(X, y, depth=0)

        return self

    def _gini(self, y: np.ndarray) -> float:
        """基尼不纯度"""
        classes, counts = np.unique(y, return_counts=True)
        probs = counts / len(y)
        return 1 - np.sum(probs ** 2)

    def _entropy(self, y: np.ndarray) -> float:
        """信息熵"""
        classes, counts = np.unique(y, return_counts=True)
        probs = counts / len(y)
        return -np.sum(probs * np.log2(probs + 1e-10))

    def _impurity(self, y: np.ndarray) -> float:
        """计算不纯度"""
        if self.criterion == 'gini':
            return self._gini(y)
        else:
            return self._entropy(y)

    def _best_split(self, X: np.ndarray, y: np.ndarray) -> Tuple[int, float, float]:
        """找到最佳分裂点"""
        n, p = X.shape
        best_gain = -np.inf
        best_feature = 0
        best_threshold = 0

        current_impurity = self._impurity(y)

        for feature in range(p):
            thresholds = np.unique(X[:, feature])

            for threshold in thresholds:
                left_mask = X[:, feature] <= threshold
                right_mask = ~left_mask

                if np.sum(left_mask) < self.min_samples_leaf or \
                   np.sum(right_mask) < self.min_samples_leaf:
                    continue

                left_impurity = self._impurity(y[left_mask])
                right_impurity = self._impurity(y[right_mask])

                n_left = np.sum(left_mask)
                n_right = np.sum(right_mask)

                weighted_impurity = (n_left * left_impurity + n_right * right_impurity) / n
                gain = current_impurity - weighted_impurity

                if gain > best_gain:
                    best_gain = gain
                    best_feature = feature
                    best_threshold = threshold

        return best_feature, best_threshold, best_gain

    def _build_tree(self, X: np.ndarray, y: np.ndarray, depth: int) -> Dict:
        """递归构建树"""
        n = len(y)

        # 叶节点条件
        if (self.max_depth is not None and depth >= self.max_depth) or \
           n < self.min_samples_split or \
           len(np.unique(y)) == 1:
            # 返回叶节点
            classes, counts = np.unique(y, return_counts=True)
            return {
                'is_leaf': True,
                'class': classes[np.argmax(counts)],
                'proba': {c: cnt/n for c, cnt in zip(classes, counts)}
            }

        # 找最佳分裂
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

    def _predict_sample(self, x: np.ndarray, node: Dict) -> Tuple:
        """预测单个样本"""
        if node['is_leaf']:
            return node['class'], node['proba']

        if x[node['feature']] <= node['threshold']:
            return self._predict_sample(x, node['left'])
        else:
            return self._predict_sample(x, node['right'])

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        predictions = np.array([self._predict_sample(x, self.tree_)[0] for x in X])
        return predictions

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测概率"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        n = X.shape[0]
        n_classes = len(self.classes_)
        proba = np.zeros((n, n_classes))

        for i, x in enumerate(X):
            _, p = self._predict_sample(x, self.tree_)
            for j, c in enumerate(self.classes_):
                proba[i, j] = p.get(c, 0)

        return proba

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


class DecisionTreeRegressor:
    """
    决策树回归器

    使用 MSE 作为分裂准则。

    Args:
        max_depth: 最大深度
        min_samples_split: 分裂所需最小样本数
        min_samples_leaf: 叶节点最小样本数
    """

    def __init__(self, max_depth: int = None, min_samples_split: int = 2,
                 min_samples_leaf: int = 1):
        self.max_depth = max_depth
        self.min_samples_split = min_samples_split
        self.min_samples_leaf = min_samples_leaf
        self.tree_ = None
        self.n_features_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'DecisionTreeRegressor':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y, dtype=float)

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        self.n_features_ = X.shape[1]
        self.tree_ = self._build_tree(X, y, depth=0)

        return self

    def _mse(self, y: np.ndarray) -> float:
        """均方误差"""
        if len(y) == 0:
            return 0
        return np.mean((y - np.mean(y)) ** 2)

    def _best_split(self, X: np.ndarray, y: np.ndarray) -> Tuple[int, float, float]:
        """找到最佳分裂点"""
        n, p = X.shape
        best_mse = np.inf
        best_feature = 0
        best_threshold = 0

        for feature in range(p):
            thresholds = np.unique(X[:, feature])

            for threshold in thresholds:
                left_mask = X[:, feature] <= threshold
                right_mask = ~left_mask

                if np.sum(left_mask) < self.min_samples_leaf or \
                   np.sum(right_mask) < self.min_samples_leaf:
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

    def _build_tree(self, X: np.ndarray, y: np.ndarray, depth: int) -> Dict:
        """递归构建树"""
        n = len(y)

        if (self.max_depth is not None and depth >= self.max_depth) or \
           n < self.min_samples_split:
            return {
                'is_leaf': True,
                'value': np.mean(y)
            }

        feature, threshold, mse = self._best_split(X, y)

        if mse >= self._mse(y):
            return {
                'is_leaf': True,
                'value': np.mean(y)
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

    def _predict_sample(self, x: np.ndarray, node: Dict) -> float:
        """预测单个样本"""
        if node['is_leaf']:
            return node['value']

        if x[node['feature']] <= node['threshold']:
            return self._predict_sample(x, node['left'])
        else:
            return self._predict_sample(x, node['right'])

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        return np.array([self._predict_sample(x, self.tree_) for x in X])

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """R² 分数"""
        y_pred = self.predict(X)
        ss_res = np.sum((y - y_pred) ** 2)
        ss_tot = np.sum((y - np.mean(y)) ** 2)
        return 1 - ss_res / (ss_tot + 1e-10)


# ==================== 第七部分：线性判别分析 ====================

class LinearDiscriminantAnalysis:
    """
    线性判别分析 (LDA)

    用于降维和分类。

    Args:
        n_components: 保留的成分数

    Examples:
        >>> model = LinearDiscriminantAnalysis(n_components=2)
        >>> X_transformed = model.fit_transform(X, y)
    """

    def __init__(self, n_components: int = None):
        self.n_components = n_components
        self.classes_ = None
        self.priors_ = None
        self.means_ = None
        self.covariance_ = None
        self.scalings_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'LinearDiscriminantAnalysis':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y)

        self.classes_ = np.unique(y)
        n_classes = len(self.classes_)
        n, p = X.shape

        if self.n_components is None:
            self.n_components = min(n_classes - 1, p)

        # 类先验和均值
        self.priors_ = np.zeros(n_classes)
        self.means_ = np.zeros((n_classes, p))

        for i, c in enumerate(self.classes_):
            X_c = X[y == c]
            self.priors_[i] = len(X_c) / n
            self.means_[i] = np.mean(X_c, axis=0)

        # 类内散度矩阵
        Sw = np.zeros((p, p))
        for i, c in enumerate(self.classes_):
            X_c = X[y == c]
            X_c_centered = X_c - self.means_[i]
            Sw += X_c_centered.T @ X_c_centered

        # 类间散度矩阵
        overall_mean = np.mean(X, axis=0)
        Sb = np.zeros((p, p))
        for i, c in enumerate(self.classes_):
            n_c = np.sum(y == c)
            mean_diff = (self.means_[i] - overall_mean).reshape(-1, 1)
            Sb += n_c * (mean_diff @ mean_diff.T)

        # 求解广义特征值问题
        Sw += 1e-6 * np.eye(p)  # 正则化
        eigvals, eigvecs = np.linalg.eig(np.linalg.solve(Sw, Sb))

        # 排序并选择
        idx = np.argsort(eigvals)[::-1]
        self.scalings_ = eigvecs[:, idx[:self.n_components]].real

        # 池化协方差
        self.covariance_ = Sw / (n - n_classes)

        return self

    def transform(self, X: np.ndarray) -> np.ndarray:
        """降维"""
        X = np.asarray(X, dtype=float)
        return X @ self.scalings_

    def fit_transform(self, X: np.ndarray, y: np.ndarray) -> np.ndarray:
        """拟合并降维"""
        self.fit(X, y)
        return self.transform(X)

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        # 计算每个类的判别函数
        n = X.shape[0]
        n_classes = len(self.classes_)
        scores = np.zeros((n, n_classes))

        cov_inv = np.linalg.inv(self.covariance_ + 1e-6 * np.eye(self.covariance_.shape[0]))

        for i in range(n_classes):
            diff = X - self.means_[i]
            scores[:, i] = (np.log(self.priors_[i]) -
                           0.5 * np.sum(diff @ cov_inv * diff, axis=1))

        return self.classes_[np.argmax(scores, axis=1)]

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测概率"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        n = X.shape[0]
        n_classes = len(self.classes_)
        log_proba = np.zeros((n, n_classes))

        cov_inv = np.linalg.inv(self.covariance_ + 1e-6 * np.eye(self.covariance_.shape[0]))

        for i in range(n_classes):
            diff = X - self.means_[i]
            log_proba[:, i] = (np.log(self.priors_[i]) -
                              0.5 * np.sum(diff @ cov_inv * diff, axis=1))

        # 归一化
        log_proba -= np.max(log_proba, axis=1, keepdims=True)
        proba = np.exp(log_proba)
        proba /= np.sum(proba, axis=1, keepdims=True)

        return proba

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


class BernoulliNB:
    """
    伯努利朴素贝叶斯分类器

    适用于二值特征（0/1）。

    P(xⱼ|y) = P(j|y)^xⱼ * (1 - P(j|y))^(1-xⱼ)

    Args:
        alpha: 拉普拉斯平滑参数
        binarize: 二值化阈值（None 表示输入已经是二值的）

    Examples:
        >>> model = BernoulliNB()
        >>> model.fit(X_train, y_train)
        >>> y_pred = model.predict(X_test)
    """

    def __init__(self, alpha: float = 1.0, binarize: float = 0.0):
        self.alpha = alpha
        self.binarize = binarize
        self.classes_ = None
        self.class_prior_ = None
        self.feature_prob_ = None

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'BernoulliNB':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y)

        if self.binarize is not None:
            X = (X > self.binarize).astype(float)

        self.classes_ = np.unique(y)
        n_classes = len(self.classes_)
        n_features = X.shape[1]

        self.feature_prob_ = np.zeros((n_classes, n_features))
        self.class_prior_ = np.zeros(n_classes)

        for i, c in enumerate(self.classes_):
            X_c = X[y == c]
            self.class_prior_[i] = len(X_c) / len(y)
            # 带拉普拉斯平滑的特征概率
            self.feature_prob_[i] = (np.sum(X_c, axis=0) + self.alpha) / (len(X_c) + 2 * self.alpha)

        return self

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测概率"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        if self.binarize is not None:
            X = (X > self.binarize).astype(float)

        n_samples = X.shape[0]
        n_classes = len(self.classes_)
        log_proba = np.zeros((n_samples, n_classes))

        for i in range(n_classes):
            log_p = np.log(self.feature_prob_[i] + 1e-300)
            log_1mp = np.log(1 - self.feature_prob_[i] + 1e-300)
            log_proba[:, i] = (np.log(self.class_prior_[i]) +
                               X @ log_p + (1 - X) @ log_1mp)

        # 归一化
        log_proba -= np.max(log_proba, axis=1, keepdims=True)
        proba = np.exp(log_proba)
        proba /= np.sum(proba, axis=1, keepdims=True)

        return proba

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        proba = self.predict_proba(X)
        return self.classes_[np.argmax(proba, axis=1)]

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


class SVC:
    """
    支持向量分类器（核方法）

    使用 SMO 简化算法求解对偶问题。

    Args:
        C: 正则化参数
        kernel: 核函数 ('linear', 'rbf', 'poly', 'sigmoid')
        degree: 多项式核次数
        gamma: 核系数 ('scale', 'auto' 或浮点数)
        coef0: 核函数常数项
        max_iter: 最大迭代次数
        tol: 收敛容差

    Examples:
        >>> model = SVC(kernel='rbf', C=1.0)
        >>> model.fit(X_train, y_train)
        >>> y_pred = model.predict(X_test)
    """

    def __init__(self, C: float = 1.0, kernel: str = 'rbf',
                 degree: int = 3, gamma='scale', coef0: float = 0.0,
                 max_iter: int = 1000, tol: float = 1e-3):
        self.C = C
        self.kernel = kernel
        self.degree = degree
        self.gamma = gamma
        self.coef0 = coef0
        self.max_iter = max_iter
        self.tol = tol
        self.support_vectors_ = None
        self.dual_coef_ = None
        self.intercept_ = 0.0
        self.classes_ = None
        self._X_train = None
        self._y_train = None
        self._alphas = None
        self._gamma_val = None

    def _compute_gamma(self, X: np.ndarray):
        """计算 gamma 值"""
        if self.gamma == 'scale':
            self._gamma_val = 1.0 / (X.shape[1] * np.var(X))
        elif self.gamma == 'auto':
            self._gamma_val = 1.0 / X.shape[1]
        else:
            self._gamma_val = float(self.gamma)

    def _kernel_func(self, X1: np.ndarray, X2: np.ndarray) -> np.ndarray:
        """计算核矩阵"""
        if self.kernel == 'linear':
            return X1 @ X2.T
        elif self.kernel == 'rbf':
            XX1 = np.sum(X1 ** 2, axis=1, keepdims=True)
            XX2 = np.sum(X2 ** 2, axis=1)
            dist = XX1 + XX2 - 2 * X1 @ X2.T
            return np.exp(-self._gamma_val * dist)
        elif self.kernel == 'poly':
            return (self._gamma_val * X1 @ X2.T + self.coef0) ** self.degree
        elif self.kernel == 'sigmoid':
            return np.tanh(self._gamma_val * X1 @ X2.T + self.coef0)
        else:
            raise ValueError(f"未知核函数: {self.kernel}")

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'SVC':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y)

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        self.classes_ = np.unique(y)
        n_classes = len(self.classes_)

        if n_classes == 2:
            # 二分类
            y_binary = np.where(y == self.classes_[0], -1.0, 1.0)
            self._fit_binary(X, y_binary)
        else:
            # 多分类 OvR
            self._models = []
            for c in self.classes_:
                y_binary = np.where(y == c, 1.0, -1.0)
                model = SVC(C=self.C, kernel=self.kernel, degree=self.degree,
                           gamma=self.gamma, coef0=self.coef0,
                           max_iter=self.max_iter, tol=self.tol)
                model._fit_binary(X, y_binary)
                model.classes_ = self.classes_
                self._models.append(model)

        return self

    def _fit_binary(self, X: np.ndarray, y: np.ndarray):
        """拟合二分类 SVM（简化 SMO）"""
        n = X.shape[0]
        self._X_train = X.copy()
        self._y_train = y.copy()
        self._compute_gamma(X)

        # 核矩阵
        K = self._kernel_func(X, X)

        # 初始化
        alphas = np.zeros(n)
        b = 0.0

        for iteration in range(self.max_iter):
            alpha_changed = 0

            for i in range(n):
                # 计算 E_i
                f_i = np.sum(alphas * y * K[i]) + b
                E_i = f_i - y[i]

                # 检查 KKT 条件
                if (y[i] * E_i < -self.tol and alphas[i] < self.C) or \
                   (y[i] * E_i > self.tol and alphas[i] > 0):

                    # 随机选择 j
                    j = i
                    while j == i:
                        j = np.random.randint(0, n)

                    f_j = np.sum(alphas * y * K[j]) + b
                    E_j = f_j - y[j]

                    alpha_i_old = alphas[i]
                    alpha_j_old = alphas[j]

                    # 计算边界
                    if y[i] != y[j]:
                        L = max(0, alphas[j] - alphas[i])
                        H = min(self.C, self.C + alphas[j] - alphas[i])
                    else:
                        L = max(0, alphas[i] + alphas[j] - self.C)
                        H = min(self.C, alphas[i] + alphas[j])

                    if L >= H:
                        continue

                    eta = 2 * K[i, j] - K[i, i] - K[j, j]
                    if eta >= 0:
                        continue

                    # 更新 alpha_j
                    alphas[j] -= y[j] * (E_i - E_j) / eta
                    alphas[j] = np.clip(alphas[j], L, H)

                    if abs(alphas[j] - alpha_j_old) < 1e-5:
                        continue

                    # 更新 alpha_i
                    alphas[i] += y[i] * y[j] * (alpha_j_old - alphas[j])

                    # 更新 b
                    b1 = b - E_i - y[i] * (alphas[i] - alpha_i_old) * K[i, i] - \
                         y[j] * (alphas[j] - alpha_j_old) * K[i, j]
                    b2 = b - E_j - y[i] * (alphas[i] - alpha_i_old) * K[i, j] - \
                         y[j] * (alphas[j] - alpha_j_old) * K[j, j]

                    if 0 < alphas[i] < self.C:
                        b = b1
                    elif 0 < alphas[j] < self.C:
                        b = b2
                    else:
                        b = (b1 + b2) / 2

                    alpha_changed += 1

            if alpha_changed == 0:
                break

        self._alphas = alphas
        self.intercept_ = b

        # 支持向量
        sv_mask = alphas > 1e-7
        self.support_vectors_ = X[sv_mask]
        self.dual_coef_ = (alphas * y)[sv_mask]

    def decision_function(self, X: np.ndarray) -> np.ndarray:
        """决策函数"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        if hasattr(self, '_models'):
            # 多分类
            scores = np.zeros((X.shape[0], len(self.classes_)))
            for i, model in enumerate(self._models):
                scores[:, i] = model.decision_function(X).ravel()
            return scores

        K = self._kernel_func(X, self.support_vectors_)
        return K @ self.dual_coef_ + self.intercept_

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        if hasattr(self, '_models'):
            scores = self.decision_function(X)
            return self.classes_[np.argmax(scores, axis=1)]

        scores = self.decision_function(X)
        return np.where(scores >= 0, self.classes_[1], self.classes_[0])

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


class SVR:
    """
    支持向量回归（核方法）

    使用 ε-不敏感损失的核 SVR。

    Args:
        C: 正则化参数
        kernel: 核函数 ('linear', 'rbf', 'poly', 'sigmoid')
        degree: 多项式核次数
        gamma: 核系数
        epsilon: ε-不敏感区宽度
        max_iter: 最大迭代次数

    Examples:
        >>> model = SVR(kernel='rbf', C=1.0)
        >>> model.fit(X_train, y_train)
        >>> y_pred = model.predict(X_test)
    """

    def __init__(self, C: float = 1.0, kernel: str = 'rbf',
                 degree: int = 3, gamma='scale', coef0: float = 0.0,
                 epsilon: float = 0.1, max_iter: int = 1000):
        self.C = C
        self.kernel = kernel
        self.degree = degree
        self.gamma = gamma
        self.coef0 = coef0
        self.epsilon = epsilon
        self.max_iter = max_iter
        self.support_vectors_ = None
        self._X_train = None
        self._alphas = None
        self._alphas_star = None
        self.intercept_ = 0.0
        self._gamma_val = None

    def _compute_gamma(self, X: np.ndarray):
        """计算 gamma 值"""
        if self.gamma == 'scale':
            self._gamma_val = 1.0 / (X.shape[1] * np.var(X) + 1e-10)
        elif self.gamma == 'auto':
            self._gamma_val = 1.0 / X.shape[1]
        else:
            self._gamma_val = float(self.gamma)

    def _kernel_func(self, X1: np.ndarray, X2: np.ndarray) -> np.ndarray:
        """计算核矩阵"""
        if self.kernel == 'linear':
            return X1 @ X2.T
        elif self.kernel == 'rbf':
            XX1 = np.sum(X1 ** 2, axis=1, keepdims=True)
            XX2 = np.sum(X2 ** 2, axis=1)
            dist = XX1 + XX2 - 2 * X1 @ X2.T
            return np.exp(-self._gamma_val * dist)
        elif self.kernel == 'poly':
            return (self._gamma_val * X1 @ X2.T + self.coef0) ** self.degree
        elif self.kernel == 'sigmoid':
            return np.tanh(self._gamma_val * X1 @ X2.T + self.coef0)
        else:
            raise ValueError(f"未知核函数: {self.kernel}")

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'SVR':
        """拟合模型（简化 SMO 用于回归）"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y, dtype=float)

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        n = X.shape[0]
        self._X_train = X.copy()
        self._compute_gamma(X)

        K = self._kernel_func(X, X)

        # 使用梯度下降近似求解对偶问题
        alphas = np.zeros(n)       # α
        alphas_star = np.zeros(n)  # α*
        b = 0.0
        lr = 0.01

        for iteration in range(self.max_iter):
            for i in range(n):
                f_i = np.sum((alphas - alphas_star) * K[i]) + b
                error = f_i - y[i]

                # 更新 α_i
                if error > self.epsilon:
                    alphas_star[i] = min(alphas_star[i] + lr, self.C)
                elif error < -self.epsilon:
                    alphas[i] = min(alphas[i] + lr, self.C)

                # 衰减
                alphas[i] = max(0, alphas[i] - lr * 0.01)
                alphas_star[i] = max(0, alphas_star[i] - lr * 0.01)

            # 更新 b
            sv_mask = ((alphas > 1e-7) & (alphas < self.C - 1e-7)) | \
                      ((alphas_star > 1e-7) & (alphas_star < self.C - 1e-7))
            if np.any(sv_mask):
                sv_indices = np.where(sv_mask)[0]
                b_vals = []
                for i in sv_indices:
                    f_i = np.sum((alphas - alphas_star) * K[i])
                    if alphas[i] > 1e-7 and alphas[i] < self.C - 1e-7:
                        b_vals.append(y[i] - f_i - self.epsilon)
                    elif alphas_star[i] > 1e-7 and alphas_star[i] < self.C - 1e-7:
                        b_vals.append(y[i] - f_i + self.epsilon)
                if b_vals:
                    b = np.mean(b_vals)

        self._alphas = alphas
        self._alphas_star = alphas_star
        self.intercept_ = b

        sv_mask = (alphas > 1e-7) | (alphas_star > 1e-7)
        self.support_vectors_ = X[sv_mask]

        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        K = self._kernel_func(X, self._X_train)
        return K @ (self._alphas - self._alphas_star) + self.intercept_

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """R² 分数"""
        y_pred = self.predict(X)
        ss_res = np.sum((y - y_pred) ** 2)
        ss_tot = np.sum((y - np.mean(y)) ** 2)
        return 1 - ss_res / (ss_tot + 1e-10)


class Perceptron:
    """
    感知机分类器

    线性二分类器，使用感知机学习规则。

    Args:
        max_iter: 最大迭代次数
        tol: 收敛容差
        eta0: 学习率
        random_state: 随机种子

    Examples:
        >>> model = Perceptron(max_iter=1000)
        >>> model.fit(X_train, y_train)
        >>> y_pred = model.predict(X_test)
    """

    def __init__(self, max_iter: int = 1000, tol: float = 1e-3,
                 eta0: float = 1.0, random_state: int = None):
        self.max_iter = max_iter
        self.tol = tol
        self.eta0 = eta0
        self.random_state = random_state
        self.coef_ = None
        self.intercept_ = 0.0
        self.classes_ = None
        self.n_iter_ = 0

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'Perceptron':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y)

        if X.ndim == 1:
            X = X.reshape(-1, 1)

        if self.random_state is not None:
            np.random.seed(self.random_state)

        n, p = X.shape
        self.classes_ = np.unique(y)
        n_classes = len(self.classes_)

        if n_classes == 2:
            # 二分类
            y_binary = np.where(y == self.classes_[0], -1.0, 1.0)
            self.coef_ = np.zeros(p)
            self.intercept_ = 0.0

            for epoch in range(self.max_iter):
                errors = 0
                indices = np.random.permutation(n)

                for i in indices:
                    score = X[i] @ self.coef_ + self.intercept_
                    if y_binary[i] * score <= 0:
                        self.coef_ += self.eta0 * y_binary[i] * X[i]
                        self.intercept_ += self.eta0 * y_binary[i]
                        errors += 1

                self.n_iter_ = epoch + 1
                if errors == 0:
                    break
        else:
            # 多分类 OvR
            self.coef_ = np.zeros((n_classes, p))
            self.intercept_ = np.zeros(n_classes)

            for k, c in enumerate(self.classes_):
                y_binary = np.where(y == c, 1.0, -1.0)
                w = np.zeros(p)
                b = 0.0

                for epoch in range(self.max_iter):
                    errors = 0
                    indices = np.random.permutation(n)

                    for i in indices:
                        score = X[i] @ w + b
                        if y_binary[i] * score <= 0:
                            w += self.eta0 * y_binary[i] * X[i]
                            b += self.eta0 * y_binary[i]
                            errors += 1

                    if errors == 0:
                        break

                self.coef_[k] = w
                self.intercept_[k] = b

        return self

    def decision_function(self, X: np.ndarray) -> np.ndarray:
        """决策函数"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        if self.coef_.ndim == 1:
            return X @ self.coef_ + self.intercept_
        else:
            return X @ self.coef_.T + self.intercept_

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        scores = self.decision_function(X)

        if scores.ndim == 1:
            return np.where(scores >= 0, self.classes_[1], self.classes_[0])
        else:
            return self.classes_[np.argmax(scores, axis=1)]

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


# ==================== 导出 ====================

__all__ = [
    "ClassificationResult", "RegressionResult",
    # 线性回归
    'LinearRegression', 'Ridge', 'Lasso', 'ElasticNet',

    # 逻辑回归
    'LogisticRegression',

    # K近邻
    'KNeighborsClassifier', 'KNeighborsRegressor',

    # 朴素贝叶斯
    'GaussianNB', 'MultinomialNB',

    # 支持向量机
    'LinearSVC', 'LinearSVR', 'SVC', 'SVR',

    # 决策树
    'DecisionTreeClassifier', 'DecisionTreeRegressor',

    # 朴素贝叶斯（补充）
    'BernoulliNB',

    # 感知机
    'Perceptron',

    # 判别分析
    'LinearDiscriminantAnalysis',
]
