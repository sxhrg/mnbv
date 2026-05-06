"""Optimization utilities for ``hala.dl``."""

from __future__ import annotations

from abc import ABC, abstractmethod
from typing import Dict, List, Optional

import numpy as np


class Optimizer(ABC):
    """Base optimizer supporting both layer dicts and parameter lists."""

    def __init__(self, params=None, learning_rate: float = 0.001, lr: Optional[float] = None):
        self.learning_rate = learning_rate if lr is None else lr
        self._parameters = list(params) if params is not None else []
        self._iterations = 0

    @abstractmethod
    def update(self, params: Dict[str, np.ndarray], grads: Dict[str, np.ndarray]) -> None:
        """Update a layer-style parameter dictionary in place."""

    def step(self, layers: Optional[List] = None) -> None:
        self._iterations += 1
        if layers is None:
            for param in self._parameters:
                grad = getattr(param, "grad", None)
                if grad is None:
                    continue
                self._update_parameter(param, np.asarray(grad))
            return

        for layer in layers:
            if layer.trainable and layer.params:
                self.update(layer.params, layer.grads)

    def _update_parameter(self, param, grad: np.ndarray) -> None:
        param.data -= self.learning_rate * grad


class SGD(Optimizer):
    """Stochastic gradient descent."""

    def __init__(self, params=None, learning_rate: float = 0.01, lr: Optional[float] = None):
        super().__init__(params=params, learning_rate=learning_rate, lr=lr)

    def update(self, params: Dict[str, np.ndarray], grads: Dict[str, np.ndarray]) -> None:
        for key in params:
            if key in grads:
                params[key] -= self.learning_rate * grads[key]


class Momentum(Optimizer):
    """SGD with momentum."""

    def __init__(
        self,
        params=None,
        learning_rate: float = 0.01,
        momentum: float = 0.9,
        lr: Optional[float] = None,
    ):
        super().__init__(params=params, learning_rate=learning_rate, lr=lr)
        self.momentum = momentum
        self._velocities = {}

    def update(self, params: Dict[str, np.ndarray], grads: Dict[str, np.ndarray]) -> None:
        param_id = id(params)
        if param_id not in self._velocities:
            self._velocities[param_id] = {}

        for key in params:
            if key not in grads:
                continue
            if key not in self._velocities[param_id]:
                self._velocities[param_id][key] = np.zeros_like(params[key])

            velocity = self._velocities[param_id][key]
            velocity = self.momentum * velocity - self.learning_rate * grads[key]
            self._velocities[param_id][key] = velocity
            params[key] += velocity


class Adam(Optimizer):
    """Adam optimizer."""

    def __init__(
        self,
        params=None,
        learning_rate: float = 0.001,
        beta1: float = 0.9,
        beta2: float = 0.999,
        epsilon: float = 1e-8,
        lr: Optional[float] = None,
    ):
        super().__init__(params=params, learning_rate=learning_rate, lr=lr)
        self.beta1 = beta1
        self.beta2 = beta2
        self.epsilon = epsilon
        self._m = {}
        self._v = {}

    def _update_parameter(self, param, grad: np.ndarray) -> None:
        param_id = id(param)
        if param_id not in self._m:
            self._m[param_id] = np.zeros_like(param.data)
            self._v[param_id] = np.zeros_like(param.data)

        m = self._m[param_id]
        v = self._v[param_id]
        m = self.beta1 * m + (1 - self.beta1) * grad
        v = self.beta2 * v + (1 - self.beta2) * (grad ** 2)
        self._m[param_id] = m
        self._v[param_id] = v

        m_hat = m / (1 - self.beta1 ** self._iterations)
        v_hat = v / (1 - self.beta2 ** self._iterations)
        param.data -= self.learning_rate * m_hat / (np.sqrt(v_hat) + self.epsilon)

    def update(self, params: Dict[str, np.ndarray], grads: Dict[str, np.ndarray]) -> None:
        param_id = id(params)
        if param_id not in self._m:
            self._m[param_id] = {}
            self._v[param_id] = {}

        for key in params:
            if key not in grads:
                continue
            if key not in self._m[param_id]:
                self._m[param_id][key] = np.zeros_like(params[key])
                self._v[param_id][key] = np.zeros_like(params[key])

            grad = grads[key]
            m = self._m[param_id][key]
            v = self._v[param_id][key]
            m = self.beta1 * m + (1 - self.beta1) * grad
            v = self.beta2 * v + (1 - self.beta2) * (grad ** 2)
            self._m[param_id][key] = m
            self._v[param_id][key] = v

            m_hat = m / (1 - self.beta1 ** self._iterations)
            v_hat = v / (1 - self.beta2 ** self._iterations)
            params[key] -= self.learning_rate * m_hat / (np.sqrt(v_hat) + self.epsilon)


