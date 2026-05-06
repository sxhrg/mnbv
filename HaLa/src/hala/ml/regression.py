"""
HaLa 机器学习 - 回归算法

提供各种回归算法的纯 numpy 实现。
本模块作为便捷入口，汇总所有回归相关算法。

包含：
- 线性回归 (LinearRegression)
- 岭回归 (Ridge)
- Lasso 回归 (Lasso)
- 弹性网络 (ElasticNet)
- 决策树回归器 (DecisionTreeRegressor)
- 随机森林回归器 (RandomForestRegressor)
- 梯度提升回归器 (GradientBoostingRegressor)
- K 近邻回归器 (KNeighborsRegressor)
- 支持向量回归 (SVR, LinearSVR)
- 多层感知机回归器 (MLPRegressor)

所有实现均使用纯 numpy，无外部依赖。
"""

import numpy as np
from typing import Union, Optional, Tuple, List, Dict

# 从 supervised 模块导入基础回归器
from hala.ml.supervised import (
    RegressionResult,
    LinearRegression,
    Ridge,
    Lasso,
    ElasticNet,
    DecisionTreeRegressor,
    KNeighborsRegressor,
    LinearSVR,
    SVR,
)

# 从 ensemble 模块导入集成回归器
from hala.ml.ensemble import (
    RandomForestRegressor,
    GradientBoostingRegressor,
    XGBoostRegressor,
)


