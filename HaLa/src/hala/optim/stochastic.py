"""
随机优化算法。

纯 NumPy 实现的随机优化方法，包括 SPSA、随机搜索、
进化策略、交叉熵方法和模拟退火。

主要组件
--------
- SPSA : 同时扰动随机逼近
- RandomSearch : 随机搜索
- EvolutionStrategy : 进化策略（CMA-ES 简化版）
- CrossEntropyMethod : 交叉熵方法
- SimulatedAnnealing : 模拟退火（增强版）
"""

from __future__ import annotations

from typing import Callable, Dict, List, Optional, Tuple, Union

import numpy as np


def _make_rng(random_state: Optional[int]):
    """Honor NumPy's global seed when no explicit per-instance seed is provided."""
    return np.random if random_state is None else np.random.RandomState(random_state)


class _OptimizationResult(dict):
    """Dict-like result that still supports ``x, fun = optimize(...)`` unpacking."""

    def __iter__(self):
        yield self["x"]
        yield self["fun"]

# ---------------------------------------------------------------------------
# SPSA — 同时扰动随机逼近
# ---------------------------------------------------------------------------


class SPSA:
    """同时扰动随机逼近（Simultaneous Perturbation Stochastic Approximation）。

    仅需两次函数评估即可估计梯度，适用于高维噪声优化问题。

    Parameters
    ----------
    objective : callable
        目标函数 ``f(x) -> float``。
    x0 : ndarray, shape (d,)
        初始点。
    a : float, optional
        步长序列参数，默认 0.1。
    c : float, optional
        扰动序列参数，默认 0.1。
    A : float, optional
        稳定常数，默认 10.0。
    alpha : float, optional
        步长衰减指数，默认 0.602。
    gamma : float, optional
        扰动衰减指数，默认 0.101。
    max_iter : int, optional
        最大迭代次数，默认 500。
    bounds : ndarray or None, optional
        箱约束 ``[[low, high], ...]``。
    random_state : int or None, optional
        随机种子。
    """

    def __init__(
        self,
        objective: Callable,
        x0: np.ndarray,
        a: float = 0.1,
        c: float = 0.1,
        A: float = 10.0,
        alpha: float = 0.602,
        gamma: float = 0.101,
        max_iter: int = 500,
        bounds: Optional[np.ndarray] = None,
        random_state: Optional[int] = None,
    ):
        self.objective = objective
        self.x0 = np.asarray(x0, dtype=np.float64).copy()
        self.a = a
        self.c = c
        self.A = A
        self.alpha = alpha
        self.gamma = gamma
        self.max_iter = max_iter
        self.bounds = np.asarray(bounds, dtype=np.float64) if bounds is not None else None
        self.rng = _make_rng(random_state)

    def _clip(self, x: np.ndarray) -> np.ndarray:
        """箱约束投影。"""
        if self.bounds is None:
            return x
        return np.clip(x, self.bounds[:, 0], self.bounds[:, 1])

    def optimize(self, n_iter: Optional[int] = None) -> _OptimizationResult:
        """执行 SPSA 优化。

        Returns
        -------
        dict
            ``{'x': 最优解, 'fun': 最优值, 'niter': 迭代次数,
            'history': 每步目标值列表}``。
        """
        x = self.x0.copy()
        d = len(x)
        best_x = x.copy()
        best_val = self.objective(x)
        history = [best_val]

        total_iterations = self.max_iter if n_iter is None else int(n_iter)
        for k in range(1, total_iterations + 1):
            ak = self.a / (k + self.A) ** self.alpha
            ck = self.c / k ** self.gamma

            # Bernoulli ±1 扰动
            delta = self.rng.choice([-1, 1], size=d).astype(np.float64)

            x_plus = self._clip(x + ck * delta)
            x_minus = self._clip(x - ck * delta)

            y_plus = self.objective(x_plus)
            y_minus = self.objective(x_minus)

            # 梯度估计
            g_hat = (y_plus - y_minus) / (2.0 * ck * delta)

            x = self._clip(x - ak * g_hat)
            val = self.objective(x)
            history.append(val)

            if val < best_val:
                best_val = val
                best_x = x.copy()

        return _OptimizationResult({
            "x": best_x,
            "fun": float(best_val),
            "niter": total_iterations,
            "history": history,
        })