class AdamW(Optimizer):
    """AdamW optimizer."""

    def __init__(
        self,
        params=None,
        learning_rate: float = 0.001,
        beta1: float = 0.9,
        beta2: float = 0.999,
        epsilon: float = 1e-8,
        weight_decay: float = 0.01,
        lr: Optional[float] = None,
    ):
        super().__init__(params=params, learning_rate=learning_rate, lr=lr)
        self.beta1 = beta1
        self.beta2 = beta2
        self.epsilon = epsilon
        self.weight_decay = weight_decay
        self._m = {}
        self._v = {}

    def update(self, params: Dict[str, np.ndarray], grads: Dict[str, np.ndarray]) -> None:
        param_id = id(params)
        if param_id not in self._m:
            self._m[param_id] = {}
            self._v[param_id] = {}

        for key in params:
            if key not in grads:
                continue
            if key not in self._m[param_id]:
                self._m[param_id][key] = np.zeros_like(params[key])
                self._v[param_id][key] = np.zeros_like(params[key])

            grad = grads[key]
            m = self._m[param_id][key]
            v = self._v[param_id][key]
            m = self.beta1 * m + (1 - self.beta1) * grad
            v = self.beta2 * v + (1 - self.beta2) * (grad ** 2)
            self._m[param_id][key] = m
            self._v[param_id][key] = v

            m_hat = m / (1 - self.beta1 ** self._iterations)
            v_hat = v / (1 - self.beta2 ** self._iterations)
            params[key] -= self.learning_rate * (
                m_hat / (np.sqrt(v_hat) + self.epsilon) + self.weight_decay * params[key]
            )


class NAdam(Optimizer):
    """NAdam optimizer."""

    def __init__(
        self,
        params=None,
        learning_rate: float = 0.001,
        beta1: float = 0.9,
        beta2: float = 0.999,
        epsilon: float = 1e-8,
        lr: Optional[float] = None,
    ):
        super().__init__(params=params, learning_rate=learning_rate, lr=lr)
        self.beta1 = beta1
        self.beta2 = beta2
        self.epsilon = epsilon
        self._m = {}
        self._v = {}

    def update(self, params: Dict[str, np.ndarray], grads: Dict[str, np.ndarray]) -> None:
        param_id = id(params)
        if param_id not in self._m:
            self._m[param_id] = {}
            self._v[param_id] = {}

        for key in params:
            if key not in grads:
                continue
            if key not in self._m[param_id]:
                self._m[param_id][key] = np.zeros_like(params[key])
                self._v[param_id][key] = np.zeros_like(params[key])

            grad = grads[key]
            m = self._m[param_id][key]
            v = self._v[param_id][key]
            m = self.beta1 * m + (1 - self.beta1) * grad
            v = self.beta2 * v + (1 - self.beta2) * (grad ** 2)
            self._m[param_id][key] = m
            self._v[param_id][key] = v

            m_hat = m / (1 - self.beta1 ** self._iterations)
            v_hat = v / (1 - self.beta2 ** self._iterations)
            m_nesterov = self.beta1 * m_hat + (1 - self.beta1) * grad / (
                1 - self.beta1 ** self._iterations
            )
            params[key] -= self.learning_rate * m_nesterov / (np.sqrt(v_hat) + self.epsilon)


class RMSprop(Optimizer):
    """RMSprop optimizer."""

    def __init__(
        self,
        params=None,
        learning_rate: float = 0.001,
        rho: float = 0.9,
        epsilon: float = 1e-8,
        lr: Optional[float] = None,
    ):
        super().__init__(params=params, learning_rate=learning_rate, lr=lr)
        self.rho = rho
        self.epsilon = epsilon
        self._cache = {}

    def update(self, params: Dict[str, np.ndarray], grads: Dict[str, np.ndarray]) -> None:
        param_id = id(params)
        if param_id not in self._cache:
            self._cache[param_id] = {}

        for key in params:
            if key not in grads:
                continue
            if key not in self._cache[param_id]:
                self._cache[param_id][key] = np.zeros_like(params[key])

            grad = grads[key]
            cache = self._cache[param_id][key]
            cache = self.rho * cache + (1 - self.rho) * (grad ** 2)
            self._cache[param_id][key] = cache
            params[key] -= self.learning_rate * grad / (np.sqrt(cache) + self.epsilon)


