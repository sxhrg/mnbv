"""
HaLa 计算机视觉 - 目标检测

提供目标检测和跟踪功能。
"""

from typing import Union, Optional, Tuple, List, Dict
import numpy as np


def template_match(image: np.ndarray, template: np.ndarray,
                   method: str = 'ncc') -> Tuple[np.ndarray, Tuple[int, int], float]:
    """
    模板匹配

    Args:
        image: 输入图像
        template: 模板图像
        method: 匹配方法
            - 'ssd': 平方差和
            - 'ncc': 归一化互相关
            - 'zncc': 零均值归一化互相关

    Returns:
        (匹配响应图, 最佳匹配位置, 匹配分数)

    Examples:
        >>> result, (x, y), score = template_match(image, template)
        >>> print(f"最佳匹配位置: ({x}, {y}), 分数: {score:.3f}")
    """
    if image.ndim == 3:
        image = np.mean(image, axis=2)
    if template.ndim == 3:
        template = np.mean(template, axis=2)

    image = image.astype(np.float64)
    template = template.astype(np.float64)

    h, w = image.shape
    th, tw = template.shape

    result = np.zeros((h - th + 1, w - tw + 1))

    if method == 'ssd':
        # 平方差和
        for i in range(result.shape[0]):
            for j in range(result.shape[1]):
                patch = image[i:i+th, j:j+tw]
                result[i, j] = np.sum((patch - template) ** 2)
        # SSD 越小越好，取负值
        best_idx = np.unravel_index(np.argmin(result), result.shape)
        best_score = -result[best_idx]
        result = -result

    elif method == 'ncc':
        # 归一化互相关
        template_norm = np.sqrt(np.sum(template ** 2))
        for i in range(result.shape[0]):
            for j in range(result.shape[1]):
                patch = image[i:i+th, j:j+tw]
                patch_norm = np.sqrt(np.sum(patch ** 2))
                result[i, j] = np.sum(patch * template) / (patch_norm * template_norm + 1e-10)
        best_idx = np.unravel_index(np.argmax(result), result.shape)
        best_score = result[best_idx]

    elif method == 'zncc':
        # 零均值归一化互相关
        template_mean = np.mean(template)
        template_centered = template - template_mean
        template_std = np.sqrt(np.sum(template_centered ** 2))

        for i in range(result.shape[0]):
            for j in range(result.shape[1]):
                patch = image[i:i+th, j:j+tw]
                patch_mean = np.mean(patch)
                patch_centered = patch - patch_mean
                patch_std = np.sqrt(np.sum(patch_centered ** 2))
                result[i, j] = np.sum(patch_centered * template_centered) / (patch_std * template_std + 1e-10)
        best_idx = np.unravel_index(np.argmax(result), result.shape)
        best_score = result[best_idx]

    else:
        raise ValueError(f"Unknown method: {method}")

    return result, (best_idx[1], best_idx[0]), best_score


def sliding_window(image: np.ndarray, window_size: Tuple[int, int],
                   step_size: int = 1) -> List[Tuple[int, int, np.ndarray]]:
    """
    滑动窗口

    Args:
        image: 输入图像
        window_size: 窗口大小 (height, width)
        step_size: 步长

    Yields:
        (x, y, window) 元组
    """
    h, w = image.shape[:2]
    wh, ww = window_size

    windows = []
    for y in range(0, h - wh + 1, step_size):
        for x in range(0, w - ww + 1, step_size):
            window = image[y:y+wh, x:x+ww]
            windows.append((x, y, window))

    return windows


def image_pyramid(image: np.ndarray, scale: float = 0.5,
                  min_size: Tuple[int, int] = (30, 30)) -> List[Tuple[np.ndarray, float]]:
    """
    图像金字塔

    Args:
        image: 输入图像
        scale: 缩放因子
        min_size: 最小尺寸

    Returns:
        [(图像, 缩放比例), ...] 列表
    """
    pyramid = [(image, 1.0)]
    current = image
    current_scale = 1.0

    while True:
        new_h = int(current.shape[0] * scale)
        new_w = int(current.shape[1] * scale)

        if new_h < min_size[0] or new_w < min_size[1]:
            break

        current = _resize(current, (new_h, new_w))
        current_scale *= scale
        pyramid.append((current, current_scale))

    return pyramid


