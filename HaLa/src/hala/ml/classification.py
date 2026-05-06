"""
HaLa 机器学习 - 分类算法

提供各种分类算法的纯 numpy 实现。
本模块作为便捷入口，汇总所有分类相关算法。

包含：
- 逻辑回归 (LogisticRegression)
- 线性 SVC (LinearSVC)
- 核 SVC (SVC)
- 决策树分类器 (DecisionTreeClassifier)
- 随机森林分类器 (RandomForestClassifier)
- 梯度提升分类器 (GradientBoostingClassifier)
- K 近邻分类器 (KNeighborsClassifier)
- 高斯朴素贝叶斯 (GaussianNB)
- 多项式朴素贝叶斯 (MultinomialNB)
- 伯努利朴素贝叶斯 (BernoulliNB)
- 多层感知机分类器 (MLPClassifier)
- 感知机 (Perceptron)
- 线性判别分析 (LinearDiscriminantAnalysis)

所有实现均使用纯 numpy，无外部依赖。
"""

import numpy as np
from typing import Union, Optional, Tuple, List, Dict

# 从 supervised 模块导入基础分类器
from hala.ml.supervised import (
    ClassificationResult,
    LogisticRegression,
    LinearSVC,
    SVC,
    DecisionTreeClassifier,
    KNeighborsClassifier,
    GaussianNB,
    MultinomialNB,
    BernoulliNB,
    Perceptron,
    LinearDiscriminantAnalysis,
)

# 从 ensemble 模块导入集成分类器
from hala.ml.ensemble import (
    RandomForestClassifier,
    GradientBoostingClassifier,
    XGBoostClassifier,
)


class MLPClassifier:
    """
    多层感知机分类器

    使用反向传播训练的前馈神经网络。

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
        >>> model = MLPClassifier(hidden_layer_sizes=(64, 32))
        >>> model.fit(X_train, y_train)
        >>> y_pred = model.predict(X_test)
        >>> accuracy = model.score(X_test, y_test)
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
        self.classes_ = None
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

    def _softmax(self, z: np.ndarray) -> np.ndarray:
        """Softmax 函数"""
        exp_z = np.exp(z - np.max(z, axis=1, keepdims=True))
        return exp_z / np.sum(exp_z, axis=1, keepdims=True)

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

        # 输出层
        z = current @ self.coefs_[-1] + self.intercepts_[-1]
        zs.append(z)

        if len(self.classes_) == 2:
            output = 1.0 / (1.0 + np.exp(-np.clip(z, -500, 500)))
        else:
            output = self._softmax(z)

        activations.append(output)

        return activations, zs

    def _backward(self, activations: List[np.ndarray], zs: List[np.ndarray],
                  y_onehot: np.ndarray) -> Tuple[List[np.ndarray], List[np.ndarray]]:
        """反向传播"""
        n = activations[0].shape[0]
        n_layers = len(self.coefs_)

        grad_w = [None] * n_layers
        grad_b = [None] * n_layers

        # 输出层误差
        delta = activations[-1] - y_onehot

        grad_w[-1] = activations[-2].T @ delta / n + self.alpha * self.coefs_[-1]
        grad_b[-1] = np.mean(delta, axis=0)

        # 隐藏层
        for l in range(n_layers - 2, -1, -1):
            delta = delta @ self.coefs_[l + 1].T * self._activate_derivative(zs[l], activations[l + 1])
            grad_w[l] = activations[l].T @ delta / n + self.alpha * self.coefs_[l]
            grad_b[l] = np.mean(delta, axis=0)

        return grad_w, grad_b

    def fit(self, X: np.ndarray, y: np.ndarray) -> 'MLPClassifier':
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

        # 构建层大小
        output_size = 1 if n_classes == 2 else n_classes
        layer_sizes = [p] + list(self.hidden_layer_sizes) + [output_size]

        self._init_weights(layer_sizes)

        # One-hot 编码
        if n_classes == 2:
            y_onehot = (y == self.classes_[1]).astype(float).reshape(-1, 1)
        else:
            y_onehot = np.zeros((n, n_classes))
            for i, c in enumerate(self.classes_):
                y_onehot[y == c, i] = 1.0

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
                y_batch = y_onehot[batch_idx]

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

            if n_classes == 2:
                output_clipped = np.clip(output, 1e-10, 1 - 1e-10)
                loss = -np.mean(y_onehot * np.log(output_clipped) +
                               (1 - y_onehot) * np.log(1 - output_clipped))
            else:
                output_clipped = np.clip(output, 1e-10, 1.0)
                loss = -np.mean(np.sum(y_onehot * np.log(output_clipped), axis=1))

            # L2 正则化
            loss += 0.5 * self.alpha * sum(np.sum(w ** 2) for w in self.coefs_)

            self.loss_curve_.append(loss)
            self.n_iter_ = epoch + 1

            if abs(prev_loss - loss) < self.tol:
                break
            prev_loss = loss

        return self

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测概率"""
        X = np.asarray(X, dtype=float)
        if X.ndim == 1:
            X = X.reshape(1, -1)

        activations, _ = self._forward(X)
        output = activations[-1]

        if len(self.classes_) == 2:
            return np.column_stack([1 - output, output])
        return output

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测类别"""
        proba = self.predict_proba(X)
        return self.classes_[np.argmax(proba, axis=1)]

    def score(self, X: np.ndarray, y: np.ndarray) -> float:
        """准确率"""
        return np.mean(self.predict(X) == y)


__all__ = [
    "ClassificationResult",
    # 线性模型
    "LogisticRegression",
    "LinearSVC",
    "SVC",
    "Perceptron",
    # 决策树
    "DecisionTreeClassifier",
    # 集成
    "RandomForestClassifier",
    "GradientBoostingClassifier",
    "XGBoostClassifier",
    # 近邻
    "KNeighborsClassifier",
    # 朴素贝叶斯
    "GaussianNB",
    "MultinomialNB",
    "BernoulliNB",
    # 神经网络
    "MLPClassifier",
    # 判别分析
    "LinearDiscriminantAnalysis",
]
