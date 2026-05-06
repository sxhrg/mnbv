"""
HaLa 深度学习 - 工具函数

提供数据处理和辅助功能。
"""

from typing import Union, Optional, Tuple, List, Iterator
import numpy as np


def one_hot(labels: np.ndarray, num_classes: Optional[int] = None) -> np.ndarray:
    """
    将标签转换为 one-hot 编码

    Args:
        labels: 类别标签 (整数)
        num_classes: 类别数量

    Returns:
        one-hot 编码矩阵

    Examples:
        >>> one_hot([0, 1, 2], 3)
        array([[1, 0, 0],
               [0, 1, 0],
               [0, 0, 1]])
    """
    labels = np.asarray(labels).astype(int)
    if num_classes is None:
        num_classes = labels.max() + 1

    result = np.zeros((len(labels), num_classes))
    result[np.arange(len(labels)), labels] = 1
    return result


def to_categorical(y: np.ndarray, num_classes: Optional[int] = None) -> np.ndarray:
    """one_hot 的别名"""
    return one_hot(y, num_classes)


def normalize(x: np.ndarray, axis: int = -1, eps: float = 1e-8) -> np.ndarray:
    """
    L2 归一化

    Args:
        x: 输入数组
        axis: 归一化轴
        eps: 数值稳定性

    Returns:
        归一化后的数组
    """
    norm = np.linalg.norm(x, axis=axis, keepdims=True)
    return x / (norm + eps)


