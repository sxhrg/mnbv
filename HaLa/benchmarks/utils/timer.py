"""
高精度计时器和基准测试装饰器
"""
import time
import functools
import statistics
from typing import Callable, Any, Dict, List, Optional
import numpy as np


class Timer:
    """高精度计时器"""

    def __init__(self):
        self.start_time = None
        self.end_time = None
        self.elapsed = None

    def __enter__(self):
        self.start_time = time.perf_counter()
        return self

    def __exit__(self, *args):
        self.end_time = time.perf_counter()
        self.elapsed = self.end_time - self.start_time

    def get_elapsed(self) -> float:
        """获取经过的时间（秒）"""
        return self.elapsed


def benchmark(func: Optional[Callable] = None, *,
              warmup: int = 3,
              repeat: int = 10,
              number: int = 1) -> Callable:
    """
    基准测试装饰器

    Args:
        func: 要测试的函数
        warmup: 预热次数
        repeat: 重复测试次数
        number: 每次测试中函数执行次数

    Returns:
        装饰后的函数，返回包含统计信息的字典
    """
    def decorator(f: Callable) -> Callable:
        @functools.wraps(f)
        def wrapper(*args, **kwargs) -> Dict[str, Any]:
            # 预热
            for _ in range(warmup):
                f(*args, **kwargs)

            # 基准测试
            times = []
            for _ in range(repeat):
                start = time.perf_counter()
                for _ in range(number):
                    result = f(*args, **kwargs)
                end = time.perf_counter()
                times.append((end - start) / number)

            # 统计
            times_array = np.array(times)
            return {
                'result': result,
                'mean': float(np.mean(times_array)),
                'std': float(np.std(times_array)),
                'min': float(np.min(times_array)),
                'max': float(np.max(times_array)),
                'median': float(np.median(times_array)),
                'times': times,
                'warmup': warmup,
                'repeat': repeat,
                'number': number,
            }
        return wrapper

    if func is None:
        return decorator
    else:
        return decorator(func)


class BenchmarkTimer:
    """多次运行的基准测试计时器"""

    def __init__(self, warmup: int = 3, repeat: int = 10):
        self.warmup = warmup
        self.repeat = repeat
        self.times: List[float] = []

    def run(self, func: Callable, *args, **kwargs) -> Dict[str, Any]:
        """
        运行基准测试

        Args:
            func: 要测试的函数
            *args: 函数参数
            **kwargs: 函数关键字参数

        Returns:
            包含统计信息的字典
        """
        # 预热
        for _ in range(self.warmup):
            func(*args, **kwargs)

        # 测试
        self.times = []
        result = None
        for _ in range(self.repeat):
            start = time.perf_counter()
            result = func(*args, **kwargs)
            end = time.perf_counter()
            self.times.append(end - start)

        return self._compute_stats(result)

    def _compute_stats(self, result: Any) -> Dict[str, Any]:
        """计算统计信息"""
        times_array = np.array(self.times)
        return {
            'result': result,
            'mean': float(np.mean(times_array)),
            'std': float(np.std(times_array)),
            'min': float(np.min(times_array)),
            'max': float(np.max(times_array)),
            'median': float(np.median(times_array)),
            'p95': float(np.percentile(times_array, 95)),
            'p99': float(np.percentile(times_array, 99)),
            'times': self.times,
            'warmup': self.warmup,
            'repeat': self.repeat,
        }