# ---------------------------------------------------------------------------
# RandomSearch — 随机搜索
# ---------------------------------------------------------------------------


class RandomSearch:
    """随机搜索优化。

    在搜索空间中均匀随机采样，返回最优点。

    Parameters
    ----------
    objective : callable
        目标函数 ``f(x) -> float``。
    bounds : ndarray, shape (d, 2)
        搜索范围。
    n_samples : int, optional
        采样点数，默认 1000。
    random_state : int or None, optional
        随机种子。
    """

    def __init__(
        self,
        objective: Callable,
        bounds: np.ndarray,
        n_samples: int = 1000,
        random_state: Optional[int] = None,
    ):
        self.objective = objective
        self.bounds = np.asarray(bounds, dtype=np.float64)
        self.n_samples = n_samples
        self.rng = _make_rng(random_state)

    def optimize(self) -> Dict[str, Union[np.ndarray, float, int]]:
        """执行随机搜索。

        Returns
        -------
        dict
            ``{'x': 最优解, 'fun': 最优值, 'n_evals': 评估次数}``。
        """
        d = self.bounds.shape[0]
        low = self.bounds[:, 0]
        high = self.bounds[:, 1]

        samples = self.rng.uniform(size=(self.n_samples, d)) * (high - low) + low
        values = np.array([self.objective(s) for s in samples])

        best_idx = np.argmin(values)
        return {
            "x": samples[best_idx],
            "fun": float(values[best_idx]),
            "n_evals": self.n_samples,
        }


# ---------------------------------------------------------------------------
# EvolutionStrategy — 进化策略（简化 CMA-ES）
# ---------------------------------------------------------------------------


