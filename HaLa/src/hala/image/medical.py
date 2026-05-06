"""
HaLa 图像处理 - 医学图像处理

提供窗宽窗位、区域生长、活动轮廓、CLAHE 等医学图像处理功能。纯 NumPy 实现。
"""

import numpy as np
from typing import Optional, Tuple, List
from collections import deque


# ============ CT 图像处理 ============

def window_level(image: np.ndarray, window: float, level: float) -> np.ndarray:
    """
    窗宽窗位调整（CT 图像显示）

    参数
    ----
    image : ndarray — HU 值图像
    window : float — 窗宽
    level : float — 窗位

    返回
    ----
    output : ndarray — 归一化到 [0, 1] 的图像
    """
    low = level - window / 2
    high = level + window / 2
    output = np.clip((image - low) / (high - low), 0.0, 1.0)
    return output


def hounsfield_to_density(hu_values: np.ndarray) -> np.ndarray:
    """HU 值转密度 (g/cm³)"""
    return (hu_values / 1000.0 + 1.0) * 1.0  # 水的密度为基准


def dicom_normalize(image: np.ndarray, bits: int = 16) -> np.ndarray:
    """DICOM 图像归一化到 [0, 1]"""
    max_val = 2 ** bits - 1
    return np.clip(image.astype(float) / max_val, 0.0, 1.0)


# ============ 阈值分割 ============

def otsu_threshold(image: np.ndarray) -> Tuple[float, np.ndarray]:
    """
    Otsu 自动阈值分割

    参数
    ----
    image : ndarray — 灰度图像 [0, 1] 或 [0, 255]

    返回
    ----
    threshold : float — 最优阈值
    binary : ndarray — 二值图像
    """
    if image.max() <= 1.0:
        img = (image * 255).astype(np.uint8)
    else:
        img = image.astype(np.uint8)

    hist = np.zeros(256)
    for val in img.ravel():
        hist[val] += 1
    hist = hist / hist.sum()

    best_thresh = 0
    best_var = 0

    for t in range(1, 255):
        w0 = hist[:t].sum()
        w1 = hist[t:].sum()
        if w0 == 0 or w1 == 0:
            continue

        mu0 = np.sum(np.arange(t) * hist[:t]) / w0
        mu1 = np.sum(np.arange(t, 256) * hist[t:]) / w1

        var_between = w0 * w1 * (mu0 - mu1) ** 2
        if var_between > best_var:
            best_var = var_between
            best_thresh = t

    threshold = best_thresh / 255.0 if image.max() <= 1.0 else best_thresh
    binary = (image > threshold).astype(np.float64)
    return threshold, binary


def adaptive_threshold(image: np.ndarray, block_size: int = 11,
                       C: float = 2.0) -> np.ndarray:
    """
    自适应阈值分割

    参数
    ----
    image : ndarray — 灰度图像
    block_size : int — 局部块大小（奇数）
    C : float — 常数偏移

    返回
    ----
    binary : ndarray — 二值图像
    """
    if block_size % 2 == 0:
        block_size += 1

    h, w = image.shape
    pad = block_size // 2
    padded = np.pad(image, pad, mode='reflect')

    # 积分图加速局部均值
    integral = np.pad(padded.astype(np.float64), ((1, 0), (1, 0)), mode='constant')
    integral = np.cumsum(np.cumsum(integral, axis=0), axis=1)

    binary = np.zeros_like(image)
    for i in range(h):
        for j in range(w):
            y1, x1 = i, j
            y2, x2 = i + block_size - 1, j + block_size - 1
            area = block_size * block_size
            local_sum = (
                integral[y2 + 1, x2 + 1]
                - integral[y1, x2 + 1]
                - integral[y2 + 1, x1]
                + integral[y1, x1]
            )
            local_mean = local_sum / area
            binary[i, j] = 1.0 if image[i, j] > local_mean - C else 0.0

    return binary


# ============ 区域分割 ============