def non_max_suppression(boxes: np.ndarray, scores: np.ndarray,
                        threshold: float = 0.5) -> np.ndarray:
    """
    非极大值抑制 (NMS)

    Args:
        boxes: 边界框数组 (N, 4)，格式为 [x1, y1, x2, y2]
        scores: 置信度分数 (N,)
        threshold: IoU 阈值

    Returns:
        保留的边界框索引

    Examples:
        >>> boxes = np.array([[10, 10, 50, 50], [12, 12, 52, 52], [100, 100, 150, 150]])
        >>> scores = np.array([0.9, 0.8, 0.7])
        >>> keep = non_max_suppression(boxes, scores, 0.5)
    """
    if len(boxes) == 0:
        return np.array([], dtype=int)

    x1 = boxes[:, 0]
    y1 = boxes[:, 1]
    x2 = boxes[:, 2]
    y2 = boxes[:, 3]

    areas = (x2 - x1 + 1) * (y2 - y1 + 1)
    order = scores.argsort()[::-1]

    keep = []
    while order.size > 0:
        i = order[0]
        keep.append(i)

        # 计算 IoU
        xx1 = np.maximum(x1[i], x1[order[1:]])
        yy1 = np.maximum(y1[i], y1[order[1:]])
        xx2 = np.minimum(x2[i], x2[order[1:]])
        yy2 = np.minimum(y2[i], y2[order[1:]])

        w = np.maximum(0, xx2 - xx1 + 1)
        h = np.maximum(0, yy2 - yy1 + 1)
        intersection = w * h

        iou = intersection / (areas[i] + areas[order[1:]] - intersection)

        # 保留 IoU 小于阈值的框
        inds = np.where(iou <= threshold)[0]
        order = order[inds + 1]

    return np.array(keep)


def compute_iou(box1: np.ndarray, box2: np.ndarray) -> float:
    """
    计算两个边界框的 IoU

    Args:
        box1: 边界框 [x1, y1, x2, y2]
        box2: 边界框 [x1, y1, x2, y2]

    Returns:
        IoU 值
    """
    x1 = max(box1[0], box2[0])
    y1 = max(box1[1], box2[1])
    x2 = min(box1[2], box2[2])
    y2 = min(box1[3], box2[3])

    intersection = max(0, x2 - x1) * max(0, y2 - y1)

    area1 = (box1[2] - box1[0]) * (box1[3] - box1[1])
    area2 = (box2[2] - box2[0]) * (box2[3] - box2[1])

    union = area1 + area2 - intersection

    return intersection / (union + 1e-10)