class EvolutionStrategy:
    """进化策略（CMA-ES 简化版）。

    使用协方差矩阵自适应的进化策略进行黑盒优化。
    此为简化实现，保留了 CMA-ES 的核心思想：均值更新、
    步长自适应和协方差矩阵更新。

    Parameters
    ----------
    objective : callable
        目标函数 ``f(x) -> float``（最小化）。
    x0 : ndarray, shape (d,)
        初始均值。
    sigma0 : float, optional
        初始步长，默认 0.5。
    pop_size : int or None, optional
        种群大小，默认 ``4 + int(3 * log(d))``。
    max_iter : int, optional
        最大代数，默认 300。
    tol : float, optional
        收敛容差，默认 1e-10。
    bounds : ndarray or None, optional
        箱约束。
    random_state : int or None, optional
        随机种子。
    """

    def __init__(
        self,
        objective: Callable,
        x0: Optional[np.ndarray] = None,
        *,
        dim: Optional[int] = None,
        sigma: Optional[float] = None,
        sigma0: float = 0.5,
        pop_size: Optional[int] = None,
        max_iter: int = 300,
        tol: float = 1e-10,
        bounds: Optional[np.ndarray] = None,
        random_state: Optional[int] = None,
    ):
        self.objective = objective
        if x0 is None:
            if dim is None:
                raise ValueError("EvolutionStrategy requires x0 or dim.")
            self.x0 = np.zeros(int(dim), dtype=np.float64)
        else:
            self.x0 = np.atleast_1d(np.asarray(x0, dtype=np.float64))
            if dim is not None and len(self.x0) != int(dim):
                raise ValueError("dim must match the size of x0 when both are provided.")
        self.d = len(self.x0)
        self.sigma = sigma if sigma is not None else sigma0
        self.pop_size = pop_size or (4 + int(3 * np.log(self.d)))
        self.mu = self.pop_size // 2  # 选择的精英数
        self.max_iter = max_iter
        self.tol = tol
        self.bounds = np.asarray(bounds, dtype=np.float64) if bounds is not None else None
        self.rng = _make_rng(random_state)

    def _clip(self, x: np.ndarray) -> np.ndarray:
        if self.bounds is None:
            return x
        return np.clip(x, self.bounds[:, 0], self.bounds[:, 1])

    def optimize(self, n_iter: Optional[int] = None) -> _OptimizationResult:
        """执行进化策略优化。

        Returns
        -------
        dict
            ``{'x': 最优解, 'fun': 最优值, 'niter': 代数,
            'history': 每代最优值}``。
        """
        d = self.d
        mean = self.x0.copy()
        sigma = self.sigma
        C = np.eye(d)  # 协方差矩阵
        p_sigma = np.zeros(d)  # 步长演化路径
        p_c = np.zeros(d)  # 协方差演化路径

        # 权重
        weights = np.log(self.mu + 0.5) - np.log(np.arange(1, self.mu + 1))
        weights /= np.sum(weights)
        mu_eff = 1.0 / np.sum(weights ** 2)

        # 学习率
        c_sigma = (mu_eff + 2.0) / (d + mu_eff + 5.0)
        d_sigma = 1.0 + 2.0 * max(0, np.sqrt((mu_eff - 1.0) / (d + 1.0)) - 1.0) + c_sigma
        c_c = (4.0 + mu_eff / d) / (d + 4.0 + 2.0 * mu_eff / d)
        c1 = 2.0 / ((d + 1.3) ** 2 + mu_eff)
        c_mu = min(1.0 - c1, 2.0 * (mu_eff - 2.0 + 1.0 / mu_eff) / ((d + 2.0) ** 2 + mu_eff))

        chi_n = np.sqrt(d) * (1.0 - 1.0 / (4.0 * d) + 1.0 / (21.0 * d ** 2))

        best_x = mean.copy()
        best_val = self.objective(mean)
        history = [best_val]

        total_iterations = self.max_iter if n_iter is None else int(n_iter)
        for gen in range(total_iterations):
            # 采样
            try:
                L = np.linalg.cholesky(C)
            except np.linalg.LinAlgError:
                C = np.eye(d)
                L = np.eye(d)

            z_samples = self.rng.randn(self.pop_size, d)
            y_samples = z_samples @ L.T
            x_samples = mean + sigma * y_samples

            if self.bounds is not None:
                x_samples = np.array([self._clip(x) for x in x_samples])

            # 评估
            fitnesses = np.array([self.objective(x) for x in x_samples])
            order = np.argsort(fitnesses)

            # 更新最优
            if fitnesses[order[0]] < best_val:
                best_val = float(fitnesses[order[0]])
                best_x = x_samples[order[0]].copy()
            history.append(best_val)

            # 选择精英
            selected = order[: self.mu]
            y_sel = y_samples[selected]

            # 更新均值
            y_w = weights @ y_sel
            mean_new = mean + sigma * y_w

            if self.bounds is not None:
                mean_new = self._clip(mean_new)

            # 更新演化路径
            C_inv_sqrt = np.linalg.inv(L).T  # C^{-1/2} 近似
            p_sigma = (1 - c_sigma) * p_sigma + np.sqrt(
                c_sigma * (2 - c_sigma) * mu_eff
            ) * (C_inv_sqrt @ y_w)

            h_sigma = (
                1.0
                if np.linalg.norm(p_sigma)
                / np.sqrt(1 - (1 - c_sigma) ** (2 * (gen + 1)))
                < (1.4 + 2.0 / (d + 1)) * chi_n
                else 0.0
            )

            p_c = (1 - c_c) * p_c + h_sigma * np.sqrt(
                c_c * (2 - c_c) * mu_eff
            ) * y_w

            # 更新协方差矩阵
            rank_one = np.outer(p_c, p_c)
            rank_mu = sum(
                weights[i] * np.outer(y_sel[i], y_sel[i]) for i in range(self.mu)
            )
            C = (
                (1 - c1 - c_mu) * C
                + c1 * (rank_one + (1 - h_sigma) * c_c * (2 - c_c) * C)
                + c_mu * rank_mu
            )

            # 对称化
            C = 0.5 * (C + C.T)

            # 更新步长
            sigma *= np.exp(
                (c_sigma / d_sigma) * (np.linalg.norm(p_sigma) / chi_n - 1.0)
            )

            mean = mean_new

            # 收敛检查
            if sigma * np.max(np.sqrt(np.diag(C))) < self.tol:
                break

        return _OptimizationResult({
            "x": best_x,
            "fun": float(best_val),
            "niter": gen + 1,
            "history": history,
        })


# ---------------------------------------------------------------------------
# CrossEntropyMethod — 交叉熵方法
# ---------------------------------------------------------------------------


