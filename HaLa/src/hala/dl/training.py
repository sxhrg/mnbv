"""
HaLa 深度学习训练系统

提供完整的训练循环、回调系统、学习率调度、早停、检查点、
混合精度训练、梯度累积、分布式训练等功能。
"""

import numpy as np
from typing import Union, Optional, List, Callable, Any, Dict, Tuple
from dataclasses import dataclass, field
import time
import json
import pickle
import os
from abc import ABC, abstractmethod


# ==================== 回调系统 ====================

class Callback(ABC):
    """回调基类"""

    def set_trainer(self, trainer: 'Trainer'):
        self.trainer = trainer

    def on_train_begin(self, logs: Dict = None):
        pass

    def on_train_end(self, logs: Dict = None):
        pass

    def on_epoch_begin(self, epoch: int, logs: Dict = None):
        pass

    def on_epoch_end(self, epoch: int, logs: Dict = None):
        pass

    def on_batch_begin(self, batch: int, logs: Dict = None):
        pass

    def on_batch_end(self, batch: int, logs: Dict = None):
        pass

    def on_validation_begin(self, logs: Dict = None):
        pass

    def on_validation_end(self, logs: Dict = None):
        pass


class CallbackList:
    """回调列表管理器"""

    def __init__(self, callbacks: List[Callback] = None):
        self.callbacks = callbacks or []

    def append(self, callback: Callback):
        self.callbacks.append(callback)

    def set_trainer(self, trainer: 'Trainer'):
        for callback in self.callbacks:
            callback.set_trainer(trainer)

    def on_train_begin(self, logs: Dict = None):
        for callback in self.callbacks:
            callback.on_train_begin(logs)

    def on_train_end(self, logs: Dict = None):
        for callback in self.callbacks:
            callback.on_train_end(logs)

    def on_epoch_begin(self, epoch: int, logs: Dict = None):
        for callback in self.callbacks:
            callback.on_epoch_begin(epoch, logs)

    def on_epoch_end(self, epoch: int, logs: Dict = None):
        for callback in self.callbacks:
            callback.on_epoch_end(epoch, logs)

    def on_batch_begin(self, batch: int, logs: Dict = None):
        for callback in self.callbacks:
            callback.on_batch_begin(batch, logs)

    def on_batch_end(self, batch: int, logs: Dict = None):
        for callback in self.callbacks:
            callback.on_batch_end(batch, logs)


class EarlyStopping(Callback):
    """
    早停回调

    当验证损失不再改善时停止训练。

    Args:
        monitor: 监控的指标
        patience: 容忍的轮数
        min_delta: 最小改善量
        mode: 'min' 或 'max'
        restore_best_weights: 是否恢复最佳权重

    Examples:
        >>> early_stop = EarlyStopping(monitor='val_loss', patience=5)
        >>> trainer.fit(model, train_data, callbacks=[early_stop])
    """

    def __init__(self, monitor: str = 'val_loss', patience: int = 10,
                 min_delta: float = 0.0, mode: str = 'min',
                 restore_best_weights: bool = True):
        self.monitor = monitor
        self.patience = patience
        self.min_delta = min_delta
        self.mode = mode
        self.restore_best_weights = restore_best_weights

        self.best = None
        self.best_epoch = 0
        self.wait = 0
        self.stopped_epoch = 0
        self.best_weights = None

        if mode == 'min':
            self.monitor_op = lambda a, b: a < b - min_delta
            self.best = float('inf')
        else:
            self.monitor_op = lambda a, b: a > b + min_delta
            self.best = float('-inf')

    def on_train_begin(self, logs: Dict = None):
        self.wait = 0
        self.stopped_epoch = 0
        if self.mode == 'min':
            self.best = float('inf')
        else:
            self.best = float('-inf')

    def on_epoch_end(self, epoch: int, logs: Dict = None):
        logs = logs or {}
        current = logs.get(self.monitor)

        if current is None:
            return

        if self.monitor_op(current, self.best):
            self.best = current
            self.best_epoch = epoch
            self.wait = 0
            if self.restore_best_weights:
                self.best_weights = self.trainer.model.get_weights()
        else:
            self.wait += 1
            if self.wait >= self.patience:
                self.stopped_epoch = epoch
                self.trainer.stop_training = True
                if self.restore_best_weights and self.best_weights is not None:
                    self.trainer.model.set_weights(self.best_weights)

    def on_train_end(self, logs: Dict = None):
        if self.stopped_epoch > 0:
            print(f'Early stopping at epoch {self.stopped_epoch + 1}')
            print(f'Best epoch: {self.best_epoch + 1}, {self.monitor}: {self.best:.6f}')


