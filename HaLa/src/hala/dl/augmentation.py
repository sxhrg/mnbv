"""
HaLa 深度学习 - 数据增强

提供丰富的图像数据增强操作，用于训练数据扩充和模型泛化能力提升。
所有操作基于纯 numpy 实现，不依赖 PIL、OpenCV 等外部图像库。

包含:
- 几何变换: 随机裁剪、中心裁剪、翻转、旋转
- 颜色变换: 亮度、对比度调整
- 噪声注入: 高斯噪声、椒盐噪声
- 遮挡增强: Cutout、随机擦除
- 混合增强: Mixup、CutMix
- 标准化: 均值/标准差归一化
- 组合工具: Compose、RandomApply

图像格式约定:
- 单张图像: (H, W) 灰度图 或 (H, W, C) 彩色图
- 批量图像: (N, H, W) 或 (N, H, W, C) 或 (N, C, H, W)
"""

import numpy as np
from typing import Optional, Tuple, List, Callable, Union


def _is_channels_first_image(image: np.ndarray) -> bool:
    return (
        image.ndim == 3
        and image.shape[0] <= 4
        and image.shape[1] > 4
        and image.shape[2] > 4
    )


def _spatial_shape(image: np.ndarray) -> Tuple[int, int]:
    if image.ndim < 2:
        raise ValueError("image must have at least two dimensions")
    if _is_channels_first_image(image):
        return int(image.shape[1]), int(image.shape[2])
    return int(image.shape[0]), int(image.shape[1])


def _crop_image(
    image: np.ndarray,
    *,
    top: int,
    left: int,
    crop_h: int,
    crop_w: int,
) -> np.ndarray:
    if image.ndim == 2:
        return image[top:top + crop_h, left:left + crop_w]
    if _is_channels_first_image(image):
        return image[:, top:top + crop_h, left:left + crop_w]
    return image[top:top + crop_h, left:left + crop_w, ...]


# ============================================================
#  几何变换
# ============================================================

def random_crop(image: np.ndarray,
                crop_size: Union[int, Tuple[int, int]]) -> np.ndarray:
    """
    随机裁剪图像。

    从图像中随机选取一个位置，裁剪出指定大小的区域。

    Args:
        image: 输入图像，形状 (H, W) 或 (H, W, C)
        crop_size: 裁剪尺寸，整数或 (crop_h, crop_w)

    Returns:
        裁剪后的图像
    """
    if isinstance(crop_size, int):
        crop_h, crop_w = crop_size, crop_size
    else:
        crop_h, crop_w = crop_size

    H, W = _spatial_shape(image)

    if crop_h > H or crop_w > W:
        raise ValueError(
            f"裁剪尺寸 ({crop_h}, {crop_w}) 不能大于图像尺寸 ({H}, {W})")

    # 随机选择裁剪起始位置
    top = np.random.randint(0, H - crop_h + 1)
    left = np.random.randint(0, W - crop_w + 1)

    return _crop_image(image, top=top, left=left, crop_h=crop_h, crop_w=crop_w)


def center_crop(image: np.ndarray,
                crop_size: Union[int, Tuple[int, int]]) -> np.ndarray:
    """
    中心裁剪图像。

    从图像中心裁剪出指定大小的区域。

    Args:
        image: 输入图像，形状 (H, W) 或 (H, W, C)
        crop_size: 裁剪尺寸，整数或 (crop_h, crop_w)

    Returns:
        裁剪后的图像
    """
    if isinstance(crop_size, int):
        crop_h, crop_w = crop_size, crop_size
    else:
        crop_h, crop_w = crop_size

    H, W = _spatial_shape(image)

    if crop_h > H or crop_w > W:
        raise ValueError(
            f"裁剪尺寸 ({crop_h}, {crop_w}) 不能大于图像尺寸 ({H}, {W})")

    # 计算中心裁剪的起始位置
    top = (H - crop_h) // 2
    left = (W - crop_w) // 2

    return _crop_image(image, top=top, left=left, crop_h=crop_h, crop_w=crop_w)


def random_flip_horizontal(image: np.ndarray,
                           p: float = 0.5) -> np.ndarray:
    """
    随机水平翻转图像。

    Args:
        image: 输入图像，形状 (H, W) 或 (H, W, C)
        p: 翻转概率，默认 0.5

    Returns:
        可能被翻转的图像
    """
    if np.random.random() < p:
        if _is_channels_first_image(image):
            return image[:, :, ::-1].copy()
        return image[:, ::-1].copy()
    return image