def region_growing(image: np.ndarray, seed: Tuple[int, int],
                   threshold: float = 0.1) -> np.ndarray:
    """
    区域生长分割

    参数
    ----
    image : ndarray — 灰度图像
    seed : tuple (row, col) — 种子点
    threshold : float — 生长阈值

    返回
    ----
    mask : ndarray — 分割掩码
    """
    h, w = image.shape
    mask = np.zeros((h, w), dtype=bool)
    seed_val = image[seed[0], seed[1]]

    queue = deque([seed])
    mask[seed[0], seed[1]] = True

    neighbors = [(-1, 0), (1, 0), (0, -1), (0, 1),
                 (-1, -1), (-1, 1), (1, -1), (1, 1)]

    while queue:
        r, c = queue.popleft()
        for dr, dc in neighbors:
            nr, nc = r + dr, c + dc
            if 0 <= nr < h and 0 <= nc < w and not mask[nr, nc]:
                if abs(float(image[nr, nc]) - float(seed_val)) < threshold:
                    mask[nr, nc] = True
                    queue.append((nr, nc))

    return mask.astype(np.float64)


def watershed_simple(image: np.ndarray, markers: np.ndarray = None) -> np.ndarray:
    """
    简化分水岭分割

    参数
    ----
    image : ndarray — 灰度图像（通常是梯度图）
    markers : ndarray, optional — 标记图像

    返回
    ----
    labels : ndarray — 分割标签
    """
    h, w = image.shape

    if markers is None:
        # 自动生成标记：局部最小值
        markers = np.zeros((h, w), dtype=int)
        label = 1
        for i in range(1, h - 1):
            for j in range(1, w - 1):
                patch = image[i-1:i+2, j-1:j+2]
                if image[i, j] == patch.min():
                    markers[i, j] = label
                    label += 1

    labels = markers.copy()
    # 按像素值排序
    sorted_idx = np.argsort(image.ravel())

    neighbors = [(-1, 0), (1, 0), (0, -1), (0, 1)]

    for idx in sorted_idx:
        r, c = divmod(idx, w)
        if labels[r, c] != 0:
            continue

        neighbor_labels = set()
        for dr, dc in neighbors:
            nr, nc = r + dr, c + dc
            if 0 <= nr < h and 0 <= nc < w and labels[nr, nc] > 0:
                neighbor_labels.add(labels[nr, nc])

        if len(neighbor_labels) == 1:
            labels[r, c] = neighbor_labels.pop()
        elif len(neighbor_labels) > 1:
            labels[r, c] = -1  # 分水岭线

    return labels


# ============ 活动轮廓 ============

def active_contour(image: np.ndarray, init_contour: np.ndarray,
                   alpha: float = 0.01, beta: float = 0.1,
                   gamma: float = 0.01, n_iter: int = 100) -> np.ndarray:
    """
    活动轮廓模型 (Snake)

    参数
    ----
    image : ndarray — 灰度图像
    init_contour : ndarray (N, 2) — 初始轮廓点 [row, col]
    alpha : float — 弹性能量权重
    beta : float — 弯曲能量权重
    gamma : float — 步长
    n_iter : int — 迭代次数

    返回
    ----
    contour : ndarray (N, 2) — 最终轮廓
    """
    contour = init_contour.astype(float).copy()
    N = len(contour)
    h, w = image.shape

    # 计算图像梯度（外力）
    gy = np.zeros_like(image)
    gx = np.zeros_like(image)
    gy[1:-1, :] = (image[2:, :] - image[:-2, :]) / 2
    gx[:, 1:-1] = (image[:, 2:] - image[:, :-2]) / 2
    grad_mag = -(gx ** 2 + gy ** 2)  # 负梯度幅值作为外力

    # 构建内力矩阵
    a = gamma * (2 * alpha + 6 * beta) + 1
    b = gamma * (-alpha - 4 * beta)
    c = gamma * beta

    A = np.zeros((N, N))
    for i in range(N):
        A[i, i] = a
        A[i, (i + 1) % N] = b
        A[i, (i - 1) % N] = b
        A[i, (i + 2) % N] = c
        A[i, (i - 2) % N] = c

    A_inv = np.linalg.inv(A)

    for _ in range(n_iter):
        # 外力（双线性插值）
        fx = np.zeros(N)
        fy = np.zeros(N)
        for i in range(N):
            r, c_coord = contour[i]
            ri, ci = int(np.clip(r, 0, h - 2)), int(np.clip(c_coord, 0, w - 2))
            # 梯度力
            fy[i] = grad_mag[ri, ci] if 0 <= ri < h and 0 <= ci < w else 0
            fx[i] = fy[i]

        # 更新轮廓
        contour[:, 0] = A_inv @ (contour[:, 0] + gamma * fy)
        contour[:, 1] = A_inv @ (contour[:, 1] + gamma * fx)

        # 边界约束
        contour[:, 0] = np.clip(contour[:, 0], 0, h - 1)
        contour[:, 1] = np.clip(contour[:, 1], 0, w - 1)

    return contour