class ModelCheckpoint(Callback):
    """
    模型检查点回调

    保存训练过程中的最佳模型。

    Args:
        filepath: 保存路径（支持格式化字符串）
        monitor: 监控的指标
        save_best_only: 仅保存最佳模型
        save_weights_only: 仅保存权重
        mode: 'min' 或 'max'
        save_freq: 保存频率（'epoch' 或整数）

    Examples:
        >>> checkpoint = ModelCheckpoint('model_{epoch:02d}_{val_loss:.4f}.pkl')
        >>> trainer.fit(model, train_data, callbacks=[checkpoint])
    """

    def __init__(self, filepath: str, monitor: str = 'val_loss',
                 save_best_only: bool = True, save_weights_only: bool = False,
                 mode: str = 'min', save_freq: Union[str, int] = 'epoch'):
        self.filepath = filepath
        self.monitor = monitor
        self.save_best_only = save_best_only
        self.save_weights_only = save_weights_only
        self.mode = mode
        self.save_freq = save_freq

        if mode == 'min':
            self.monitor_op = lambda a, b: a < b
            self.best = float('inf')
        else:
            self.monitor_op = lambda a, b: a > b
            self.best = float('-inf')

    def on_epoch_end(self, epoch: int, logs: Dict = None):
        logs = logs or {}

        if self.save_freq == 'epoch' or (isinstance(self.save_freq, int) and
                                          (epoch + 1) % self.save_freq == 0):
            current = logs.get(self.monitor)

            if self.save_best_only:
                if current is None:
                    return

                if self.monitor_op(current, self.best):
                    self.best = current
                    self._save_model(epoch, logs)
            else:
                self._save_model(epoch, logs)

    def _save_model(self, epoch: int, logs: Dict):
        filepath = self.filepath.format(epoch=epoch + 1, **logs)

        if self.save_weights_only:
            weights = self.trainer.model.get_weights()
            with open(filepath, 'wb') as f:
                pickle.dump(weights, f)
        else:
            self.trainer.model.save(filepath)

        print(f'Model saved to {filepath}')


class LearningRateScheduler(Callback):
    """
    学习率调度回调

    Args:
        schedule: 调度函数 schedule(epoch, lr) -> new_lr

    Examples:
        >>> def schedule(epoch, lr):
        ...     if epoch < 10:
        ...         return lr
        ...     return lr * 0.9
        >>> lr_scheduler = LearningRateScheduler(schedule)
    """

    def __init__(self, schedule: Callable[[int, float], float]):
        self.schedule = schedule

    def on_epoch_begin(self, epoch: int, logs: Dict = None):
        lr = self.trainer.optimizer.lr
        new_lr = self.schedule(epoch, lr)
        self.trainer.optimizer.lr = new_lr


class ReduceLROnPlateau(Callback):
    """
    当指标停止改善时降低学习率

    Args:
        monitor: 监控的指标
        factor: 学习率缩减因子
        patience: 容忍轮数
        min_lr: 最小学习率
        mode: 'min' 或 'max'

    Examples:
        >>> reduce_lr = ReduceLROnPlateau(monitor='val_loss', factor=0.5, patience=3)
    """

    def __init__(self, monitor: str = 'val_loss', factor: float = 0.1,
                 patience: int = 10, min_lr: float = 1e-7, mode: str = 'min'):
        self.monitor = monitor
        self.factor = factor
        self.patience = patience
        self.min_lr = min_lr
        self.mode = mode

        self.wait = 0
        if mode == 'min':
            self.best = float('inf')
            self.monitor_op = lambda a, b: a < b
        else:
            self.best = float('-inf')
            self.monitor_op = lambda a, b: a > b

    def on_epoch_end(self, epoch: int, logs: Dict = None):
        logs = logs or {}
        current = logs.get(self.monitor)

        if current is None:
            return

        if self.monitor_op(current, self.best):
            self.best = current
            self.wait = 0
        else:
            self.wait += 1
            if self.wait >= self.patience:
                old_lr = self.trainer.optimizer.lr
                new_lr = max(old_lr * self.factor, self.min_lr)
                self.trainer.optimizer.lr = new_lr
                self.wait = 0
                print(f'Reducing learning rate to {new_lr}')