def standardize(x: np.ndarray, axis: int = 0, eps: float = 1e-8) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    标准化（零均值，单位方差）

    Args:
        x: 输入数组
        axis: 计算统计量的轴
        eps: 数值稳定性

    Returns:
        (标准化数据, 均值, 标准差)
    """
    mean = np.mean(x, axis=axis, keepdims=True)
    std = np.std(x, axis=axis, keepdims=True)
    return (x - mean) / (std + eps), mean.squeeze(), std.squeeze()


def train_test_split(*arrays, test_size: float = 0.2,
                     random_state: Optional[int] = None,
                     shuffle: bool = True) -> List[np.ndarray]:
    """
    划分训练集和测试集

    Args:
        *arrays: 要划分的数组
        test_size: 测试集比例
        random_state: 随机种子
        shuffle: 是否打乱

    Returns:
        划分后的数组列表 [train_1, test_1, train_2, test_2, ...]

    Examples:
        >>> X_train, X_test, y_train, y_test = train_test_split(X, y, test_size=0.2)
    """
    if random_state is not None:
        np.random.seed(random_state)

    n_samples = len(arrays[0])
    n_test = int(n_samples * test_size)

    if shuffle:
        indices = np.random.permutation(n_samples)
    else:
        indices = np.arange(n_samples)

    test_indices = indices[:n_test]
    train_indices = indices[n_test:]

    result = []
    for arr in arrays:
        arr = np.asarray(arr)
        result.append(arr[train_indices])
        result.append(arr[test_indices])

    return result


class Dataset:
    """数据集基类"""

    def __init__(self, x: np.ndarray, y: Optional[np.ndarray] = None):
        self.x = np.asarray(x)
        self.y = np.asarray(y) if y is not None else None

    def __len__(self) -> int:
        return len(self.x)

    def __getitem__(self, idx: int) -> Tuple:
        if self.y is not None:
            return self.x[idx], self.y[idx]
        return self.x[idx],


class DataLoader:
    """数据加载器"""

    def __init__(self, dataset: Union[Dataset, Tuple[np.ndarray, ...]],
                 batch_size: int = 32, shuffle: bool = True,
                 drop_last: bool = False):
        """
        Args:
            dataset: 数据集或 (x, y) 元组
            batch_size: 批大小
            shuffle: 是否打乱
            drop_last: 是否丢弃最后不完整的批次
        """
        if isinstance(dataset, Dataset):
            self.dataset = dataset
        else:
            self.dataset = Dataset(*dataset)

        self.batch_size = batch_size
        self.shuffle = shuffle
        self.drop_last = drop_last

    def __len__(self) -> int:
        n = len(self.dataset)
        if self.drop_last:
            return n // self.batch_size
        return (n + self.batch_size - 1) // self.batch_size

    def __iter__(self) -> Iterator:
        n = len(self.dataset)
        indices = np.random.permutation(n) if self.shuffle else np.arange(n)

        for start in range(0, n, self.batch_size):
            end = start + self.batch_size
            if end > n and self.drop_last:
                break

            batch_indices = indices[start:min(end, n)]
            batch = [self.dataset[i] for i in batch_indices]

            # 转换为批次格式
            if self.dataset.y is not None:
                x_batch = np.stack([b[0] for b in batch])
                y_batch = np.stack([b[1] for b in batch])
                yield x_batch, y_batch
            else:
                x_batch = np.stack([b[0] for b in batch])
                yield x_batch,


# 数据增强
def random_flip_horizontal(x: np.ndarray, p: float = 0.5) -> np.ndarray:
    """随机水平翻转"""
    if np.random.random() < p:
        return x[..., ::-1, :]
    return x


def random_flip_vertical(x: np.ndarray, p: float = 0.5) -> np.ndarray:
    """随机垂直翻转"""
    if np.random.random() < p:
        return x[..., ::-1, :, :]
    return x


def random_rotation(x: np.ndarray, max_angle: float = 15) -> np.ndarray:
    """随机旋转（简化版，仅支持 90 度倍数）"""
    k = np.random.randint(0, 4)
    return np.rot90(x, k, axes=(-3, -2))


def random_crop(x: np.ndarray, crop_size: Tuple[int, int]) -> np.ndarray:
    """随机裁剪"""
    h, w = x.shape[-3:-1]
    ch, cw = crop_size

    if h <= ch or w <= cw:
        return x

    top = np.random.randint(0, h - ch)
    left = np.random.randint(0, w - cw)

    return x[..., top:top+ch, left:left+cw, :]


def add_noise(x: np.ndarray, std: float = 0.1) -> np.ndarray:
    """添加高斯噪声"""
    noise = np.random.randn(*x.shape) * std
    return x + noise


# 权重初始化
def glorot_uniform(shape: Tuple, gain: float = 1.0) -> np.ndarray:
    """Glorot/Xavier 均匀初始化"""
    fan_in, fan_out = shape[0], shape[1] if len(shape) > 1 else shape[0]
    limit = gain * np.sqrt(6 / (fan_in + fan_out))
    return np.random.uniform(-limit, limit, shape)


def glorot_normal(shape: Tuple, gain: float = 1.0) -> np.ndarray:
    """Glorot/Xavier 正态初始化"""
    fan_in, fan_out = shape[0], shape[1] if len(shape) > 1 else shape[0]
    std = gain * np.sqrt(2 / (fan_in + fan_out))
    return np.random.randn(*shape) * std


def he_uniform(shape: Tuple) -> np.ndarray:
    """He 均匀初始化"""
    fan_in = shape[0]
    limit = np.sqrt(6 / fan_in)
    return np.random.uniform(-limit, limit, shape)


def he_normal(shape: Tuple) -> np.ndarray:
    """He 正态初始化"""
    fan_in = shape[0]
    std = np.sqrt(2 / fan_in)
    return np.random.randn(*shape) * std


# 评估指标
def accuracy(y_pred: np.ndarray, y_true: np.ndarray) -> float:
    """计算准确率"""
    if y_pred.ndim > 1 and y_pred.shape[1] > 1:
        pred_labels = np.argmax(y_pred, axis=1)
    else:
        pred_labels = (y_pred > 0.5).astype(int).flatten()

    if y_true.ndim > 1 and y_true.shape[1] > 1:
        true_labels = np.argmax(y_true, axis=1)
    else:
        true_labels = y_true.flatten()

    return np.mean(pred_labels == true_labels)


def precision(y_pred: np.ndarray, y_true: np.ndarray, average: str = 'binary') -> float:
    """计算精确率"""
    pred = (y_pred > 0.5).astype(int).flatten()
    true = y_true.flatten().astype(int)

    tp = np.sum((pred == 1) & (true == 1))
    fp = np.sum((pred == 1) & (true == 0))

    return tp / (tp + fp + 1e-8)


def recall(y_pred: np.ndarray, y_true: np.ndarray, average: str = 'binary') -> float:
    """计算召回率"""
    pred = (y_pred > 0.5).astype(int).flatten()
    true = y_true.flatten().astype(int)

    tp = np.sum((pred == 1) & (true == 1))
    fn = np.sum((pred == 0) & (true == 1))

    return tp / (tp + fn + 1e-8)


def f1_score(y_pred: np.ndarray, y_true: np.ndarray, average: str = 'binary') -> float:
    """计算 F1 分数"""
    p = precision(y_pred, y_true, average)
    r = recall(y_pred, y_true, average)
    return 2 * p * r / (p + r + 1e-8)


def confusion_matrix(y_pred: np.ndarray, y_true: np.ndarray,
                     num_classes: Optional[int] = None) -> np.ndarray:
    """计算混淆矩阵"""
    if y_pred.ndim > 1:
        pred = np.argmax(y_pred, axis=1)
    else:
        pred = y_pred.flatten().astype(int)

    if y_true.ndim > 1:
        true = np.argmax(y_true, axis=1)
    else:
        true = y_true.flatten().astype(int)

    if num_classes is None:
        num_classes = max(pred.max(), true.max()) + 1

    cm = np.zeros((num_classes, num_classes), dtype=int)
    for p, t in zip(pred, true):
        cm[t, p] += 1

    return cm