class CrossEntropyMethod:
    """交叉熵方法（Cross-Entropy Method）。

    通过迭代更新采样分布的参数（均值和方差），
    使采样分布逐步集中到最优区域。

    Parameters
    ----------
    objective : callable
        目标函数 ``f(x) -> float``（最小化）。
    bounds : ndarray, shape (d, 2)
        搜索范围。
    pop_size : int, optional
        每代采样数，默认 100。
    elite_frac : float, optional
        精英比例，默认 0.2。
    max_iter : int, optional
        最大代数，默认 100。
    tol : float, optional
        收敛容差（标准差阈值），默认 1e-8。
    smoothing : float, optional
        参数平滑系数（0~1），默认 0.0（无平滑）。
    random_state : int or None, optional
        随机种子。
    """

    def __init__(
        self,
        objective: Callable,
        bounds: Optional[np.ndarray] = None,
        *,
        dim: Optional[int] = None,
        pop_size: int = 100,
        elite_frac: float = 0.2,
        max_iter: int = 100,
        tol: float = 1e-8,
        smoothing: float = 0.0,
        random_state: Optional[int] = None,
    ):
        self.objective = objective
        if bounds is None:
            if dim is None:
                raise ValueError("CrossEntropyMethod requires bounds or dim.")
            bounds = np.tile(np.array([[-1.0, 1.0]], dtype=np.float64), (int(dim), 1))
        self.bounds = np.asarray(bounds, dtype=np.float64)
        if dim is not None and self.bounds.shape[0] != int(dim):
            raise ValueError("dim must match the number of bound rows when both are provided.")
        self.pop_size = pop_size
        self.n_elite = max(1, int(pop_size * elite_frac))
        self.max_iter = max_iter
        self.tol = tol
        self.smoothing = smoothing
        self.rng = _make_rng(random_state)

    def optimize(self, n_iter: Optional[int] = None) -> _OptimizationResult:
        """执行交叉熵方法优化。

        Returns
        -------
        dict
            ``{'x': 最优解, 'fun': 最优值, 'niter': 代数,
            'history': 每代最优值}``。
        """
        d = self.bounds.shape[0]
        low = self.bounds[:, 0]
        high = self.bounds[:, 1]

        mean = 0.5 * (low + high)
        std = 0.25 * (high - low)

        best_x = mean.copy()
        best_val = self.objective(mean)
        history = [best_val]

        total_iterations = self.max_iter if n_iter is None else int(n_iter)
        for gen in range(total_iterations):
            # 采样
            samples = self.rng.randn(self.pop_size, d) * std + mean
            samples = np.clip(samples, low, high)

            # 评估
            values = np.array([self.objective(s) for s in samples])

            # 选择精英
            elite_idx = np.argsort(values)[: self.n_elite]
            elite = samples[elite_idx]

            if values[elite_idx[0]] < best_val:
                best_val = float(values[elite_idx[0]])
                best_x = elite[0].copy()
            history.append(best_val)

            # 更新分布参数
            new_mean = np.mean(elite, axis=0)
            new_std = np.std(elite, axis=0) + 1e-12

            if self.smoothing > 0:
                mean = self.smoothing * mean + (1 - self.smoothing) * new_mean
                std = self.smoothing * std + (1 - self.smoothing) * new_std
            else:
                mean = new_mean
                std = new_std

            # 收敛检查
            if np.max(std) < self.tol:
                break

        return _OptimizationResult({
            "x": best_x,
            "fun": float(best_val),
            "niter": gen + 1,
            "history": history,
        })


# ---------------------------------------------------------------------------
# SimulatedAnnealing — 模拟退火（增强版）
# ---------------------------------------------------------------------------


