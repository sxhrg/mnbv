"""HaLa 统计分析 - 混合模型

提供高斯混合模型(GMM)和伯努利混合模型的纯 NumPy 实现，
支持 EM 算法拟合、模型选择（BIC/AIC）、采样等功能。
"""
import numpy as np
from typing import Optional, Tuple, List, Union


# ============================================================
# 辅助函数
# ============================================================

def _multivariate_normal_pdf(x: np.ndarray,
                             mean: np.ndarray,
                             cov: np.ndarray) -> np.ndarray:
    """计算多元正态分布的概率密度函数值。

    参数:
        x: 数据矩阵，形状 (n_samples, n_features)
        mean: 均值向量，形状 (n_features,)
        cov: 协方差矩阵，形状 (n_features, n_features)

    返回:
        每个样本的概率密度值，形状 (n_samples,)
    """
    n_features = x.shape[1]
    diff = x - mean  # (n_samples, n_features)

    # 计算协方差矩阵的行列式和逆矩阵
    det = np.linalg.det(cov)
    # 防止行列式为零或负数
    det = max(det, 1e-300)
    inv_cov = np.linalg.inv(cov)

    # 归一化常数
    norm_const = 1.0 / (np.power(2.0 * np.pi, n_features / 2.0) * np.sqrt(det))

    # 马氏距离的平方: (x - mu)^T Sigma^{-1} (x - mu)
    mahal = np.sum(diff @ inv_cov * diff, axis=1)

    return norm_const * np.exp(-0.5 * mahal)


def _log_multivariate_normal(x: np.ndarray,
                             mean: np.ndarray,
                             cov: np.ndarray) -> np.ndarray:
    """计算多元正态分布的对数概率密度。

    使用对数空间计算以提高数值稳定性，避免下溢。

    参数:
        x: 数据矩阵，形状 (n_samples, n_features)
        mean: 均值向量，形状 (n_features,)
        cov: 协方差矩阵，形状 (n_features, n_features)

    返回:
        每个样本的对数概率密度值，形状 (n_samples,)
    """
    n_features = x.shape[1]
    diff = x - mean

    # 使用 Cholesky 分解提高数值稳定性
    try:
        L = np.linalg.cholesky(cov)
    except np.linalg.LinAlgError:
        # 如果协方差矩阵不正定，添加正则化项
        cov_reg = cov + 1e-6 * np.eye(n_features)
        L = np.linalg.cholesky(cov_reg)

    # log|Sigma| = 2 * sum(log(diag(L)))
    log_det = 2.0 * np.sum(np.log(np.diag(L)))

    # 求解 L^{-1} (x - mu)^T 以计算马氏距离
    solve = np.linalg.solve(L, diff.T)  # (n_features, n_samples)
    mahal = np.sum(solve ** 2, axis=0)  # (n_samples,)

    # 对数概率密度
    log_prob = -0.5 * (n_features * np.log(2.0 * np.pi) + log_det + mahal)
    return log_prob


def kmeans_init(X: np.ndarray, n_components: int,
                random_state: Optional[int] = None) -> np.ndarray:
    """使用简化 K-means 算法初始化聚类中心。

    执行少量迭代的 K-means 以获得较好的初始均值估计。

    参数:
        X: 数据矩阵，形状 (n_samples, n_features)
        n_components: 聚类数量
        random_state: 随机种子

    返回:
        初始化的聚类中心，形状 (n_components, n_features)
    """
    rng = np.random.RandomState(random_state)
    n_samples, n_features = X.shape

    # 使用 K-means++ 初始化策略选择初始中心
    centers = np.empty((n_components, n_features))
    # 随机选择第一个中心
    idx = rng.randint(0, n_samples)
    centers[0] = X[idx]

    for k in range(1, n_components):
        # 计算每个点到最近中心的距离
        dists = np.min(
            np.array([np.sum((X - centers[j]) ** 2, axis=1) for j in range(k)]),
            axis=0
        )
        # 按距离的概率选择下一个中心
        probs = dists / (dists.sum() + 1e-300)
        cumprobs = np.cumsum(probs)
        r = rng.rand()
        idx = np.searchsorted(cumprobs, r)
        idx = min(idx, n_samples - 1)
        centers[k] = X[idx]

    # 执行少量 K-means 迭代来优化中心位置
    for _ in range(10):
        # 分配步骤
        dists = np.array([np.sum((X - c) ** 2, axis=1) for c in centers])  # (k, n)
        labels = np.argmin(dists, axis=0)

        # 更新步骤
        new_centers = np.empty_like(centers)
        for k in range(n_components):
            mask = labels == k
            if np.any(mask):
                new_centers[k] = X[mask].mean(axis=0)
            else:
                # 如果某个簇为空，随机重新初始化
                new_centers[k] = X[rng.randint(0, n_samples)]
        centers = new_centers

    return centers