def random_flip_vertical(image: np.ndarray,
                         p: float = 0.5) -> np.ndarray:
    """
    随机垂直翻转图像。

    Args:
        image: 输入图像，形状 (H, W) 或 (H, W, C)
        p: 翻转概率，默认 0.5

    Returns:
        可能被翻转的图像
    """
    if np.random.random() < p:
        if _is_channels_first_image(image):
            return image[:, ::-1, :].copy()
        return image[::-1, :].copy()
    return image


def random_rotation(image: np.ndarray,
                    max_angle: float) -> np.ndarray:
    """
    随机旋转图像（使用双线性插值）。

    在 [-max_angle, max_angle] 范围内随机选择旋转角度，
    使用双线性插值计算旋转后的像素值，超出边界的区域填充为 0。

    Args:
        image: 输入图像，形状 (H, W) 或 (H, W, C)
        max_angle: 最大旋转角度（度数）

    Returns:
        旋转后的图像
    """
    angle = np.random.uniform(-max_angle, max_angle)
    theta = np.deg2rad(angle)

    H, W = image.shape[0], image.shape[1]
    has_channels = image.ndim == 3

    # 旋转中心
    cy, cx = H / 2.0, W / 2.0

    # 旋转矩阵（逆映射：从输出坐标映射到输入坐标）
    cos_t = np.cos(theta)
    sin_t = np.sin(theta)

    # 创建输出坐标网格
    y_out, x_out = np.mgrid[0:H, 0:W]
    y_out = y_out.astype(np.float64)
    x_out = x_out.astype(np.float64)

    # 平移到中心 -> 旋转 -> 平移回来（逆变换）
    x_centered = x_out - cx
    y_centered = y_out - cy
    x_src = cos_t * x_centered + sin_t * y_centered + cx
    y_src = -sin_t * x_centered + cos_t * y_centered + cy

    # 双线性插值
    x0 = np.floor(x_src).astype(int)
    y0 = np.floor(y_src).astype(int)
    x1 = x0 + 1
    y1 = y0 + 1

    # 计算插值权重
    wx = x_src - x0
    wy = y_src - y0

    # 边界检查掩码
    valid = (x0 >= 0) & (x1 < W) & (y0 >= 0) & (y1 < H)

    # 裁剪索引到有效范围
    x0c = np.clip(x0, 0, W - 1)
    x1c = np.clip(x1, 0, W - 1)
    y0c = np.clip(y0, 0, H - 1)
    y1c = np.clip(y1, 0, H - 1)

    if has_channels:
        wx = wx[:, :, np.newaxis]
        wy = wy[:, :, np.newaxis]
        valid = valid[:, :, np.newaxis]

    # 四个邻居的加权平均
    result = (
        (1 - wx) * (1 - wy) * image[y0c, x0c] +
        wx * (1 - wy) * image[y0c, x1c] +
        (1 - wx) * wy * image[y1c, x0c] +
        wx * wy * image[y1c, x1c]
    )

    # 超出边界的区域填零
    result = result * valid

    return result.astype(image.dtype)


# ============================================================
#  颜色变换
# ============================================================

def random_brightness(image: np.ndarray,
                      factor_range: Tuple[float, float] = (0.8, 1.2)
                      ) -> np.ndarray:
    """
    随机亮度调整。

    将图像像素值乘以一个随机因子。

    Args:
        image: 输入图像
        factor_range: 亮度因子范围 (min_factor, max_factor)

    Returns:
        亮度调整后的图像
    """
    factor = np.random.uniform(factor_range[0], factor_range[1])
    result = image.astype(np.float64) * factor

    # 如果原始图像是整数类型，裁剪到有效范围
    if np.issubdtype(image.dtype, np.integer):
        info = np.iinfo(image.dtype)
        result = np.clip(result, info.min, info.max)

    return result.astype(image.dtype)


def random_contrast(image: np.ndarray,
                    factor_range: Tuple[float, float] = (0.8, 1.2)
                    ) -> np.ndarray:
    """
    随机对比度调整。

    将图像像素值向均值方向收缩或远离均值方向扩展。
    公式: result = mean + factor * (image - mean)

    Args:
        image: 输入图像
        factor_range: 对比度因子范围 (min_factor, max_factor)

    Returns:
        对比度调整后的图像
    """
    factor = np.random.uniform(factor_range[0], factor_range[1])
    mean = image.astype(np.float64).mean()
    result = mean + factor * (image.astype(np.float64) - mean)

    if np.issubdtype(image.dtype, np.integer):
        info = np.iinfo(image.dtype)
        result = np.clip(result, info.min, info.max)

    return result.astype(image.dtype)