class SimulatedAnnealing:
    """模拟退火优化（增强版）。

    支持多种冷却策略、自适应邻域和重启机制。

    Parameters
    ----------
    objective : callable
        目标函数 ``f(x) -> float``（最小化）。
    x0 : ndarray, shape (d,)
        初始点。
    bounds : ndarray or None, optional
        箱约束。
    T0 : float, optional
        初始温度，默认 1.0。
    T_min : float, optional
        最低温度，默认 1e-8。
    cooling : str, optional
        冷却策略：``'exponential'``、``'linear'``、``'logarithmic'``、
        ``'adaptive'``。默认 ``'exponential'``。
    cooling_rate : float, optional
        冷却速率（指数冷却），默认 0.95。
    max_iter : int, optional
        最大迭代次数，默认 10000。
    step_size : float, optional
        邻域步长，默认 0.1。
    adaptive_step : bool, optional
        是否自适应调整步长，默认 ``True``。
    n_restarts : int, optional
        重启次数，默认 0（不重启）。
    random_state : int or None, optional
        随机种子。
    """

    def __init__(
        self,
        objective: Callable,
        x0: np.ndarray,
        bounds: Optional[np.ndarray] = None,
        T0: float = 1.0,
        T_min: float = 1e-8,
        cooling: str = "exponential",
        cooling_rate: float = 0.95,
        max_iter: int = 10000,
        step_size: float = 0.1,
        adaptive_step: bool = True,
        n_restarts: int = 0,
        random_state: Optional[int] = None,
    ):
        self.objective = objective
        self.x0 = np.asarray(x0, dtype=np.float64)
        self.bounds = np.asarray(bounds, dtype=np.float64) if bounds is not None else None
        self.T0 = T0
        self.T_min = T_min
        self.cooling = cooling.lower()
        self.cooling_rate = cooling_rate
        self.max_iter = max_iter
        self.step_size = step_size
        self.adaptive_step = adaptive_step
        self.n_restarts = n_restarts
        self.rng = np.random.RandomState(random_state)

    def _clip(self, x: np.ndarray) -> np.ndarray:
        if self.bounds is None:
            return x
        return np.clip(x, self.bounds[:, 0], self.bounds[:, 1])

    def _cool(self, T: float, k: int) -> float:
        """计算新温度。

        Parameters
        ----------
        T : float
            当前温度。
        k : int
            当前迭代步。

        Returns
        -------
        float
            新温度。
        """
        if self.cooling == "exponential":
            return T * self.cooling_rate
        elif self.cooling == "linear":
            return self.T0 * (1.0 - k / self.max_iter)
        elif self.cooling == "logarithmic":
            return self.T0 / (1.0 + np.log(1.0 + k))
        elif self.cooling == "adaptive":
            return T * self.cooling_rate
        else:
            return T * self.cooling_rate

    def _single_run(self, x_start: np.ndarray) -> Tuple[np.ndarray, float, List[float]]:
        """单次退火过程。

        Parameters
        ----------
        x_start : ndarray
            起始点。

        Returns
        -------
        best_x : ndarray
        best_val : float
        history : list of float
        """
        x = x_start.copy()
        val = self.objective(x)
        best_x = x.copy()
        best_val = val
        T = self.T0
        step = self.step_size
        history = [val]

        accept_count = 0
        window = 100  # 自适应窗口

        for k in range(1, self.max_iter + 1):
            # 生成邻域解
            perturbation = self.rng.randn(len(x)) * step
            x_new = self._clip(x + perturbation)
            val_new = self.objective(x_new)

            delta = val_new - val

            # Metropolis 准则
            if delta < 0 or self.rng.rand() < np.exp(-delta / max(T, 1e-30)):
                x = x_new
                val = val_new
                accept_count += 1

                if val < best_val:
                    best_val = val
                    best_x = x.copy()

            history.append(best_val)

            # 自适应步长
            if self.adaptive_step and k % window == 0:
                accept_rate = accept_count / window
                if accept_rate > 0.5:
                    step *= 1.1
                elif accept_rate < 0.2:
                    step *= 0.9
                accept_count = 0

            # 冷却
            T = self._cool(T, k)
            if T < self.T_min:
                break

        return best_x, best_val, history

    def optimize(self) -> Dict[str, Union[np.ndarray, float, int, List[float]]]:
        """执行模拟退火优化。

        Returns
        -------
        dict
            ``{'x': 最优解, 'fun': 最优值, 'niter': 总迭代次数,
            'history': 最优值历史}``。
        """
        best_x, best_val, history = self._single_run(self.x0)
        total_iter = len(history) - 1

        for _ in range(self.n_restarts):
            # 从当前最优附近重启
            x_restart = self._clip(
                best_x + self.rng.randn(len(best_x)) * self.step_size * 2
            )
            rx, rv, rh = self._single_run(x_restart)
            total_iter += len(rh) - 1
            history.extend(rh[1:])
            if rv < best_val:
                best_val = rv
                best_x = rx

        return {
            "x": best_x,
            "fun": float(best_val),
            "niter": total_iter,
            "history": history,
        }