# ============ 图像增强 ============

def histogram_equalization(image: np.ndarray) -> np.ndarray:
    """直方图均衡化"""
    if image.max() <= 1.0:
        img = (image * 255).astype(np.uint8)
        scale = True
    else:
        img = image.astype(np.uint8)
        scale = False

    hist = np.zeros(256)
    for v in img.ravel():
        hist[v] += 1

    cdf = np.cumsum(hist)
    cdf_min = cdf[cdf > 0].min()
    total = img.size

    lut = np.zeros(256)
    for i in range(256):
        lut[i] = round((cdf[i] - cdf_min) / (total - cdf_min) * 255)

    result = lut[img]
    return result / 255.0 if scale else result


def clahe(image: np.ndarray, clip_limit: float = 2.0,
          grid_size: Tuple[int, int] = (8, 8)) -> np.ndarray:
    """
    对比度受限自适应直方图均衡化 (CLAHE)

    参数
    ----
    image : ndarray — 灰度图像
    clip_limit : float — 裁剪限制
    grid_size : tuple — 网格大小

    返回
    ----
    output : ndarray — 增强后的图像
    """
    if image.max() <= 1.0:
        img = (image * 255).astype(np.uint8)
        scale = True
    else:
        img = image.astype(np.uint8)
        scale = False

    h, w = img.shape
    gh, gw = grid_size
    tile_h = h // gh
    tile_w = w // gw

    # 对每个块做直方图均衡化（带裁剪）
    result = np.zeros_like(img, dtype=float)

    for i in range(gh):
        for j in range(gw):
            r0, r1 = i * tile_h, min((i + 1) * tile_h, h)
            c0, c1 = j * tile_w, min((j + 1) * tile_w, w)
            tile = img[r0:r1, c0:c1]

            # 计算直方图
            hist = np.zeros(256)
            for v in tile.ravel():
                hist[v] += 1

            # 裁剪
            clip_val = clip_limit * tile.size / 256
            excess = np.sum(np.maximum(hist - clip_val, 0))
            hist = np.minimum(hist, clip_val)
            hist += excess / 256

            # CDF
            cdf = np.cumsum(hist)
            cdf_min = cdf[cdf > 0].min() if np.any(cdf > 0) else 0
            total = cdf[-1]

            if total > cdf_min:
                lut = np.round((cdf - cdf_min) / (total - cdf_min) * 255)
            else:
                lut = np.arange(256)

            result[r0:r1, c0:c1] = lut[tile]

    return result / 255.0 if scale else result


# ============ 滤波 ============

def gaussian_filter_2d(image: np.ndarray, sigma: float = 1.0) -> np.ndarray:
    """2D 高斯滤波"""
    size = int(6 * sigma + 1)
    if size % 2 == 0:
        size += 1
    half = size // 2

    # 高斯核
    x = np.arange(-half, half + 1)
    kernel_1d = np.exp(-x ** 2 / (2 * sigma ** 2))
    kernel_1d /= kernel_1d.sum()

    # 可分离卷积
    padded = np.pad(image, half, mode='reflect')
    temp = np.zeros_like(padded)
    for i in range(image.shape[0]):
        for j in range(padded.shape[1]):
            temp[i + half, j] = np.sum(padded[i:i + size, j] * kernel_1d)

    result = np.zeros_like(image)
    for i in range(image.shape[0]):
        for j in range(image.shape[1]):
            result[i, j] = np.sum(temp[i + half, j:j + size] * kernel_1d)

    return result