class AdaGrad(Optimizer):
    """AdaGrad optimizer."""

    def __init__(
        self,
        params=None,
        learning_rate: float = 0.01,
        epsilon: float = 1e-8,
        lr: Optional[float] = None,
    ):
        super().__init__(params=params, learning_rate=learning_rate, lr=lr)
        self.epsilon = epsilon
        self._cache = {}

    def update(self, params: Dict[str, np.ndarray], grads: Dict[str, np.ndarray]) -> None:
        param_id = id(params)
        if param_id not in self._cache:
            self._cache[param_id] = {}

        for key in params:
            if key not in grads:
                continue
            if key not in self._cache[param_id]:
                self._cache[param_id][key] = np.zeros_like(params[key])

            grad = grads[key]
            self._cache[param_id][key] += grad ** 2
            params[key] -= self.learning_rate * grad / (
                np.sqrt(self._cache[param_id][key]) + self.epsilon
            )


class AdaDelta(Optimizer):
    """AdaDelta optimizer."""

    def __init__(
        self,
        params=None,
        rho: float = 0.95,
        epsilon: float = 1e-6,
    ):
        super().__init__(params=params, learning_rate=1.0)
        self.rho = rho
        self.epsilon = epsilon
        self._grad_cache = {}
        self._delta_cache = {}

    def update(self, params: Dict[str, np.ndarray], grads: Dict[str, np.ndarray]) -> None:
        param_id = id(params)
        if param_id not in self._grad_cache:
            self._grad_cache[param_id] = {}
            self._delta_cache[param_id] = {}

        for key in params:
            if key not in grads:
                continue
            if key not in self._grad_cache[param_id]:
                self._grad_cache[param_id][key] = np.zeros_like(params[key])
                self._delta_cache[param_id][key] = np.zeros_like(params[key])

            grad = grads[key]
            grad_cache = self._grad_cache[param_id][key]
            delta_cache = self._delta_cache[param_id][key]
            grad_cache = self.rho * grad_cache + (1 - self.rho) * (grad ** 2)
            self._grad_cache[param_id][key] = grad_cache

            delta = -np.sqrt(delta_cache + self.epsilon) / np.sqrt(grad_cache + self.epsilon) * grad
            delta_cache = self.rho * delta_cache + (1 - self.rho) * (delta ** 2)
            self._delta_cache[param_id][key] = delta_cache
            params[key] += delta


class LearningRateScheduler:
    """Base learning-rate scheduler."""

    def __init__(self, optimizer: Optimizer):
        self.optimizer = optimizer
        self.initial_lr = optimizer.learning_rate

    def step(self, epoch: int) -> float:
        raise NotImplementedError


class StepLR(LearningRateScheduler):
    """Step decay schedule."""

    def __init__(self, optimizer: Optimizer, step_size: int, gamma: float = 0.1):
        super().__init__(optimizer)
        self.step_size = step_size
        self.gamma = gamma

    def step(self, epoch: int) -> float:
        lr = self.initial_lr * (self.gamma ** (epoch // self.step_size))
        self.optimizer.learning_rate = lr
        return lr


class ExponentialLR(LearningRateScheduler):
    """Exponential decay schedule."""

    def __init__(self, optimizer: Optimizer, gamma: float = 0.95):
        super().__init__(optimizer)
        self.gamma = gamma

    def step(self, epoch: int) -> float:
        lr = self.initial_lr * (self.gamma ** epoch)
        self.optimizer.learning_rate = lr
        return lr


class CosineAnnealingLR(LearningRateScheduler):
    """Cosine annealing schedule."""

    def __init__(self, optimizer: Optimizer, T_max: int, eta_min: float = 0):
        super().__init__(optimizer)
        self.T_max = T_max
        self.eta_min = eta_min

    def step(self, epoch: int) -> float:
        lr = self.eta_min + (self.initial_lr - self.eta_min) * (
            1 + np.cos(np.pi * epoch / self.T_max)
        ) / 2
        self.optimizer.learning_rate = lr
        return lr