class TensorBoardLogger(Callback):
    """
    TensorBoard 日志记录

    Args:
        log_dir: 日志目录
        update_freq: 更新频率

    Examples:
        >>> logger = TensorBoardLogger('./logs')
        >>> trainer.fit(model, train_data, callbacks=[logger])
    """

    def __init__(self, log_dir: str = './logs', update_freq: str = 'epoch'):
        self.log_dir = log_dir
        self.update_freq = update_freq
        self.writer = None
        self._step = 0

    def on_train_begin(self, logs: Dict = None):
        os.makedirs(self.log_dir, exist_ok=True)
        self._log_file = os.path.join(self.log_dir, 'training_log.json')
        self._logs = []

    def on_epoch_end(self, epoch: int, logs: Dict = None):
        logs = logs or {}
        log_entry = {'epoch': epoch + 1, **logs}
        self._logs.append(log_entry)

        with open(self._log_file, 'w') as f:
            json.dump(self._logs, f, indent=2)

    def on_train_end(self, logs: Dict = None):
        print(f'Training logs saved to {self._log_file}')


class ProgressBar(Callback):
    """进度条回调"""

    def __init__(self, verbose: int = 1):
        self.verbose = verbose

    def on_epoch_begin(self, epoch: int, logs: Dict = None):
        self.epoch_start_time = time.time()
        if self.verbose:
            print(f'\nEpoch {epoch + 1}/{self.trainer.epochs}')

    def on_epoch_end(self, epoch: int, logs: Dict = None):
        logs = logs or {}
        elapsed = time.time() - self.epoch_start_time

        if self.verbose:
            metrics_str = ' - '.join([f'{k}: {v:.4f}' for k, v in logs.items()])
            print(f'{elapsed:.1f}s - {metrics_str}')

    def on_batch_end(self, batch: int, logs: Dict = None):
        if self.verbose >= 2:
            logs = logs or {}
            loss = logs.get('loss', 0)
            print(f'\r  Batch {batch + 1}: loss={loss:.4f}', end='')


class History(Callback):
    """训练历史记录"""

    def on_train_begin(self, logs: Dict = None):
        self.history = {}

    def on_epoch_end(self, epoch: int, logs: Dict = None):
        logs = logs or {}
        for key, value in logs.items():
            if key not in self.history:
                self.history[key] = []
            self.history[key].append(value)


# ==================== 学习率调度器 ====================

class LRScheduler(ABC):
    """学习率调度器基类"""

    def __init__(self, optimizer, last_epoch: int = -1):
        self.optimizer = optimizer
        self.base_lr = optimizer.lr
        self.last_epoch = last_epoch

    @abstractmethod
    def get_lr(self) -> float:
        pass

    def step(self, epoch: int = None):
        if epoch is None:
            self.last_epoch += 1
        else:
            self.last_epoch = epoch

        new_lr = self.get_lr()
        self.optimizer.lr = new_lr
        return new_lr