def median_filter_2d(image: np.ndarray, size: int = 3) -> np.ndarray:
    """2D 中值滤波"""
    half = size // 2
    padded = np.pad(image, half, mode='reflect')
    result = np.zeros_like(image)
    h, w = image.shape

    for i in range(h):
        for j in range(w):
            patch = padded[i:i + size, j:j + size]
            result[i, j] = np.median(patch)

    return result


def unsharp_mask(image: np.ndarray, sigma: float = 1.0,
                 amount: float = 1.0) -> np.ndarray:
    """非锐化掩模"""
    blurred = gaussian_filter_2d(image, sigma)
    return np.clip(image + amount * (image - blurred), 0, 1)


# ============ 血管增强 ============

def frangi_filter(image: np.ndarray, sigmas: Tuple = (1, 2, 4),
                  beta1: float = 0.5, beta2: float = 15.0) -> np.ndarray:
    """
    Frangi 血管增强滤波器

    基于 Hessian 矩阵特征值的血管检测。

    参数
    ----
    image : ndarray — 灰度图像
    sigmas : tuple — 多尺度 sigma 值
    beta1, beta2 : float — Frangi 参数

    返回
    ----
    vesselness : ndarray — 血管响应图
    """
    h, w = image.shape
    vesselness = np.zeros((h, w))

    for sigma in sigmas:
        # 高斯平滑
        smoothed = gaussian_filter_2d(image, sigma)

        # Hessian 矩阵（二阶导数）
        Ixx = np.zeros((h, w))
        Iyy = np.zeros((h, w))
        Ixy = np.zeros((h, w))

        for i in range(1, h - 1):
            for j in range(1, w - 1):
                Ixx[i, j] = smoothed[i, j+1] - 2*smoothed[i, j] + smoothed[i, j-1]
                Iyy[i, j] = smoothed[i+1, j] - 2*smoothed[i, j] + smoothed[i-1, j]
                Ixy[i, j] = (smoothed[i+1, j+1] - smoothed[i+1, j-1]
                             - smoothed[i-1, j+1] + smoothed[i-1, j-1]) / 4

        # 尺度归一化
        Ixx *= sigma ** 2
        Iyy *= sigma ** 2
        Ixy *= sigma ** 2

        # 特征值
        for i in range(1, h - 1):
            for j in range(1, w - 1):
                H = np.array([[Ixx[i, j], Ixy[i, j]],
                              [Ixy[i, j], Iyy[i, j]]])
                eigvals = np.linalg.eigvalsh(H)
                l1, l2 = sorted(eigvals, key=abs)

                if l2 >= 0:
                    continue

                Rb = (l1 / l2) ** 2 if l2 != 0 else 0
                S = np.sqrt(l1 ** 2 + l2 ** 2)

                v = np.exp(-Rb / (2 * beta1 ** 2)) * (1 - np.exp(-S ** 2 / (2 * beta2 ** 2)))
                vesselness[i, j] = max(vesselness[i, j], v)

    return vesselness


# ============ 形态学操作 ============