# ============================================================
#  噪声注入
# ============================================================

def random_noise(image: np.ndarray,
                 noise_type: str = 'gaussian',
                 std: float = 0.01) -> np.ndarray:
    """
    向图像添加随机噪声。

    支持高斯噪声和椒盐噪声两种类型。

    Args:
        image: 输入图像（建议为浮点类型，值域 [0, 1]）
        noise_type: 噪声类型
            - 'gaussian': 高斯噪声
            - 'salt_pepper': 椒盐噪声
        std: 噪声强度
            - 高斯噪声: 标准差
            - 椒盐噪声: 噪声像素比例

    Returns:
        添加噪声后的图像
    """
    result = image.astype(np.float64).copy()

    if noise_type == 'gaussian':
        # 高斯噪声
        noise = np.random.normal(0, std, image.shape)
        result = result + noise

    elif noise_type == 'salt_pepper':
        # 椒盐噪声
        mask = np.random.random(image.shape[:2])
        # 盐噪声（白点）
        result[mask < std / 2] = 1.0
        # 椒噪声（黑点）
        result[mask > 1 - std / 2] = 0.0

    else:
        raise ValueError(
            f"不支持的噪声类型: {noise_type}，可选 'gaussian' 或 'salt_pepper'")

    return np.clip(result, 0.0, 1.0).astype(image.dtype)


# ============================================================
#  遮挡增强
# ============================================================