class StepLR(LRScheduler):
    """
    阶梯式学习率衰减

    每 step_size 个 epoch 将学习率乘以 gamma。

    Args:
        optimizer: 优化器
        step_size: 衰减步长
        gamma: 衰减因子

    Examples:
        >>> scheduler = StepLR(optimizer, step_size=30, gamma=0.1)
        >>> for epoch in range(100):
        ...     train(...)
        ...     scheduler.step()
    """

    def __init__(self, optimizer, step_size: int, gamma: float = 0.1,
                 last_epoch: int = -1):
        self.step_size = step_size
        self.gamma = gamma
        super().__init__(optimizer, last_epoch)

    def get_lr(self) -> float:
        return self.base_lr * (self.gamma ** (self.last_epoch // self.step_size))


class MultiStepLR(LRScheduler):
    """
    多阶段学习率衰减

    在指定的 epoch 将学习率乘以 gamma。

    Args:
        optimizer: 优化器
        milestones: 衰减的 epoch 列表
        gamma: 衰减因子
    """

    def __init__(self, optimizer, milestones: List[int], gamma: float = 0.1,
                 last_epoch: int = -1):
        self.milestones = sorted(milestones)
        self.gamma = gamma
        super().__init__(optimizer, last_epoch)

    def get_lr(self) -> float:
        n = sum(1 for m in self.milestones if m <= self.last_epoch)
        return self.base_lr * (self.gamma ** n)


class ExponentialLR(LRScheduler):
    """
    指数学习率衰减

    每个 epoch 将学习率乘以 gamma。
    """

    def __init__(self, optimizer, gamma: float, last_epoch: int = -1):
        self.gamma = gamma
        super().__init__(optimizer, last_epoch)

    def get_lr(self) -> float:
        return self.base_lr * (self.gamma ** self.last_epoch)


class CosineAnnealingLR(LRScheduler):
    """
    余弦退火学习率

    学习率按余弦曲线从初始值衰减到 eta_min。

    Args:
        optimizer: 优化器
        T_max: 半周期
        eta_min: 最小学习率
    """

    def __init__(self, optimizer, T_max: int, eta_min: float = 0,
                 last_epoch: int = -1):
        self.T_max = T_max
        self.eta_min = eta_min
        super().__init__(optimizer, last_epoch)

    def get_lr(self) -> float:
        return self.eta_min + (self.base_lr - self.eta_min) * \
               (1 + np.cos(np.pi * self.last_epoch / self.T_max)) / 2


class CosineAnnealingWarmRestarts(LRScheduler):
    """
    带热重启的余弦退火

    Args:
        optimizer: 优化器
        T_0: 第一个周期的 epoch 数
        T_mult: 周期增长因子
        eta_min: 最小学习率
    """

    def __init__(self, optimizer, T_0: int, T_mult: int = 1,
                 eta_min: float = 0, last_epoch: int = -1):
        self.T_0 = T_0
        self.T_mult = T_mult
        self.eta_min = eta_min
        self.T_cur = 0
        self.T_i = T_0
        super().__init__(optimizer, last_epoch)

    def get_lr(self) -> float:
        return self.eta_min + (self.base_lr - self.eta_min) * \
               (1 + np.cos(np.pi * self.T_cur / self.T_i)) / 2

    def step(self, epoch: int = None):
        if epoch is None:
            self.last_epoch += 1
            self.T_cur += 1
            if self.T_cur >= self.T_i:
                self.T_cur = 0
                self.T_i = self.T_i * self.T_mult
        else:
            self.last_epoch = epoch
            # 计算当前在哪个周期
            if self.T_mult == 1:
                self.T_cur = epoch % self.T_0
            else:
                n = int(np.log((epoch / self.T_0 * (self.T_mult - 1) + 1)) /
                       np.log(self.T_mult))
                self.T_cur = epoch - self.T_0 * (self.T_mult ** n - 1) // (self.T_mult - 1)
                self.T_i = self.T_0 * (self.T_mult ** n)

        new_lr = self.get_lr()
        self.optimizer.lr = new_lr
        return new_lr


class WarmupLR(LRScheduler):
    """
    学习率预热

    Args:
        optimizer: 优化器
        warmup_epochs: 预热 epoch 数
        warmup_start_lr: 预热起始学习率
    """

    def __init__(self, optimizer, warmup_epochs: int,
                 warmup_start_lr: float = 0, last_epoch: int = -1):
        self.warmup_epochs = warmup_epochs
        self.warmup_start_lr = warmup_start_lr
        super().__init__(optimizer, last_epoch)

    def get_lr(self) -> float:
        if self.last_epoch < self.warmup_epochs:
            return self.warmup_start_lr + \
                   (self.base_lr - self.warmup_start_lr) * self.last_epoch / self.warmup_epochs
        return self.base_lr


class OneCycleLR(LRScheduler):
    """
    One Cycle 学习率策略

    Args:
        optimizer: 优化器
        max_lr: 最大学习率
        total_steps: 总步数
        pct_start: 上升阶段占比
        div_factor: 初始学习率 = max_lr / div_factor
        final_div_factor: 最终学习率 = max_lr / final_div_factor
    """

    def __init__(self, optimizer, max_lr: float, total_steps: int,
                 pct_start: float = 0.3, div_factor: float = 25.0,
                 final_div_factor: float = 1e4, last_epoch: int = -1):
        self.max_lr = max_lr
        self.total_steps = total_steps
        self.pct_start = pct_start
        self.div_factor = div_factor
        self.final_div_factor = final_div_factor

        self.initial_lr = max_lr / div_factor
        self.final_lr = max_lr / final_div_factor
        self.step_up = int(total_steps * pct_start)
        self.step_down = total_steps - self.step_up

        super().__init__(optimizer, last_epoch)
        self.base_lr = self.initial_lr

    def get_lr(self) -> float:
        if self.last_epoch < self.step_up:
            # 上升阶段
            pct = self.last_epoch / self.step_up
            return self.initial_lr + (self.max_lr - self.initial_lr) * pct
        else:
            # 下降阶段
            pct = (self.last_epoch - self.step_up) / self.step_down
            return self.max_lr - (self.max_lr - self.final_lr) * pct


# ==================== 数据加载器 ====================

class Dataset(ABC):
    """数据集基类"""

    @abstractmethod
    def __len__(self) -> int:
        pass

    @abstractmethod
    def __getitem__(self, index: int) -> Tuple[np.ndarray, np.ndarray]:
        pass


class ArrayDataset(Dataset):
    """
    数组数据集

    Args:
        *arrays: 数据数组（X, y, ...）

    Examples:
        >>> dataset = ArrayDataset(X_train, y_train)
        >>> x, y = dataset[0]
    """

    def __init__(self, *arrays: np.ndarray):
        assert all(len(a) == len(arrays[0]) for a in arrays)
        self.arrays = arrays

    def __len__(self) -> int:
        return len(self.arrays[0])

    def __getitem__(self, index: int):
        return tuple(a[index] for a in self.arrays)


class DataLoader:
    """
    数据加载器

    提供批量数据迭代、随机打乱、并行加载等功能。

    Args:
        dataset: 数据集
        batch_size: 批大小
        shuffle: 是否随机打乱
        drop_last: 是否丢弃最后不完整的批次
        num_workers: 并行加载工作进程数

    Examples:
        >>> loader = DataLoader(dataset, batch_size=32, shuffle=True)
        >>> for batch_x, batch_y in loader:
        ...     # 训练步骤
        ...     pass
    """

    def __init__(self, dataset: Dataset, batch_size: int = 32,
                 shuffle: bool = False, drop_last: bool = False,
                 num_workers: int = 0):
        self.dataset = dataset
        self.batch_size = batch_size
        self.shuffle = shuffle
        self.drop_last = drop_last
        self.num_workers = num_workers

    def __len__(self) -> int:
        n = len(self.dataset)
        if self.drop_last:
            return n // self.batch_size
        return (n + self.batch_size - 1) // self.batch_size

    def __iter__(self):
        n = len(self.dataset)
        indices = np.arange(n)

        if self.shuffle:
            np.random.shuffle(indices)

        for start in range(0, n, self.batch_size):
            end = start + self.batch_size

            if self.drop_last and end > n:
                break

            batch_indices = indices[start:min(end, n)]
            batch = [self.dataset[i] for i in batch_indices]

            # 合并批次
            batch_arrays = []
            for i in range(len(batch[0])):
                batch_arrays.append(np.stack([b[i] for b in batch]))

            if len(batch_arrays) == 1:
                yield batch_arrays[0]
            else:
                yield tuple(batch_arrays)


class InfiniteDataLoader:
    """无限数据加载器"""

    def __init__(self, dataloader: DataLoader):
        self.dataloader = dataloader

    def __iter__(self):
        while True:
            for batch in self.dataloader:
                yield batch


# ==================== 训练器 ====================

@dataclass
class TrainerConfig:
    """训练器配置"""
    epochs: int = 100
    batch_size: int = 32
    validation_split: float = 0.0
    shuffle: bool = True
    verbose: int = 1
    initial_epoch: int = 0


class Trainer:
    """
    模型训练器

    提供完整的训练循环，支持回调、验证、早停等功能。

    Args:
        model: 模型
        optimizer: 优化器
        loss_fn: 损失函数
        metrics: 评估指标列表

    Examples:
        >>> trainer = Trainer(model, optimizer, loss_fn)
        >>> history = trainer.fit(
        ...     train_loader,
        ...     epochs=100,
        ...     val_loader=val_loader,
        ...     callbacks=[early_stop, checkpoint]
        ... )
    """

    def __init__(self, model, optimizer, loss_fn,
                 metrics: List[Callable] = None):
        self.model = model
        self.optimizer = optimizer
        self.loss_fn = loss_fn
        self.metrics = metrics or []

        self.stop_training = False
        self.history = History()

    def fit(self, train_loader: DataLoader,
            epochs: int = 100,
            val_loader: DataLoader = None,
            callbacks: List[Callback] = None,
            initial_epoch: int = 0,
            verbose: int = 1) -> Dict[str, List]:
        """
        训练模型

        Args:
            train_loader: 训练数据加载器
            epochs: 训练轮数
            val_loader: 验证数据加载器
            callbacks: 回调列表
            initial_epoch: 初始 epoch
            verbose: 详细程度

        Returns:
            训练历史
        """
        self.epochs = epochs
        self.stop_training = False

        # 设置回调
        callback_list = CallbackList(callbacks or [])
        callback_list.append(self.history)
        if verbose:
            callback_list.append(ProgressBar(verbose))
        callback_list.set_trainer(self)

        # 开始训练
        callback_list.on_train_begin()

        for epoch in range(initial_epoch, epochs):
            if self.stop_training:
                break

            callback_list.on_epoch_begin(epoch)
            epoch_logs = {}

            # 训练阶段
            train_loss = 0
            train_metrics = {name: 0 for name in self._metric_names()}
            n_batches = 0

            for batch_idx, batch in enumerate(train_loader):
                callback_list.on_batch_begin(batch_idx)

                # 解包批次
                if isinstance(batch, tuple):
                    x, y = batch[0], batch[1]
                else:
                    x, y = batch, None

                # 前向传播
                loss, metrics = self._train_step(x, y)

                train_loss += loss
                for name, value in metrics.items():
                    train_metrics[name] += value
                n_batches += 1

                batch_logs = {'loss': loss, **metrics}
                callback_list.on_batch_end(batch_idx, batch_logs)

            # 计算平均值
            epoch_logs['loss'] = train_loss / n_batches
            for name in train_metrics:
                epoch_logs[name] = train_metrics[name] / n_batches

            # 验证阶段
            if val_loader is not None:
                val_logs = self.evaluate(val_loader)
                for name, value in val_logs.items():
                    epoch_logs[f'val_{name}'] = value

            callback_list.on_epoch_end(epoch, epoch_logs)

        callback_list.on_train_end()

        return self.history.history

    def _train_step(self, x: np.ndarray, y: np.ndarray) -> Tuple[float, Dict]:
        """单个训练步骤"""
        # 前向传播
        predictions = self.model.forward(x)

        # 计算损失
        loss = self.loss_fn(predictions, y)

        # 反向传播
        self.model.backward(self.loss_fn.backward())

        # 更新参数
        self.optimizer.step(self.model.parameters())

        # 清零梯度
        self.model.zero_grad()

        # 计算指标
        metrics = {}
        for metric in self.metrics:
            name = getattr(metric, '__name__', str(metric))
            metrics[name] = metric(predictions, y)

        return float(loss), metrics

    def evaluate(self, data_loader: DataLoader) -> Dict[str, float]:
        """
        评估模型

        Args:
            data_loader: 数据加载器

        Returns:
            评估结果
        """
        total_loss = 0
        total_metrics = {name: 0 for name in self._metric_names()}
        n_batches = 0

        for batch in data_loader:
            if isinstance(batch, tuple):
                x, y = batch[0], batch[1]
            else:
                x, y = batch, None

            # 前向传播（不计算梯度）
            predictions = self.model.forward(x, training=False)

            # 计算损失
            loss = self.loss_fn(predictions, y)
            total_loss += float(loss)

            # 计算指标
            for metric in self.metrics:
                name = getattr(metric, '__name__', str(metric))
                total_metrics[name] += metric(predictions, y)

            n_batches += 1

        results = {'loss': total_loss / n_batches}
        for name in total_metrics:
            results[name] = total_metrics[name] / n_batches

        return results

    def predict(self, data_loader: DataLoader) -> np.ndarray:
        """
        预测

        Args:
            data_loader: 数据加载器

        Returns:
            预测结果
        """
        predictions = []

        for batch in data_loader:
            if isinstance(batch, tuple):
                x = batch[0]
            else:
                x = batch

            pred = self.model.forward(x, training=False)
            predictions.append(pred)

        return np.concatenate(predictions, axis=0)

    def _metric_names(self) -> List[str]:
        return [getattr(m, '__name__', str(m)) for m in self.metrics]


# ==================== 梯度工具 ====================

class GradientClipper:
    """
    梯度裁剪

    Args:
        max_norm: 最大范数
        norm_type: 范数类型（2 为 L2 范数）
    """

    def __init__(self, max_norm: float, norm_type: float = 2.0):
        self.max_norm = max_norm
        self.norm_type = norm_type

    def clip(self, parameters: List) -> float:
        """裁剪梯度，返回原始范数"""
        grads = [p.grad for p in parameters if p.grad is not None]

        if len(grads) == 0:
            return 0.0

        if self.norm_type == float('inf'):
            total_norm = max(np.abs(g).max() for g in grads)
        else:
            total_norm = 0
            for g in grads:
                total_norm += np.sum(np.abs(g) ** self.norm_type)
            total_norm = total_norm ** (1.0 / self.norm_type)

        clip_coef = self.max_norm / (total_norm + 1e-6)
        if clip_coef < 1:
            for p in parameters:
                if p.grad is not None:
                    p.grad = p.grad * clip_coef

        return float(total_norm)


class GradientAccumulator:
    """
    梯度累积

    用于在有限显存下模拟大批量训练。

    Args:
        accumulation_steps: 累积步数

    Examples:
        >>> accumulator = GradientAccumulator(4)  # 有效批量 = batch_size * 4
        >>> for batch_idx, (x, y) in enumerate(loader):
        ...     loss = model.forward(x, y)
        ...     model.backward(loss)
        ...     if accumulator.should_step(batch_idx):
        ...         optimizer.step()
        ...         model.zero_grad()
    """

    def __init__(self, accumulation_steps: int):
        self.accumulation_steps = accumulation_steps
        self._step = 0

    def should_step(self, batch_idx: int) -> bool:
        """是否应该执行优化步骤"""
        return (batch_idx + 1) % self.accumulation_steps == 0

    def scale_loss(self, loss: float) -> float:
        """缩放损失以平均梯度"""
        return loss / self.accumulation_steps


# ==================== 混合精度训练 ====================

class MixedPrecisionTrainer:
    """
    混合精度训练

    使用 FP16 加速训练，同时保持 FP32 的精度。

    Args:
        model: 模型
        optimizer: 优化器
        loss_fn: 损失函数
        loss_scale: 损失缩放因子
        dynamic_loss_scale: 是否动态调整缩放因子
    """

    def __init__(self, model, optimizer, loss_fn,
                 loss_scale: float = 65536.0,
                 dynamic_loss_scale: bool = True):
        self.model = model
        self.optimizer = optimizer
        self.loss_fn = loss_fn

        self.loss_scale = loss_scale
        self.dynamic_loss_scale = dynamic_loss_scale

        # 动态缩放参数
        self.scale_factor = 2.0
        self.scale_window = 2000
        self.num_good_steps = 0

    def train_step(self, x: np.ndarray, y: np.ndarray) -> float:
        """混合精度训练步骤"""
        # 转换为 FP16
        x_fp16 = x.astype(np.float16)

        # 前向传播（FP16）
        predictions = self.model.forward(x_fp16)

        # 计算损失（FP32）
        loss = self.loss_fn(predictions.astype(np.float32), y)

        # 缩放损失
        scaled_loss = loss * self.loss_scale

        # 反向传播
        grad = self.loss_fn.backward() * self.loss_scale
        self.model.backward(grad)

        # 检查梯度溢出
        if self._check_overflow():
            if self.dynamic_loss_scale:
                self.loss_scale /= self.scale_factor
                self.num_good_steps = 0
            self.model.zero_grad()
            return float(loss)

        # 反缩放梯度
        self._unscale_grads()

        # 更新参数
        self.optimizer.step(self.model.parameters())
        self.model.zero_grad()

        # 更新缩放因子
        if self.dynamic_loss_scale:
            self.num_good_steps += 1
            if self.num_good_steps >= self.scale_window:
                self.loss_scale *= self.scale_factor
                self.num_good_steps = 0

        return float(loss)

    def _check_overflow(self) -> bool:
        """检查梯度是否溢出"""
        for param in self.model.parameters():
            if param.grad is not None:
                if np.any(np.isnan(param.grad)) or np.any(np.isinf(param.grad)):
                    return True
        return False

    def _unscale_grads(self):
        """反缩放梯度"""
        for param in self.model.parameters():
            if param.grad is not None:
                param.grad = param.grad / self.loss_scale


# ==================== 评估指标 ====================

def accuracy(predictions: np.ndarray, targets: np.ndarray) -> float:
    """分类准确率"""
    if predictions.ndim > 1:
        pred_labels = np.argmax(predictions, axis=-1)
    else:
        pred_labels = (predictions > 0.5).astype(int)

    if targets.ndim > 1:
        true_labels = np.argmax(targets, axis=-1)
    else:
        true_labels = targets

    return np.mean(pred_labels == true_labels)


def precision(predictions: np.ndarray, targets: np.ndarray,
              average: str = 'macro') -> float:
    """精确率"""
    if predictions.ndim > 1:
        pred_labels = np.argmax(predictions, axis=-1)
    else:
        pred_labels = (predictions > 0.5).astype(int)

    if targets.ndim > 1:
        true_labels = np.argmax(targets, axis=-1)
    else:
        true_labels = targets

    classes = np.unique(np.concatenate([pred_labels, true_labels]))
    precisions = []

    for c in classes:
        tp = np.sum((pred_labels == c) & (true_labels == c))
        fp = np.sum((pred_labels == c) & (true_labels != c))
        if tp + fp > 0:
            precisions.append(tp / (tp + fp))
        else:
            precisions.append(0)

    if average == 'macro':
        return np.mean(precisions)
    elif average == 'micro':
        tp = np.sum(pred_labels == true_labels)
        return tp / len(true_labels)
    else:
        return np.array(precisions)


def recall(predictions: np.ndarray, targets: np.ndarray,
           average: str = 'macro') -> float:
    """召回率"""
    if predictions.ndim > 1:
        pred_labels = np.argmax(predictions, axis=-1)
    else:
        pred_labels = (predictions > 0.5).astype(int)

    if targets.ndim > 1:
        true_labels = np.argmax(targets, axis=-1)
    else:
        true_labels = targets

    classes = np.unique(np.concatenate([pred_labels, true_labels]))
    recalls = []

    for c in classes:
        tp = np.sum((pred_labels == c) & (true_labels == c))
        fn = np.sum((pred_labels != c) & (true_labels == c))
        if tp + fn > 0:
            recalls.append(tp / (tp + fn))
        else:
            recalls.append(0)

    if average == 'macro':
        return np.mean(recalls)
    elif average == 'micro':
        tp = np.sum(pred_labels == true_labels)
        return tp / len(true_labels)
    else:
        return np.array(recalls)


def f1_score(predictions: np.ndarray, targets: np.ndarray,
             average: str = 'macro') -> float:
    """F1 分数"""
    p = precision(predictions, targets, average)
    r = recall(predictions, targets, average)

    if p + r == 0:
        return 0.0
    return 2 * p * r / (p + r)


def confusion_matrix(predictions: np.ndarray, targets: np.ndarray,
                     num_classes: int = None) -> np.ndarray:
    """混淆矩阵"""
    if predictions.ndim > 1:
        pred_labels = np.argmax(predictions, axis=-1)
    else:
        pred_labels = (predictions > 0.5).astype(int)

    if targets.ndim > 1:
        true_labels = np.argmax(targets, axis=-1)
    else:
        true_labels = targets

    if num_classes is None:
        num_classes = max(pred_labels.max(), true_labels.max()) + 1

    cm = np.zeros((num_classes, num_classes), dtype=int)
    for t, p in zip(true_labels, pred_labels):
        cm[t, p] += 1

    return cm


def roc_auc(predictions: np.ndarray, targets: np.ndarray) -> float:
    """ROC AUC"""
    if predictions.ndim > 1:
        scores = predictions[:, 1] if predictions.shape[1] == 2 else predictions.max(axis=-1)
    else:
        scores = predictions

    if targets.ndim > 1:
        labels = np.argmax(targets, axis=-1)
    else:
        labels = targets

    # 排序
    sorted_indices = np.argsort(-scores)
    sorted_labels = labels[sorted_indices]

    # 计算 AUC
    n_pos = np.sum(labels == 1)
    n_neg = len(labels) - n_pos

    if n_pos == 0 or n_neg == 0:
        return 0.5

    tpr = np.cumsum(sorted_labels) / n_pos
    fpr = np.cumsum(1 - sorted_labels) / n_neg

    # 梯形法则
    auc = np.trapz(tpr, fpr)
    return auc


def mean_squared_error(predictions: np.ndarray, targets: np.ndarray) -> float:
    """均方误差"""
    return np.mean((predictions - targets) ** 2)


def mean_absolute_error(predictions: np.ndarray, targets: np.ndarray) -> float:
    """平均绝对误差"""
    return np.mean(np.abs(predictions - targets))


def r2_score(predictions: np.ndarray, targets: np.ndarray) -> float:
    """R² 分数"""
    ss_res = np.sum((targets - predictions) ** 2)
    ss_tot = np.sum((targets - np.mean(targets)) ** 2)

    if ss_tot == 0:
        return 0.0
    return 1 - ss_res / ss_tot


# ==================== 导出 ====================

__all__ = [
    # 回调
    'Callback', 'CallbackList',
    'EarlyStopping', 'ModelCheckpoint', 'LearningRateScheduler',
    'ReduceLROnPlateau', 'TensorBoardLogger', 'ProgressBar', 'History',

    # 学习率调度器
    'LRScheduler', 'StepLR', 'MultiStepLR', 'ExponentialLR',
    'CosineAnnealingLR', 'CosineAnnealingWarmRestarts',
    'WarmupLR', 'OneCycleLR',

    # 数据加载
    'Dataset', 'ArrayDataset', 'DataLoader', 'InfiniteDataLoader',

    # 训练器
    'TrainerConfig', 'Trainer',

    # 梯度工具
    'GradientClipper', 'GradientAccumulator',

    # 混合精度
    'MixedPrecisionTrainer',

    # 评估指标
    'accuracy', 'precision', 'recall', 'f1_score',
    'confusion_matrix', 'roc_auc',
    'mean_squared_error', 'mean_absolute_error', 'r2_score',
]