class MLPRegressor:
    """
    多层感知机回归器

    使用反向传播训练的前馈神经网络，用于回归任务。

    Args:
        hidden_layer_sizes: 隐藏层大小，如 (100,) 或 (64, 32)
        activation: 激活函数 ('relu', 'tanh', 'logistic', 'identity')
        solver: 优化器 ('sgd', 'adam')
        alpha: L2 正则化参数
        learning_rate_init: 初始学习率
        max_iter: 最大迭代次数
        batch_size: 小批量大小 ('auto' 或整数)
        tol: 收敛容差
        random_state: 随机种子

    Examples:
        >>> model = MLPRegressor(hidden_layer_sizes=(64, 32))
        >>> model.fit(X_train, y_train)
        >>> y_pred = model.predict(X_test)
        >>> r2 = model.score(X_test, y_test)
    """

    def __init__(self, hidden_layer_sizes: tuple = (100,),
                 activation: str = 'relu', solver: str = 'adam',
                 alpha: float = 0.0001, learning_rate_init: float = 0.001,
                 max_iter: int = 200, batch_size='auto',
                 tol: float = 1e-4, random_state: int = None):
        self.hidden_layer_sizes = hidden_layer_sizes
        self.activation = activation
        self.solver = solver
        self.alpha = alpha
        self.learning_rate_init = learning_rate_init
        self.max_iter = max_iter
        self.batch_size = batch_size
        self.tol = tol
        self.random_state = random_state

        self.coefs_ = None
        self.intercepts_ = None
        self.n_iter_ = 0
        self.loss_curve_ = []

    def _init_weights(self, layer_sizes: List[int]):
        """Xavier 初始化权重"""
        self.coefs_ = []
        self.intercepts_ = []

        for i in range(len(layer_sizes) - 1):
            fan_in = layer_sizes[i]
            fan_out = layer_sizes[i + 1]
            limit = np.sqrt(6.0 / (fan_in + fan_out))
            W = np.random.uniform(-limit, limit, (fan_in, fan_out))
            b = np.zeros(fan_out)
            self.coefs_.append(W)
            self.intercepts_.append(b)

    def _activate(self, z: np.ndarray) -> np.ndarray:
        """前向激活"""
        if self.activation == 'relu':
            return np.maximum(0, z)
        elif self.activation == 'tanh':
            return np.tanh(z)
        elif self.activation == 'logistic':
            return 1.0 / (1.0 + np.exp(-np.clip(z, -500, 500)))
        else:  # identity
            return z

    def _activate_derivative(self, z: np.ndarray, a: np.ndarray) -> np.ndarray:
        """激活函数导数"""
        if self.activation == 'relu':
            return (z > 0).astype(float)
        elif self.activation == 'tanh':
            return 1 - a ** 2
        elif self.activation == 'logistic':
            return a * (1 - a)
        else:  # identity
            return np.ones_like(z)

    def _forward(self, X: np.ndarray) -> Tuple[List[np.ndarray], List[np.ndarray]]:
        """前向传播"""
        activations = [X]
        zs = []

        current = X
        for i in range(len(self.coefs_) - 1):
            z = current @ self.coefs_[i] + self.intercepts_[i]
            zs.append(z)
            current = self._activate(z)
            activations.append(current)

        # 输出层（线性）
        z = current @ self.coefs_[-1] + self.intercepts_[-1]
        zs.append(z)
        activations.append(z)

        return activations, zs

    def _backward(self, activations: List[np.ndarray], zs: List[np.ndarray],
                  y: np.ndarray) -> Tuple[List[np.ndarray], List[np.ndarray]]:
        """反向传播"""
        n = activations[0].shape[0]
        n_layers = len(self.coefs_)

        grad_w = [None] * n_layers
        grad_b = [None] * n_layers

        # 输出层误差（MSE 梯度）
        delta = (activations[-1] - y) / n

        grad_w[-1] = activations[-2].T @ delta + self.alpha * self.coefs_[-1]
        grad_b[-1] = np.mean(delta, axis=0)

        # 隐藏层
        for l in range(n_layers - 2, -1, -1):
            delta = delta @ self.coefs_[l + 1].T * self._activate_derivative(zs[l], activations[l + 1])
            grad_w[l] = activations[l].T @ delta + self.alpha * self.coefs_[l]
            grad_b[l] = np.mean(delta, axis=0)

        return grad_w, grad_b

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'MLPRegressor':
        """拟合模型"""
        X = np.asarray(X, dtype=float)
        y = np.asarray(y, dtype=float)

        if X.ndim == 1:
            X = X.reshape(-1, 1)
        if y.ndim == 1:
            y = y.reshape(-1, 1)

        if self.random_state is not None:
            np.random.seed(self.random_state)

        n, p = X.shape
        n_outputs = y.shape[1]

        # 构建层大小
        layer_sizes = [p] + list(self.hidden_layer_sizes) + [n_outputs]
        self._init_weights(layer_sizes)

        # 批量大小
        bs = min(200, n) if self.batch_size == 'auto' else min(self.batch_size, n)

        # Adam 参数
        if self.solver == 'adam':
            m_w = [np.zeros_like(w) for w in self.coefs_]
            v_w = [np.zeros_like(w) for w in self.coefs_]
            m_b = [np.zeros_like(b) for b in self.intercepts_]
            v_b = [np.zeros_like(b) for b in self.intercepts_]
            beta1, beta2, eps = 0.9, 0.999, 1e-8
            t = 0

        self.loss_curve_ = []
        prev_loss = np.inf

        for epoch in range(self.max_iter):
            indices = np.random.permutation(n)

            for start in range(0, n, bs):
                end = min(start + bs, n)
                batch_idx = indices[start:end]
                X_batch = X[batch_idx]
                y_batch = y[batch_idx]

                activations, zs = self._forward(X_batch)
                grad_w, grad_b = self._backward(activations, zs, y_batch)

                if self.solver == 'adam':
                    t += 1
                    for l in range(len(self.coefs_)):
                        m_w[l] = beta1 * m_w[l] + (1 - beta1) * grad_w[l]
                        v_w[l] = beta2 * v_w[l] + (1 - beta2) * grad_w[l] ** 2
                        m_b[l] = beta1 * m_b[l] + (1 - beta1) * grad_b[l]
                        v_b[l] = beta2 * v_b[l] + (1 - beta2) * grad_b[l] ** 2

                        m_w_hat = m_w[l] / (1 - beta1 ** t)
                        v_w_hat = v_w[l] / (1 - beta2 ** t)
                        m_b_hat = m_b[l] / (1 - beta1 ** t)
                        v_b_hat = v_b[l] / (1 - beta2 ** t)

                        self.coefs_[l] -= self.learning_rate_init * m_w_hat / (np.sqrt(v_w_hat) + eps)
                        self.intercepts_[l] -= self.learning_rate_init * m_b_hat / (np.sqrt(v_b_hat) + eps)
                else:  # sgd
                    for l in range(len(self.coefs_)):
                        self.coefs_[l] -= self.learning_rate_init * grad_w[l]
                        self.intercepts_[l] -= self.learning_rate_init * grad_b[l]

            # 计算损失
            activations, _ = self._forward(X)
            output = activations[-1]
            loss = 0.5 * np.mean((output - y) ** 2)
            loss += 0.5 * self.alpha * sum(np.sum(w ** 2) for w in self.coefs_)

            self.loss_curve_.append(loss)
            self.n_iter_ = epoch + 1

            if abs(prev_loss - loss) < self.tol:
                break
            prev_loss = loss

        self._n_outputs = n_outputs
        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        activations, _ = self._forward(X)
        output = activations[-1]

        if self._n_outputs == 1:
            return output.ravel()
        return output

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """R² 分数"""
        y = np.asarray(y, dtype=float)
        y_pred = self.predict(X)
        ss_res = np.sum((y - y_pred) ** 2)
        ss_tot = np.sum((y - np.mean(y)) ** 2)
        return 1 - ss_res / (ss_tot + 1e-10)


__all__ = [
    "RegressionResult",
    # 线性模型
    "LinearRegression",
    "Ridge",
    "Lasso",
    "ElasticNet",
    # 决策树
    "DecisionTreeRegressor",
    # 集成
    "RandomForestRegressor",
    "GradientBoostingRegressor",
    "XGBoostRegressor",
    # 近邻
    "KNeighborsRegressor",
    # SVM
    "SVR",
    "LinearSVR",
    # 神经网络
    "MLPRegressor",
]