def selective_search(image: np.ndarray, scale: float = 500,
                     sigma: float = 0.8, min_size: int = 20) -> np.ndarray:
    """
    选择性搜索（简化版）

    Args:
        image: 输入图像
        scale: 分割尺度
        sigma: 高斯模糊参数
        min_size: 最小区域大小

    Returns:
        候选区域数组 (N, 4)，格式为 [x1, y1, x2, y2]
    """
    h, w = image.shape[:2]

    # 简化实现：使用网格采样
    regions = []
    sizes = [32, 64, 128, 256]
    aspect_ratios = [0.5, 1.0, 2.0]

    for size in sizes:
        for ar in aspect_ratios:
            box_w = int(size * np.sqrt(ar))
            box_h = int(size / np.sqrt(ar))

            for y in range(0, h - box_h, box_h // 2):
                for x in range(0, w - box_w, box_w // 2):
                    regions.append([x, y, x + box_w, y + box_h])

    return np.array(regions)


class BoundingBox:
    """边界框类"""

    def __init__(self, x1: int, y1: int, x2: int, y2: int,
                 label: Optional[str] = None, score: float = 1.0):
        self.x1 = x1
        self.y1 = y1
        self.x2 = x2
        self.y2 = y2
        self.label = label
        self.score = score

    @property
    def width(self) -> int:
        return self.x2 - self.x1

    @property
    def height(self) -> int:
        return self.y2 - self.y1

    @property
    def area(self) -> int:
        return self.width * self.height

    @property
    def center(self) -> Tuple[float, float]:
        return (self.x1 + self.x2) / 2, (self.y1 + self.y2) / 2

    def iou(self, other: 'BoundingBox') -> float:
        return compute_iou(
            np.array([self.x1, self.y1, self.x2, self.y2]),
            np.array([other.x1, other.y1, other.x2, other.y2])
        )

    def to_array(self) -> np.ndarray:
        return np.array([self.x1, self.y1, self.x2, self.y2])

    @classmethod
    def from_array(cls, arr: np.ndarray, label: Optional[str] = None,
                   score: float = 1.0) -> 'BoundingBox':
        return cls(int(arr[0]), int(arr[1]), int(arr[2]), int(arr[3]), label, score)


class ObjectTracker:
    """简单目标跟踪器（基于模板匹配）"""

    def __init__(self, method: str = 'ncc'):
        self.method = method
        self.template = None
        self.bbox = None
        self.initialized = False

    def init(self, frame: np.ndarray, bbox: Tuple[int, int, int, int]) -> None:
        """
        初始化跟踪器

        Args:
            frame: 第一帧图像
            bbox: 初始边界框 (x, y, width, height)
        """
        x, y, w, h = bbox
        self.template = frame[y:y+h, x:x+w].copy()
        self.bbox = bbox
        self.initialized = True

    def update(self, frame: np.ndarray) -> Tuple[bool, Tuple[int, int, int, int]]:
        """
        更新跟踪

        Args:
            frame: 当前帧

        Returns:
            (成功标志, 边界框)
        """
        if not self.initialized:
            return False, (0, 0, 0, 0)

        x, y, w, h = self.bbox

        # 搜索区域
        search_margin = max(w, h)
        sx1 = max(0, x - search_margin)
        sy1 = max(0, y - search_margin)
        sx2 = min(frame.shape[1], x + w + search_margin)
        sy2 = min(frame.shape[0], y + h + search_margin)

        search_region = frame[sy1:sy2, sx1:sx2]

        # 模板匹配
        _, (mx, my), score = template_match(search_region, self.template, self.method)

        # 更新位置
        new_x = sx1 + mx
        new_y = sy1 + my

        # 更新模板
        if score > 0.5:
            self.template = frame[new_y:new_y+h, new_x:new_x+w].copy()
            self.bbox = (new_x, new_y, w, h)
            return True, self.bbox
        else:
            return False, self.bbox


class KalmanTracker:
    """卡尔曼滤波跟踪器"""

    def __init__(self):
        # 状态: [x, y, vx, vy]
        self.state = np.zeros(4)
        self.P = np.eye(4) * 1000  # 协方差矩阵

        # 状态转移矩阵
        self.F = np.array([
            [1, 0, 1, 0],
            [0, 1, 0, 1],
            [0, 0, 1, 0],
            [0, 0, 0, 1]
        ], dtype=np.float64)

        # 观测矩阵
        self.H = np.array([
            [1, 0, 0, 0],
            [0, 1, 0, 0]
        ], dtype=np.float64)

        # 过程噪声
        self.Q = np.eye(4) * 0.1

        # 观测噪声
        self.R = np.eye(2) * 1.0

        self.initialized = False

    def init(self, x: float, y: float) -> None:
        """初始化状态"""
        self.state = np.array([x, y, 0, 0])
        self.initialized = True

    def predict(self) -> np.ndarray:
        """预测下一状态"""
        self.state = self.F @ self.state
        self.P = self.F @ self.P @ self.F.T + self.Q
        return self.state[:2]

    def update(self, measurement: np.ndarray) -> np.ndarray:
        """更新状态"""
        z = np.array(measurement)

        # 卡尔曼增益
        S = self.H @ self.P @ self.H.T + self.R
        K = self.P @ self.H.T @ np.linalg.inv(S)

        # 更新状态
        y = z - self.H @ self.state
        self.state = self.state + K @ y
        self.P = (np.eye(4) - K @ self.H) @ self.P

        return self.state[:2]


def _resize(image: np.ndarray, size: Tuple[int, int]) -> np.ndarray:
    """简单图像缩放（纯 NumPy 双线性插值）"""
    new_h, new_w = size
    old_h, old_w = image.shape[:2]

    row_idx = np.linspace(0, old_h - 1, new_h)
    col_idx = np.linspace(0, old_w - 1, new_w)

    r0 = np.floor(row_idx).astype(int)
    r1 = np.minimum(r0 + 1, old_h - 1)
    c0 = np.floor(col_idx).astype(int)
    c1 = np.minimum(c0 + 1, old_w - 1)

    dr = row_idx - r0
    dc = col_idx - c0

    if image.ndim == 2:
        result = np.zeros((new_h, new_w), dtype=image.dtype)
        for i in range(new_h):
            for j in range(new_w):
                result[i, j] = (
                    (1 - dr[i]) * (1 - dc[j]) * image[r0[i], c0[j]] +
                    dr[i] * (1 - dc[j]) * image[r1[i], c0[j]] +
                    (1 - dr[i]) * dc[j] * image[r0[i], c1[j]] +
                    dr[i] * dc[j] * image[r1[i], c1[j]]
                )
    else:
        n_channels = image.shape[2]
        result = np.zeros((new_h, new_w, n_channels), dtype=image.dtype)
        for i in range(new_h):
            for j in range(new_w):
                for c in range(n_channels):
                    result[i, j, c] = (
                        (1 - dr[i]) * (1 - dc[j]) * image[r0[i], c0[j], c] +
                        dr[i] * (1 - dc[j]) * image[r1[i], c0[j], c] +
                        (1 - dr[i]) * dc[j] * image[r0[i], c1[j], c] +
                        dr[i] * dc[j] * image[r1[i], c1[j], c]
                    )
    return result