# ============================================================
# 高斯混合模型
# ============================================================

class GaussianMixture:
    """高斯混合模型 (Gaussian Mixture Model)。

    使用期望最大化 (EM) 算法拟合数据，支持全协方差矩阵。

    参数:
        n_components: 高斯成分的数量，默认 3
        max_iter: EM 算法最大迭代次数，默认 100
        tol: 收敛阈值（对数似然变化量），默认 1e-4
        random_state: 随机种子，用于可重复性

    属性:
        weights_: 各成分的混合权重，形状 (n_components,)
        means_: 各成分的均值，形状 (n_components, n_features)
        covariances_: 各成分的协方差矩阵，形状 (n_components, n_features, n_features)
        converged_: 是否收敛
        n_iter_: 实际迭代次数

    示例:
        >>> gmm = GaussianMixture(n_components=2)
        >>> gmm.fit(X)
        >>> labels = gmm.predict(X)
    """

    def __init__(self, n_components: int = 3, max_iter: int = 100,
                 tol: float = 1e-4, random_state: Optional[int] = None):
        self.n_components = n_components
        self.max_iter = max_iter
        self.tol = tol
        self.random_state = random_state

        # 拟合后的模型参数
        self.weights_: Optional[np.ndarray] = None
        self.means_: Optional[np.ndarray] = None
        self.covariances_: Optional[np.ndarray] = None
        self.converged_: bool = False
        self.n_iter_: int = 0

    @property
    def weights(self) -> Optional[np.ndarray]:
        return self.weights_

    @property
    def means(self) -> Optional[np.ndarray]:
        return self.means_

    @property
    def covariances(self) -> Optional[np.ndarray]:
        return self.covariances_

    def fit(self, X: np.ndarray) -> 'GaussianMixture':
        """使用 EM 算法拟合高斯混合模型。

        参数:
            X: 训练数据，形状 (n_samples, n_features)

        返回:
            self
        """
        X = np.asarray(X, dtype=float)
        n_samples, n_features = X.shape

        # 使用 K-means 初始化均值
        self.means_ = kmeans_init(X, self.n_components, self.random_state)

        # 初始化协方差矩阵为单位矩阵
        self.covariances_ = np.array(
            [np.eye(n_features) for _ in range(self.n_components)]
        )

        # 初始化混合权重为均匀分布
        self.weights_ = np.ones(self.n_components) / self.n_components

        # EM 迭代
        prev_log_likelihood = -np.inf
        self.converged_ = False

        for iteration in range(self.max_iter):
            # E 步：计算后验概率（责任度）
            responsibilities = self._e_step(X)

            # M 步：更新参数
            self._m_step(X, responsibilities)

            # 计算对数似然以检查收敛
            log_likelihood = self.score(X)

            # 检查收敛条件
            if abs(log_likelihood - prev_log_likelihood) < self.tol:
                self.converged_ = True
                self.n_iter_ = iteration + 1
                break

            prev_log_likelihood = log_likelihood

        if not self.converged_:
            self.n_iter_ = self.max_iter

        return self

    def _e_step(self, X: np.ndarray) -> np.ndarray:
        """E 步：计算每个样本属于每个成分的后验概率（责任度）。

        使用贝叶斯定理：
            r_{nk} = pi_k * N(x_n | mu_k, Sigma_k) / sum_j(pi_j * N(x_n | mu_j, Sigma_j))

        参数:
            X: 数据矩阵，形状 (n_samples, n_features)

        返回:
            responsibilities: 后验概率矩阵，形状 (n_samples, n_components)
        """
        n_samples = X.shape[0]
        # 在对数空间计算以提高数值稳定性
        log_resp = np.empty((n_samples, self.n_components))

        for k in range(self.n_components):
            log_resp[:, k] = (np.log(self.weights_[k] + 1e-300)
                              + _log_multivariate_normal(X, self.means_[k],
                                                         self.covariances_[k]))

        # Log-sum-exp 技巧避免数值溢出
        log_resp_max = np.max(log_resp, axis=1, keepdims=True)
        log_resp_shifted = log_resp - log_resp_max
        resp = np.exp(log_resp_shifted)
        resp_sum = resp.sum(axis=1, keepdims=True)
        resp /= (resp_sum + 1e-300)

        return resp

    def _m_step(self, X: np.ndarray, responsibilities: np.ndarray) -> None:
        """M 步：根据后验概率更新模型参数。

        更新混合权重、均值和协方差矩阵。

        参数:
            X: 数据矩阵，形状 (n_samples, n_features)
            responsibilities: 后验概率矩阵，形状 (n_samples, n_components)
        """
        n_samples, n_features = X.shape

        # 每个成分的有效样本数
        Nk = responsibilities.sum(axis=0)  # (n_components,)

        # 更新混合权重
        self.weights_ = Nk / n_samples

        # 更新均值
        self.means_ = (responsibilities.T @ X) / (Nk[:, np.newaxis] + 1e-300)

        # 更新协方差矩阵
        for k in range(self.n_components):
            diff = X - self.means_[k]  # (n_samples, n_features)
            weighted_diff = diff * responsibilities[:, k:k + 1]  # 加权
            self.covariances_[k] = (weighted_diff.T @ diff) / (Nk[k] + 1e-300)
            # 添加正则化项防止奇异
            self.covariances_[k] += 1e-6 * np.eye(n_features)

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测每个样本的聚类标签。

        返回后验概率最大的成分索引。

        参数:
            X: 数据矩阵，形状 (n_samples, n_features)

        返回:
            labels: 聚类标签，形状 (n_samples,)
        """
        X = np.asarray(X, dtype=float)
        responsibilities = self._e_step(X)
        return np.argmax(responsibilities, axis=1)

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测每个样本属于各成分的后验概率。

        参数:
            X: 数据矩阵，形状 (n_samples, n_features)

        返回:
            probabilities: 后验概率矩阵，形状 (n_samples, n_components)
        """
        X = np.asarray(X, dtype=float)
        return self._e_step(X)

    def score(self, X: np.ndarray) -> float:
        """计算数据的平均对数似然。

        参数:
            X: 数据矩阵，形状 (n_samples, n_features)

        返回:
            平均对数似然值
        """
        X = np.asarray(X, dtype=float)
        n_samples = X.shape[0]
        log_likelihood = np.zeros(n_samples)

        # 对每个成分计算加权对数概率
        log_probs = np.empty((n_samples, self.n_components))
        for k in range(self.n_components):
            log_probs[:, k] = (np.log(self.weights_[k] + 1e-300)
                               + _log_multivariate_normal(X, self.means_[k],
                                                          self.covariances_[k]))

        # Log-sum-exp
        max_log_probs = np.max(log_probs, axis=1)
        log_likelihood = max_log_probs + np.log(
            np.sum(np.exp(log_probs - max_log_probs[:, np.newaxis]), axis=1)
        )

        return np.mean(log_likelihood)

    def sample(
        self, n_samples: int = 1, return_components: bool = False
    ) -> Union[np.ndarray, Tuple[np.ndarray, np.ndarray]]:
        """从拟合的混合模型中采样。

        参数:
            n_samples: 采样数量

        返回:
            X: 采样数据，形状 (n_samples, n_features)
            components: 每个样本来自的成分索引，形状 (n_samples,)
        """
        rng = np.random.RandomState(self.random_state)
        n_features = self.means_.shape[1]

        # 根据混合权重选择成分
        components = rng.choice(self.n_components, size=n_samples, p=self.weights_)

        # 从对应的高斯分布中采样
        X = np.empty((n_samples, n_features))
        for i in range(n_samples):
            k = components[i]
            X[i] = rng.multivariate_normal(self.means_[k], self.covariances_[k])

        if return_components:
            return X, components
        return X

    def bic(self, X: np.ndarray) -> float:
        """计算贝叶斯信息准则 (BIC)。

        BIC = -2 * log_likelihood + n_params * log(n_samples)
        BIC 值越小表示模型越好。

        参数:
            X: 数据矩阵，形状 (n_samples, n_features)

        返回:
            BIC 值
        """
        X = np.asarray(X, dtype=float)
        n_samples, n_features = X.shape
        # 计算自由参数数量
        # 权重: n_components - 1
        # 均值: n_components * n_features
        # 协方差: n_components * n_features * (n_features + 1) / 2
        n_params = (self.n_components - 1
                    + self.n_components * n_features
                    + self.n_components * n_features * (n_features + 1) // 2)

        log_likelihood = self.score(X) * n_samples
        return -2.0 * log_likelihood + n_params * np.log(n_samples)

    def aic(self, X: np.ndarray) -> float:
        """计算赤池信息准则 (AIC)。

        AIC = -2 * log_likelihood + 2 * n_params
        AIC 值越小表示模型越好。

        参数:
            X: 数据矩阵，形状 (n_samples, n_features)

        返回:
            AIC 值
        """
        X = np.asarray(X, dtype=float)
        n_samples, n_features = X.shape
        n_params = (self.n_components - 1
                    + self.n_components * n_features
                    + self.n_components * n_features * (n_features + 1) // 2)

        log_likelihood = self.score(X) * n_samples
        return -2.0 * log_likelihood + 2.0 * n_params


# ============================================================
# 伯努利混合模型
# ============================================================

class BernoulliMixture:
    """伯努利混合模型 (Bernoulli Mixture Model)。

    适用于二值数据的混合模型，使用 EM 算法拟合。

    参数:
        n_components: 混合成分数量，默认 3
        max_iter: 最大迭代次数，默认 100
        tol: 收敛阈值，默认 1e-4

    属性:
        weights_: 混合权重
        probs_: 各成分的伯努利参数，形状 (n_components, n_features)
        converged_: 是否收敛
        n_iter_: 实际迭代次数

    示例:
        >>> bmm = BernoulliMixture(n_components=2)
        >>> bmm.fit(X_binary)
        >>> labels = bmm.predict(X_binary)
    """

    def __init__(self, n_components: int = 3, max_iter: int = 100,
                 tol: float = 1e-4, random_state: Optional[int] = None):
        self.n_components = n_components
        self.max_iter = max_iter
        self.tol = tol
        self.random_state = random_state

        self.weights_: Optional[np.ndarray] = None
        self.probs_: Optional[np.ndarray] = None
        self.converged_: bool = False
        self.n_iter_: int = 0

    @property
    def weights(self) -> Optional[np.ndarray]:
        return self.weights_

    @property
    def probs(self) -> Optional[np.ndarray]:
        return self.probs_

    def fit(self, X: np.ndarray) -> 'BernoulliMixture':
        """使用 EM 算法拟合伯努利混合模型。

        参数:
            X: 二值数据矩阵，形状 (n_samples, n_features)，值为 0 或 1

        返回:
            self
        """
        X = np.asarray(X, dtype=float)
        rng = np.random.RandomState(self.random_state)
        n_samples, n_features = X.shape

        # 随机初始化参数
        self.weights_ = np.ones(self.n_components) / self.n_components
        # 伯努利参数初始化为 (0.25, 0.75) 之间的随机值
        self.probs_ = rng.uniform(0.25, 0.75, size=(self.n_components, n_features))

        prev_log_likelihood = -np.inf
        self.converged_ = False

        for iteration in range(self.max_iter):
            # E 步：计算后验概率
            log_resp = np.zeros((n_samples, self.n_components))
            for k in range(self.n_components):
                # 伯努利对数似然: sum(x*log(p) + (1-x)*log(1-p))
                p = np.clip(self.probs_[k], 1e-10, 1.0 - 1e-10)
                log_bernoulli = (X * np.log(p) + (1.0 - X) * np.log(1.0 - p))
                log_resp[:, k] = np.log(self.weights_[k] + 1e-300) + log_bernoulli.sum(axis=1)

            # Log-sum-exp 归一化
            log_resp_max = np.max(log_resp, axis=1, keepdims=True)
            resp = np.exp(log_resp - log_resp_max)
            resp_sum = resp.sum(axis=1, keepdims=True)
            resp /= (resp_sum + 1e-300)

            # 计算对数似然
            log_likelihood = np.mean(
                log_resp_max.ravel() + np.log(resp_sum.ravel() + 1e-300)
            )

            # M 步：更新参数
            Nk = resp.sum(axis=0)
            self.weights_ = Nk / n_samples
            self.probs_ = (resp.T @ X) / (Nk[:, np.newaxis] + 1e-300)
            # 裁剪概率值防止数值问题
            self.probs_ = np.clip(self.probs_, 1e-10, 1.0 - 1e-10)

            # 检查收敛
            if abs(log_likelihood - prev_log_likelihood) < self.tol:
                self.converged_ = True
                self.n_iter_ = iteration + 1
                break

            prev_log_likelihood = log_likelihood

        if not self.converged_:
            self.n_iter_ = self.max_iter

        return self

    def predict(self, X: np.ndarray) -> np.ndarray:
        """预测每个样本的聚类标签。

        参数:
            X: 二值数据矩阵，形状 (n_samples, n_features)

        返回:
            labels: 聚类标签，形状 (n_samples,)
        """
        X = np.asarray(X, dtype=float)
        n_samples = X.shape[0]
        log_resp = np.zeros((n_samples, self.n_components))

        for k in range(self.n_components):
            p = np.clip(self.probs_[k], 1e-10, 1.0 - 1e-10)
            log_bernoulli = (X * np.log(p) + (1.0 - X) * np.log(1.0 - p))
            log_resp[:, k] = np.log(self.weights_[k] + 1e-300) + log_bernoulli.sum(axis=1)

        return np.argmax(log_resp, axis=1)

    def predict_proba(self, X: np.ndarray) -> np.ndarray:
        """预测后验概率。

        参数:
            X: 二值数据矩阵，形状 (n_samples, n_features)

        返回:
            后验概率矩阵，形状 (n_samples, n_components)
        """
        X = np.asarray(X, dtype=float)
        n_samples = X.shape[0]
        log_resp = np.zeros((n_samples, self.n_components))

        for k in range(self.n_components):
            p = np.clip(self.probs_[k], 1e-10, 1.0 - 1e-10)
            log_bernoulli = (X * np.log(p) + (1.0 - X) * np.log(1.0 - p))
            log_resp[:, k] = np.log(self.weights_[k] + 1e-300) + log_bernoulli.sum(axis=1)

        # 归一化
        log_resp_max = np.max(log_resp, axis=1, keepdims=True)
        resp = np.exp(log_resp - log_resp_max)
        resp /= (resp.sum(axis=1, keepdims=True) + 1e-300)
        return resp


# ============================================================
# 模型选择
# ============================================================

def select_n_components(X: np.ndarray, max_k: int = 10,
                        criterion: str = 'bic') -> Tuple[int, List[float]]:
    """自动选择最优的混合成分数量。

    通过遍历不同的成分数量，使用 BIC 或 AIC 准则选择最优模型。

    参数:
        X: 数据矩阵，形状 (n_samples, n_features)
        max_k: 最大成分数量，默认 10
        criterion: 选择准则，'bic' 或 'aic'，默认 'bic'

    返回:
        best_k: 最优成分数量
        scores: 每个 k 对应的准则值列表

    示例:
        >>> best_k, scores = select_n_components(X, max_k=8, criterion='bic')
        >>> print(f"最优成分数: {best_k}")
    """
    if criterion not in ('bic', 'aic'):
        raise ValueError(f"未知准则: {criterion}，请使用 'bic' 或 'aic'")

    scores = []
    best_score = np.inf
    best_k = 1

    for k in range(1, max_k + 1):
        gmm = GaussianMixture(n_components=k, max_iter=200)
        gmm.fit(X)

        if criterion == 'bic':
            score = gmm.bic(X)
        else:
            score = gmm.aic(X)

        scores.append(score)

        # BIC/AIC 越小越好
        if score < best_score:
            best_score = score
            best_k = k

    return best_k, scores