def distance_transform(binary_image: np.ndarray) -> np.ndarray:
    """
    距离变换（棋盘距离近似）

    参数
    ----
    binary_image : ndarray — 二值图像

    返回
    ----
    dist : ndarray — 距离图
    """
    h, w = binary_image.shape
    dist = np.full((h, w), np.inf)
    dist[binary_image > 0] = 0

    # 前向扫描
    for i in range(h):
        for j in range(w):
            if i > 0:
                dist[i, j] = min(dist[i, j], dist[i-1, j] + 1)
            if j > 0:
                dist[i, j] = min(dist[i, j], dist[i, j-1] + 1)
            if i > 0 and j > 0:
                dist[i, j] = min(dist[i, j], dist[i-1, j-1] + 1.414)

    # 后向扫描
    for i in range(h - 1, -1, -1):
        for j in range(w - 1, -1, -1):
            if i < h - 1:
                dist[i, j] = min(dist[i, j], dist[i+1, j] + 1)
            if j < w - 1:
                dist[i, j] = min(dist[i, j], dist[i, j+1] + 1)
            if i < h - 1 and j < w - 1:
                dist[i, j] = min(dist[i, j], dist[i+1, j+1] + 1.414)

    return dist


def skeleton(binary_image: np.ndarray) -> np.ndarray:
    """
    骨架提取（形态学细化）

    参数
    ----
    binary_image : ndarray — 二值图像

    返回
    ----
    skel : ndarray — 骨架图像
    """
    img = binary_image.copy().astype(np.uint8)
    skel = np.zeros_like(img)
    h, w = img.shape

    changed = True
    while changed:
        changed = False
        for sub_iter in range(2):
            markers = np.zeros_like(img)
            for i in range(1, h - 1):
                for j in range(1, w - 1):
                    if img[i, j] == 0:
                        continue
                    # 8 邻域
                    p2 = img[i-1, j]
                    p3 = img[i-1, j+1]
                    p4 = img[i, j+1]
                    p5 = img[i+1, j+1]
                    p6 = img[i+1, j]
                    p7 = img[i+1, j-1]
                    p8 = img[i, j-1]
                    p9 = img[i-1, j-1]

                    neighbors = [p2, p3, p4, p5, p6, p7, p8, p9]
                    B = sum(neighbors)
                    # 0→1 转换数
                    A = 0
                    for k in range(8):
                        if neighbors[k] == 0 and neighbors[(k+1) % 8] == 1:
                            A += 1

                    if 2 <= B <= 6 and A == 1:
                        if sub_iter == 0:
                            if p2 * p4 * p6 == 0 and p4 * p6 * p8 == 0:
                                markers[i, j] = 1
                        else:
                            if p2 * p4 * p8 == 0 and p2 * p6 * p8 == 0:
                                markers[i, j] = 1

            if np.any(markers):
                changed = True
                img[markers == 1] = 0

    skel = img
    return skel.astype(np.float64)


def fill_holes(binary_image: np.ndarray) -> np.ndarray:
    """
    填充二值图像中的孔洞

    参数
    ----
    binary_image : ndarray — 二值图像

    返回
    ----
    filled : ndarray — 填充后的图像
    """
    try:
        from importlib import import_module

        regionprops_module = import_module("hala.image.regionprops")
        native_fill_holes = getattr(regionprops_module, "_native_fill_holes", None)
        if native_fill_holes is not None:
            native = native_fill_holes(binary_image)
            if native is not None:
                return np.asarray(native, dtype=np.float64)
    except Exception:
        pass

    h, w = binary_image.shape
    # 从边界开始泛洪填充背景
    background = np.zeros((h, w), dtype=bool)
    queue = deque()

    # 添加边界上的背景像素
    for i in range(h):
        for j in [0, w - 1]:
            if binary_image[i, j] == 0 and not background[i, j]:
                background[i, j] = True
                queue.append((i, j))
    for j in range(w):
        for i in [0, h - 1]:
            if binary_image[i, j] == 0 and not background[i, j]:
                background[i, j] = True
                queue.append((i, j))

    neighbors = [(-1, 0), (1, 0), (0, -1), (0, 1)]
    while queue:
        r, c = queue.popleft()
        for dr, dc in neighbors:
            nr, nc = r + dr, c + dc
            if 0 <= nr < h and 0 <= nc < w:
                if not background[nr, nc] and binary_image[nr, nc] == 0:
                    background[nr, nc] = True
                    queue.append((nr, nc))

    # 非背景即前景
    filled = np.where(background, 0.0, 1.0)
    return filled