def cutout(image: np.ndarray, n_holes: int,
           hole_size: Union[int, Tuple[int, int]]) -> np.ndarray:
    """
    Cutout 数据增强。

    在图像上随机放置若干个矩形遮挡区域（填充为零），
    迫使模型关注更多的局部特征。

    Args:
        image: 输入图像，形状 (H, W) 或 (H, W, C)
        n_holes: 遮挡区域数量
        hole_size: 遮挡区域大小，整数或 (hole_h, hole_w)

    Returns:
        应用 cutout 后的图像

    References:
        DeVries & Taylor, "Improved Regularization of Convolutional
        Neural Networks with Cutout", 2017
    """
    if isinstance(hole_size, int):
        hole_h, hole_w = hole_size, hole_size
    else:
        hole_h, hole_w = hole_size

    result = image.copy()
    H, W = image.shape[0], image.shape[1]

    for _ in range(n_holes):
        # 随机选择遮挡中心
        cy = np.random.randint(0, H)
        cx = np.random.randint(0, W)

        # 计算遮挡区域边界（裁剪到图像范围内）
        y1 = max(0, cy - hole_h // 2)
        y2 = min(H, cy + hole_h // 2)
        x1 = max(0, cx - hole_w // 2)
        x2 = min(W, cx + hole_w // 2)

        result[y1:y2, x1:x2] = 0

    return result


def random_erasing(image: np.ndarray, p: float = 0.5,
                   scale: Tuple[float, float] = (0.02, 0.33),
                   ratio: Tuple[float, float] = (0.3, 3.3),
                   value: float = 0.0) -> np.ndarray:
    """
    随机擦除 (Random Erasing)。

    以概率 p 在图像上随机选择一个矩形区域并填充指定值。
    擦除区域的面积和宽高比在指定范围内随机采样。

    Args:
        image: 输入图像，形状 (H, W) 或 (H, W, C)
        p: 执行擦除的概率，默认 0.5
        scale: 擦除区域面积占图像面积的比例范围
        ratio: 擦除区域宽高比范围
        value: 填充值，默认 0.0

    Returns:
        可能被擦除的图像

    References:
        Zhong et al., "Random Erasing Data Augmentation", 2020
    """
    if np.random.random() > p:
        return image

    result = image.copy()
    H, W = image.shape[0], image.shape[1]
    area = H * W

    # 尝试多次找到合适的擦除区域
    for _ in range(100):
        target_area = np.random.uniform(scale[0], scale[1]) * area
        aspect_ratio = np.exp(
            np.random.uniform(np.log(ratio[0]), np.log(ratio[1])))

        erase_h = int(np.sqrt(target_area / aspect_ratio))
        erase_w = int(np.sqrt(target_area * aspect_ratio))

        if erase_h < H and erase_w < W:
            top = np.random.randint(0, H - erase_h)
            left = np.random.randint(0, W - erase_w)
            result[top:top + erase_h, left:left + erase_w] = value
            break

    return result


# ============================================================
#  混合增强
# ============================================================

def mixup(x1: np.ndarray, y1: np.ndarray,
          x2: np.ndarray, y2: np.ndarray,
          alpha: float = 0.2) -> Tuple[np.ndarray, np.ndarray, float]:
    """
    Mixup 数据增强。

    将两个样本及其标签按随机比例线性混合，
    生成虚拟训练样本，提升模型泛化能力。

    混合公式:
        x_mixed = lam * x1 + (1 - lam) * x2
        y_mixed = lam * y1 + (1 - lam) * y2
    其中 lam ~ Beta(alpha, alpha)

    Args:
        x1: 第一组输入数据
        y1: 第一组标签（建议使用 one-hot 或软标签）
        x2: 第二组输入数据
        y2: 第二组标签
        alpha: Beta 分布参数，默认 0.2。越大混合越强

    Returns:
        (mixed_x, mixed_y) 混合后的数据和标签

    References:
        Zhang et al., "mixup: Beyond Empirical Risk Minimization", 2018
    """
    if alpha > 0:
        lam = np.random.beta(alpha, alpha)
    else:
        lam = 1.0

    mixed_x = lam * x1.astype(np.float64) + (1 - lam) * x2.astype(np.float64)
    mixed_y = lam * y1.astype(np.float64) + (1 - lam) * y2.astype(np.float64)

    return mixed_x, mixed_y, float(lam)


def cutmix(x1: np.ndarray, y1: np.ndarray,
           x2: np.ndarray, y2: np.ndarray,
           alpha: float = 1.0) -> Tuple[np.ndarray, np.ndarray]:
    """
    CutMix 数据增强。

    从第二张图像中裁剪一个矩形区域粘贴到第一张图像上，
    标签按面积比例混合。结合了 Cutout 和 Mixup 的优点。

    Args:
        x1: 第一组输入图像，形状 (N, H, W, C) 或 (N, H, W)
        y1: 第一组标签
        x2: 第二组输入图像
        y2: 第二组标签
        alpha: Beta 分布参数，默认 1.0

    Returns:
        (mixed_x, mixed_y) 混合后的数据和标签

    References:
        Yun et al., "CutMix: Regularization Strategy to Train Strong
        Classifiers with Localizable Features", 2019
    """
    if alpha > 0:
        lam = np.random.beta(alpha, alpha)
    else:
        lam = 1.0

    result_x = x1.copy().astype(np.float64)
    H, W = x1.shape[1], x1.shape[2]

    # 根据 lam 计算裁剪区域大小
    cut_ratio = np.sqrt(1.0 - lam)
    cut_h = int(H * cut_ratio)
    cut_w = int(W * cut_ratio)

    # 随机选择裁剪中心
    cy = np.random.randint(0, H)
    cx = np.random.randint(0, W)

    # 计算裁剪边界
    y1_coord = max(0, cy - cut_h // 2)
    y2_coord = min(H, cy + cut_h // 2)
    x1_coord = max(0, cx - cut_w // 2)
    x2_coord = min(W, cx + cut_w // 2)

    # 将 x2 的对应区域粘贴到 x1 上
    result_x[:, y1_coord:y2_coord, x1_coord:x2_coord] = \
        x2[:, y1_coord:y2_coord, x1_coord:x2_coord].astype(np.float64)

    # 根据实际裁剪面积计算混合比例
    actual_lam = 1.0 - (
        (y2_coord - y1_coord) * (x2_coord - x1_coord) / (H * W))

    # 标签按面积比例混合
    mixed_y = (actual_lam * y1.astype(np.float64) +
               (1 - actual_lam) * y2.astype(np.float64))

    return result_x.astype(x1.dtype), mixed_y.astype(y1.dtype)


# ============================================================
#  标准化
# ============================================================

def normalize(image: np.ndarray, mean: Union[float, np.ndarray],
              std: Union[float, np.ndarray]) -> np.ndarray:
    """
    图像标准化。

    对图像进行均值-标准差归一化: (image - mean) / std

    Args:
        image: 输入图像
        mean: 均值，标量或与通道数匹配的数组
        std: 标准差，标量或与通道数匹配的数组

    Returns:
        标准化后的图像

    Examples:
        >>> # ImageNet 标准化
        >>> img_norm = normalize(img, mean=[0.485, 0.456, 0.406],
        ...                      std=[0.229, 0.224, 0.225])
    """
    mean = np.asarray(mean, dtype=np.float64)
    std = np.asarray(std, dtype=np.float64)

    # 如果是多通道图像且 mean/std 是向量，调整形状以便广播
    if image.ndim == 3 and mean.ndim == 1:
        mean = mean.reshape(1, 1, -1)
        std = std.reshape(1, 1, -1)

    result = (image.astype(np.float64) - mean) / (std + 1e-8)
    return result.astype(np.float32)


def denormalize(image: np.ndarray, mean: Union[float, np.ndarray],
                std: Union[float, np.ndarray]) -> np.ndarray:
    """
    反标准化，恢复原始像素值。

    公式: result = image * std + mean

    Args:
        image: 标准化后的图像
        mean: 标准化时使用的均值
        std: 标准化时使用的标准差

    Returns:
        反标准化后的图像
    """
    mean = np.asarray(mean, dtype=np.float64)
    std = np.asarray(std, dtype=np.float64)

    if image.ndim == 3 and mean.ndim == 1:
        mean = mean.reshape(1, 1, -1)
        std = std.reshape(1, 1, -1)

    result = image.astype(np.float64) * std + mean
    return result.astype(np.float32)


# ============================================================
#  组合工具
# ============================================================

class Compose:
    """
    组合多个数据增强操作，按顺序依次执行。

    Args:
        transforms: 增强操作列表，每个元素为可调用对象

    Examples:
        >>> transform = Compose([
        ...     lambda img: random_flip_horizontal(img, p=0.5),
        ...     lambda img: random_crop(img, crop_size=28),
        ...     lambda img: normalize(img, mean=0.5, std=0.5),
        ... ])
        >>> augmented = transform(image)
    """

    def __init__(self, transforms: List[Callable]):
        """
        初始化组合增强。

        Args:
            transforms: 增强操作列表
        """
        self.transforms = transforms

    def __call__(self, image: np.ndarray) -> np.ndarray:
        """
        依次应用所有增强操作。

        Args:
            image: 输入图像

        Returns:
            增强后的图像
        """
        result = image
        for t in self.transforms:
            result = t(result)
        return result

    def __repr__(self) -> str:
        lines = [self.__class__.__name__ + '(']
        for t in self.transforms:
            name = getattr(t, '__name__', t.__class__.__name__)
            lines.append(f'    {name},')
        lines.append(')')
        return '\n'.join(lines)


class RandomApply:
    """
    以指定概率随机应用增强操作。

    Args:
        transform: 增强操作（可调用对象）
        p: 应用概率，默认 0.5

    Examples:
        >>> aug = RandomApply(
        ...     lambda img: random_rotation(img, max_angle=15),
        ...     p=0.3
        ... )
        >>> result = aug(image)  # 30% 概率旋转
    """

    def __init__(self, transform: Callable, p: float = 0.5):
        """
        初始化随机应用增强。

        Args:
            transform: 增强操作
            p: 应用概率
        """
        self.transform = transform
        self.p = p

    def __call__(self, image: np.ndarray) -> np.ndarray:
        """
        以概率 p 应用增强操作。

        Args:
            image: 输入图像

        Returns:
            可能被增强的图像
        """
        if np.random.random() < self.p:
            return self.transform(image)
        return image

    def __repr__(self) -> str:
        name = getattr(self.transform, '__name__',
                       self.transform.__class__.__name__)
        return f"RandomApply({name}, p={self.p})"


class RandomChoice:
    """
    从多个增强操作中随机选择一个执行。

    Args:
        transforms: 增强操作列表

    Examples:
        >>> aug = RandomChoice([
        ...     lambda img: random_flip_horizontal(img),
        ...     lambda img: random_rotation(img, 10),
        ...     lambda img: random_brightness(img, (0.8, 1.2)),
        ... ])
        >>> result = aug(image)  # 随机选择一个操作
    """

    def __init__(self, transforms: List[Callable]):
        """
        初始化随机选择增强。

        Args:
            transforms: 增强操作列表
        """
        self.transforms = transforms

    def __call__(self, image: np.ndarray) -> np.ndarray:
        """
        随机选择一个增强操作并应用。

        Args:
            image: 输入图像

        Returns:
            增强后的图像
        """
        idx = np.random.randint(0, len(self.transforms))
        return self.transforms[idx](image)


# ============================================================
#  导出
# ============================================================

__all__ = [
    # 几何变换
    'random_crop', 'center_crop',
    'random_flip_horizontal', 'random_flip_vertical',
    'random_rotation',
    # 颜色变换
    'random_brightness', 'random_contrast',
    # 噪声注入
    'random_noise',
    # 遮挡增强
    'cutout', 'random_erasing',
    # 混合增强
    'mixup', 'cutmix',
    # 标准化
    'normalize', 'denormalize',
    # 组合工具
    'Compose', 'RandomApply', 'RandomChoice',
]
