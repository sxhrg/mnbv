"""
HaLa实验管理和追踪系统Python绑定
"""

import ctypes
import json
from typing import Dict, List, Any, Optional
from enum import Enum
from pathlib import Path

class ExperimentStatus(Enum):
    CREATED = 0
    RUNNING = 1
    COMPLETED = 2
    FAILED = 3
    STOPPED = 4

class Experiment:
    """实验类"""

    def __init__(self, name: str, description: str = ""):
        self.name = name
        self.description = description
        self.status = ExperimentStatus.CREATED
        self.parameters = {}
        self.metrics = {}
        self.tags = {}
        self.artifacts = {}
        self.current_step = 0

    def start(self):
        """启动实验"""
        self.status = ExperimentStatus.RUNNING

    def stop(self):
        """停止实验"""
        self.status = ExperimentStatus.STOPPED

    def finish(self):
        """完成实验"""
        self.status = ExperimentStatus.COMPLETED

    def fail(self, reason: str):
        """标记实验失败"""
        self.status = ExperimentStatus.FAILED
        self.set_tag("failure_reason", reason)

    def set_parameter(self, name: str, value: Any):
        """设置参数"""
        self.parameters[name] = value

    def set_parameters(self, params: Dict[str, Any]):
        """批量设置参数"""
        self.parameters.update(params)

    def log_metric(self, name: str, value: float, step: Optional[int] = None):
        """记录指标"""
        if step is None:
            step = self.current_step

        if name not in self.metrics:
            self.metrics[name] = []

        self.metrics[name].append({
            'step': step,
            'value': value
        })

        self.current_step = step + 1

    def log_metrics(self, metrics: Dict[str, float], step: Optional[int] = None):
        """批量记录指标"""
        for name, value in metrics.items():
            self.log_metric(name, value, step)

    def set_tag(self, key: str, value: str):
        """设置标签"""
        self.tags[key] = value

    def set_tags(self, tags: Dict[str, str]):
        """批量设置标签"""
        self.tags.update(tags)

    def log_artifact(self, name: str, path: str):
        """记录工件"""
        self.artifacts[name] = path

    def log_model(self, path: str, metadata: Optional[Dict[str, Any]] = None):
        """记录模型"""
        self.artifacts['model'] = path
        if metadata:
            for key, value in metadata.items():
                self.set_tag(f'model_{key}', str(value))

    def log_checkpoint(self, path: str, step: int, metrics: Optional[Dict[str, float]] = None):
        """记录检查点"""
        self.artifacts[f'checkpoint_{step}'] = path
        if metrics:
            for name, value in metrics.items():
                self.log_metric(f'checkpoint_{name}', value, step)

class ExperimentTracker:
    """实验追踪器"""

    _instance = None

    def __new__(cls):
        if cls._instance is None:
            cls._instance = super().__new__(cls)
            cls._instance.experiments = {}
            cls._instance.current_experiment = None
            cls._instance.backends = {}
        return cls._instance

    @classmethod
    def instance(cls):
        """获取单例实例"""
        return cls()

    def create_experiment(self, name: str, description: str = "") -> Experiment:
        """创建实验"""
        exp = Experiment(name, description)
        self.experiments[id(exp)] = exp
        return exp

    def set_current_experiment(self, experiment: Experiment):
        """设置当前实验"""
        self.current_experiment = experiment

    def get_current_experiment(self) -> Optional[Experiment]:
        """获取当前实验"""
        return self.current_experiment

    def log_metric(self, name: str, value: float, step: Optional[int] = None):
        """记录指标到当前实验"""
        if self.current_experiment:
            self.current_experiment.log_metric(name, value, step)

    def log_metrics(self, metrics: Dict[str, float], step: Optional[int] = None):
        """批量记录指标到当前实验"""
        if self.current_experiment:
            self.current_experiment.log_metrics(metrics, step)

    def log_parameter(self, name: str, value: Any):
        """记录参数到当前实验"""
        if self.current_experiment:
            self.current_experiment.set_parameter(name, value)

    def log_parameters(self, params: Dict[str, Any]):
        """批量记录参数到当前实验"""
        if self.current_experiment:
            self.current_experiment.set_parameters(params)

# 全局便捷函数
_tracker = ExperimentTracker.instance()

def create_experiment(name: str, description: str = "") -> Experiment:
    """创建实验"""
    return _tracker.create_experiment(name, description)

def set_experiment(experiment: Experiment):
    """设置当前实验"""
    _tracker.set_current_experiment(experiment)

def log_metric(name: str, value: float, step: Optional[int] = None):
    """记录指标"""
    _tracker.log_metric(name, value, step)

def log_metrics(metrics: Dict[str, float], step: Optional[int] = None):
    """批量记录指标"""
    _tracker.log_metrics(metrics, step)

def log_param(name: str, value: Any):
    """记录参数"""
    _tracker.log_parameter(name, value)

def log_params(params: Dict[str, Any]):
    """批量记录参数"""
    _tracker.log_parameters(params)

# 与PyTorch集成
try:
    import torch
    import torch.nn as nn

    class ExperimentCallback:
        """PyTorch训练回调"""

        def __init__(self, experiment: Experiment):
            self.experiment = experiment

        def on_epoch_end(self, epoch: int, metrics: Dict[str, float]):
            """epoch结束时调用"""
            self.experiment.log_metrics(metrics, step=epoch)

        def on_batch_end(self, batch: int, loss: float):
            """batch结束时调用"""
            self.experiment.log_metric('batch_loss', loss, step=batch)

    def watch_model(experiment: Experiment, model: nn.Module):
        """监控模型参数"""
        total_params = sum(p.numel() for p in model.parameters())
        trainable_params = sum(p.numel() for p in model.parameters() if p.requires_grad)

        experiment.set_parameter('total_parameters', total_params)
        experiment.set_parameter('trainable_parameters', trainable_params)
        experiment.set_tag('model_class', model.__class__.__name__)

except ImportError:
    pass

# 与TensorFlow集成
try:
    import tensorflow as tf

    class ExperimentCallback(tf.keras.callbacks.Callback):
        """TensorFlow训练回调"""

        def __init__(self, experiment: Experiment):
            super().__init__()
            self.experiment = experiment

        def on_epoch_end(self, epoch, logs=None):
            """epoch结束时调用"""
            if logs:
                self.experiment.log_metrics(logs, step=epoch)

        def on_batch_end(self, batch, logs=None):
            """batch结束时调用"""
            if logs and 'loss' in logs:
                self.experiment.log_metric('batch_loss', logs['loss'], step=batch)

except ImportError:
    pass

__all__ = [
    'Experiment',
    'ExperimentTracker',
    'ExperimentStatus',
    'create_experiment',
    'set_experiment',
    'log_metric',
    'log_metrics',
    'log_param',
    'log_params',
]
