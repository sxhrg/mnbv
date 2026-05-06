"""
HaLa 计算机视觉 - 特征检测

提供图像特征检测和描述功能。
"""

from typing import Union, Optional, Tuple, List
import numpy as np


def harris_corners(image: np.ndarray, block_size: int = 2,
                   ksize: int = 3, k: float = 0.04,
                   threshold: float = 0.01) -> np.ndarray:
    """
    Harris 角点检测

    Args:
        image: 灰度图像
        block_size: 邻域大小
        ksize: Sobel 算子大小
        k: Harris 参数
        threshold: 角点响应阈值

    Returns:
        角点坐标数组 (N, 2)

    Examples:
        >>> corners = harris_corners(gray_image)
        >>> print(f"检测到 {len(corners)} 个角点")
    """
    if image.ndim == 3:
        image = np.mean(image, axis=2)

    image = image.astype(np.float64)

    # Sobel 梯度
    Ix = _sobel_x(image)
    Iy = _sobel_y(image)

    # 梯度乘积
    Ixx = Ix ** 2
    Iyy = Iy ** 2
    Ixy = Ix * Iy

    # 高斯加权
    Sxx = _gaussian_filter(Ixx, block_size)
    Syy = _gaussian_filter(Iyy, block_size)
    Sxy = _gaussian_filter(Ixy, block_size)

    # Harris 响应
    det = Sxx * Syy - Sxy ** 2
    trace = Sxx + Syy
    R = det - k * trace ** 2

    # 阈值和非极大值抑制
    R_max = np.max(R)
    corners = []

    for i in range(1, R.shape[0] - 1):
        for j in range(1, R.shape[1] - 1):
            if R[i, j] > threshold * R_max:
                # 非极大值抑制
                if R[i, j] == np.max(R[i-1:i+2, j-1:j+2]):
                    corners.append([j, i])  # (x, y)

    return np.array(corners)


def shi_tomasi_corners(image: np.ndarray, max_corners: int = 100,
                       quality_level: float = 0.01,
                       min_distance: int = 10) -> np.ndarray:
    """
    Shi-Tomasi 角点检测（Good Features to Track）

    Args:
        image: 灰度图像
        max_corners: 最大角点数
        quality_level: 质量水平
        min_distance: 角点最小距离

    Returns:
        角点坐标数组 (N, 2)
    """
    if image.ndim == 3:
        image = np.mean(image, axis=2)

    image = image.astype(np.float64)

    # Sobel 梯度
    Ix = _sobel_x(image)
    Iy = _sobel_y(image)

    # 梯度乘积
    Ixx = _gaussian_filter(Ix ** 2, 3)
    Iyy = _gaussian_filter(Iy ** 2, 3)
    Ixy = _gaussian_filter(Ix * Iy, 3)

    # 最小特征值
    trace = Ixx + Iyy
    det = Ixx * Iyy - Ixy ** 2
    discriminant = np.sqrt(np.maximum(trace ** 2 - 4 * det, 0))
    min_eigenvalue = (trace - discriminant) / 2

    # 阈值
    threshold = quality_level * np.max(min_eigenvalue)

    # 找到候选角点
    candidates = []
    for i in range(1, min_eigenvalue.shape[0] - 1):
        for j in range(1, min_eigenvalue.shape[1] - 1):
            if min_eigenvalue[i, j] > threshold:
                if min_eigenvalue[i, j] == np.max(min_eigenvalue[i-1:i+2, j-1:j+2]):
                    candidates.append((min_eigenvalue[i, j], j, i))

    # 按响应排序
    candidates.sort(reverse=True)

    # 应用最小距离约束
    corners = []
    for _, x, y in candidates:
        if len(corners) >= max_corners:
            break

        # 检查与已有角点的距离
        too_close = False
        for cx, cy in corners:
            if (x - cx) ** 2 + (y - cy) ** 2 < min_distance ** 2:
                too_close = True
                break

        if not too_close:
            corners.append([x, y])

    return np.array(corners)


def fast_corners(image: np.ndarray, threshold: int = 10,
                 n: int = 9) -> np.ndarray:
    """
    FAST 角点检测

    Args:
        image: 灰度图像
        threshold: 强度阈值
        n: 连续像素数

    Returns:
        角点坐标数组 (N, 2)
    """
    if image.ndim == 3:
        image = np.mean(image, axis=2)

    image = image.astype(np.int32)
    h, w = image.shape

    # Bresenham 圆上的 16 个点的偏移
    circle = [
        (0, -3), (1, -3), (2, -2), (3, -1),
        (3, 0), (3, 1), (2, 2), (1, 3),
        (0, 3), (-1, 3), (-2, 2), (-3, 1),
        (-3, 0), (-3, -1), (-2, -2), (-1, -3)
    ]

    corners = []

    for y in range(3, h - 3):
        for x in range(3, w - 3):
            center = image[y, x]

            # 快速测试：检查 1, 5, 9, 13 位置
            p1 = image[y + circle[0][1], x + circle[0][0]]
            p5 = image[y + circle[4][1], x + circle[4][0]]
            p9 = image[y + circle[8][1], x + circle[8][0]]
            p13 = image[y + circle[12][1], x + circle[12][0]]

            brighter = 0
            darker = 0
            for p in [p1, p5, p9, p13]:
                if p > center + threshold:
                    brighter += 1
                elif p < center - threshold:
                    darker += 1

            if brighter < 3 and darker < 3:
                continue

            # 完整测试
            brighter_count = 0
            darker_count = 0
            max_brighter = 0
            max_darker = 0
            current_brighter = 0
            current_darker = 0

            for i in range(32):  # 检查两圈
                idx = i % 16
                dy, dx = circle[idx]
                p = image[y + dy, x + dx]

                if p > center + threshold:
                    current_brighter += 1
                    current_darker = 0
                    max_brighter = max(max_brighter, current_brighter)
                elif p < center - threshold:
                    current_darker += 1
                    current_brighter = 0
                    max_darker = max(max_darker, current_darker)
                else:
                    current_brighter = 0
                    current_darker = 0

            if max_brighter >= n or max_darker >= n:
                corners.append([x, y])

    return np.array(corners)


def detect_blobs(image: np.ndarray, min_sigma: float = 1,
                 max_sigma: float = 50, num_sigma: int = 10,
                 threshold: float = 0.2) -> np.ndarray:
    """
    斑点检测（LoG）

    Args:
        image: 灰度图像
        min_sigma: 最小尺度
        max_sigma: 最大尺度
        num_sigma: 尺度数量
        threshold: 检测阈值

    Returns:
        斑点数组 (N, 3)，每行为 (x, y, sigma)
    """
    if image.ndim == 3:
        image = np.mean(image, axis=2)

    image = image.astype(np.float64) / 255.0

    sigmas = np.linspace(min_sigma, max_sigma, num_sigma)
    log_images = []

    # 计算不同尺度的 LoG 响应
    for sigma in sigmas:
        log = _laplacian_of_gaussian(image, sigma)
        log_images.append(log * sigma ** 2)  # 尺度归一化

    log_stack = np.stack(log_images, axis=0)

    # 3D 非极大值抑制
    blobs = []
    for s in range(1, num_sigma - 1):
        for y in range(1, image.shape[0] - 1):
            for x in range(1, image.shape[1] - 1):
                val = log_stack[s, y, x]
                if abs(val) > threshold:
                    # 检查 26 邻域
                    neighborhood = log_stack[s-1:s+2, y-1:y+2, x-1:x+2]
                    if val == np.max(neighborhood) or val == np.min(neighborhood):
                        blobs.append([x, y, sigmas[s]])

    return np.array(blobs) if blobs else np.array([]).reshape(0, 3)


def detect_edges(image: np.ndarray, low_threshold: float = 0.1,
                 high_threshold: float = 0.3, sigma: float = 1.0) -> np.ndarray:
    """
    Canny 边缘检测

    Args:
        image: 灰度图像
        low_threshold: 低阈值
        high_threshold: 高阈值
        sigma: 高斯模糊标准差

    Returns:
        边缘图像（二值）
    """
    if image.ndim == 3:
        image = np.mean(image, axis=2)

    image = image.astype(np.float64)

    # 高斯模糊
    smoothed = _gaussian_filter(image, sigma)

    # Sobel 梯度
    Gx = _sobel_x(smoothed)
    Gy = _sobel_y(smoothed)

    # 梯度幅值和方向
    magnitude = np.sqrt(Gx ** 2 + Gy ** 2)
    direction = np.arctan2(Gy, Gx)

    # 非极大值抑制
    nms = _non_max_suppression(magnitude, direction)

    # 双阈值
    high = nms > high_threshold * np.max(nms)
    low = nms > low_threshold * np.max(nms)

    # 滞后阈值
    edges = _hysteresis_threshold(low, high)

    return edges.astype(np.uint8) * 255


def hough_lines(edges: np.ndarray, threshold: int = 100,
                rho_resolution: float = 1,
                theta_resolution: float = np.pi/180) -> np.ndarray:
    """
    霍夫直线检测

    Args:
        edges: 边缘图像
        threshold: 累加器阈值
        rho_resolution: rho 分辨率
        theta_resolution: theta 分辨率

    Returns:
        直线参数数组 (N, 2)，每行为 (rho, theta)
    """
    h, w = edges.shape
    diag = int(np.sqrt(h ** 2 + w ** 2))

    # 参数空间
    rhos = np.arange(-diag, diag, rho_resolution)
    thetas = np.arange(0, np.pi, theta_resolution)

    # 累加器
    accumulator = np.zeros((len(rhos), len(thetas)), dtype=np.int32)

    # 边缘点
    y_idxs, x_idxs = np.nonzero(edges)

    # 投票
    for i in range(len(x_idxs)):
        x, y = x_idxs[i], y_idxs[i]
        for t_idx, theta in enumerate(thetas):
            rho = x * np.cos(theta) + y * np.sin(theta)
            r_idx = int((rho + diag) / rho_resolution)
            if 0 <= r_idx < len(rhos):
                accumulator[r_idx, t_idx] += 1

    # 找到峰值
    lines = []
    for r_idx in range(len(rhos)):
        for t_idx in range(len(thetas)):
            if accumulator[r_idx, t_idx] >= threshold:
                lines.append([rhos[r_idx], thetas[t_idx]])

    return np.array(lines) if lines else np.array([]).reshape(0, 2)


def hough_circles(edges: np.ndarray, min_radius: int = 10,
                  max_radius: int = 100, threshold: int = 50) -> np.ndarray:
    """
    霍夫圆检测

    Args:
        edges: 边缘图像
        min_radius: 最小半径
        max_radius: 最大半径
        threshold: 累加器阈值

    Returns:
        圆参数数组 (N, 3)，每行为 (x, y, radius)
    """
    h, w = edges.shape

    # 边缘点
    y_idxs, x_idxs = np.nonzero(edges)

    circles = []

    for r in range(min_radius, max_radius + 1):
        # 累加器
        accumulator = np.zeros((h, w), dtype=np.int32)

        # 投票
        for i in range(len(x_idxs)):
            x, y = x_idxs[i], y_idxs[i]
            for theta in np.linspace(0, 2 * np.pi, 360):
                a = int(x - r * np.cos(theta))
                b = int(y - r * np.sin(theta))
                if 0 <= a < w and 0 <= b < h:
                    accumulator[b, a] += 1

        # 找到峰值
        for cy in range(h):
            for cx in range(w):
                if accumulator[cy, cx] >= threshold:
                    circles.append([cx, cy, r])

    return np.array(circles) if circles else np.array([]).reshape(0, 3)


# ============ 辅助函数 ============

def _sobel_x(image: np.ndarray) -> np.ndarray:
    """Sobel X 方向梯度"""
    kernel = np.array([[-1, 0, 1], [-2, 0, 2], [-1, 0, 1]])
    return _convolve2d(image, kernel)


def _sobel_y(image: np.ndarray) -> np.ndarray:
    """Sobel Y 方向梯度"""
    kernel = np.array([[-1, -2, -1], [0, 0, 0], [1, 2, 1]])
    return _convolve2d(image, kernel)


def _gaussian_filter(image: np.ndarray, sigma: float) -> np.ndarray:
    """高斯滤波"""
    size = int(6 * sigma + 1)
    if size % 2 == 0:
        size += 1

    x = np.arange(size) - size // 2
    kernel_1d = np.exp(-x ** 2 / (2 * sigma ** 2))
    kernel_1d /= kernel_1d.sum()

    # 可分离卷积
    result = np.apply_along_axis(lambda m: np.convolve(m, kernel_1d, mode='same'), 0, image)
    result = np.apply_along_axis(lambda m: np.convolve(m, kernel_1d, mode='same'), 1, result)

    return result


def _convolve2d(image: np.ndarray, kernel: np.ndarray) -> np.ndarray:
    """2D 卷积（纯 NumPy 实现）"""
    kh, kw = kernel.shape
    ph, pw = kh // 2, kw // 2
    h, w = image.shape

    # 零填充
    padded = np.zeros((h + 2 * ph, w + 2 * pw), dtype=image.dtype)
    padded[ph:ph + h, pw:pw + w] = image

    result = np.zeros_like(image, dtype=np.float64)
    for i in range(kh):
        for j in range(kw):
            result += kernel[i, j] * padded[i:i + h, j:j + w]

    return result


def _laplacian_of_gaussian(image: np.ndarray, sigma: float) -> np.ndarray:
    """LoG 滤波"""
    smoothed = _gaussian_filter(image, sigma)
    laplacian = np.array([[0, 1, 0], [1, -4, 1], [0, 1, 0]])
    return _convolve2d(smoothed, laplacian)


def _non_max_suppression(magnitude: np.ndarray, direction: np.ndarray) -> np.ndarray:
    """非极大值抑制"""
    h, w = magnitude.shape
    result = np.zeros_like(magnitude)

    # 将角度量化到 4 个方向
    angle = direction * 180 / np.pi
    angle[angle < 0] += 180

    for i in range(1, h - 1):
        for j in range(1, w - 1):
            q, r = 255, 255

            # 0 度
            if (0 <= angle[i, j] < 22.5) or (157.5 <= angle[i, j] <= 180):
                q = magnitude[i, j + 1]
                r = magnitude[i, j - 1]
            # 45 度
            elif 22.5 <= angle[i, j] < 67.5:
                q = magnitude[i + 1, j - 1]
                r = magnitude[i - 1, j + 1]
            # 90 度
            elif 67.5 <= angle[i, j] < 112.5:
                q = magnitude[i + 1, j]
                r = magnitude[i - 1, j]
            # 135 度
            elif 112.5 <= angle[i, j] < 157.5:
                q = magnitude[i - 1, j - 1]
                r = magnitude[i + 1, j + 1]

            if magnitude[i, j] >= q and magnitude[i, j] >= r:
                result[i, j] = magnitude[i, j]

    return result


def _hysteresis_threshold(low: np.ndarray, high: np.ndarray) -> np.ndarray:
    """滞后阈值（纯 NumPy 实现，使用 BFS 连通域标记）"""
    h, w = low.shape
    result = np.zeros_like(low, dtype=bool)

    # 从强边缘开始 BFS
    visited = np.zeros_like(low, dtype=bool)
    queue = []

    # 找到所有强边缘点
    strong_y, strong_x = np.where(high)
    for y, x in zip(strong_y, strong_x):
        if not visited[y, x]:
            queue.append((y, x))
            visited[y, x] = True
            result[y, x] = True

    # BFS 扩展到弱边缘
    while queue:
        cy, cx = queue.pop(0)
        for dy in [-1, 0, 1]:
            for dx in [-1, 0, 1]:
                ny, nx = cy + dy, cx + dx
                if (0 <= ny < h and 0 <= nx < w and
                        not visited[ny, nx] and low[ny, nx]):
                    visited[ny, nx] = True
                    result[ny, nx] = True
                    queue.append((ny, nx))

    return result


# ============================================================
#  ORB 特征检测与描述
# ============================================================

def orb_detect(image: np.ndarray, n_keypoints: int = 500,
               scale_factor: float = 1.2, n_levels: int = 8,
               fast_threshold: int = 20) -> Tuple[np.ndarray, np.ndarray]:
    """
    ORB 特征检测与描述

    Args:
        image: 灰度图像
        n_keypoints: 最大关键点数
        scale_factor: 金字塔缩放因子
        n_levels: 金字塔层数
        fast_threshold: FAST 角点阈值

    Returns:
        (keypoints, descriptors)
        keypoints: (N, 3) 每行 [x, y, scale]
        descriptors: (N, 32) 二进制描述子（uint8）
    """
    if image.ndim == 3:
        image = np.mean(image, axis=2)
    image = image.astype(np.float64)

    all_kp = []
    all_desc = []
    current = image.copy()
    current_scale = 1.0

    for level in range(n_levels):
        corners = fast_corners(current.astype(np.int32), threshold=fast_threshold)
        if len(corners) == 0:
            current = _downsample_img(current, 1.0 / scale_factor)
            current_scale *= scale_factor
            continue

        responses = _harris_resp(current, corners)
        sorted_idx = np.argsort(-responses)
        n_keep = min(len(corners), n_keypoints // n_levels + 1)
        corners = corners[sorted_idx[:n_keep]]

        desc = _brief_desc(current, corners)

        for i, (x, y) in enumerate(corners):
            all_kp.append([x * current_scale, y * current_scale, current_scale])
            if i < len(desc):
                all_desc.append(desc[i])

        current = _downsample_img(current, 1.0 / scale_factor)
        current_scale *= scale_factor

    if len(all_kp) == 0:
        return np.array([]).reshape(0, 3), np.array([]).reshape(0, 32)

    keypoints = np.array(all_kp)
    descriptors = np.array(all_desc, dtype=np.uint8) if all_desc else np.zeros((len(all_kp), 32), dtype=np.uint8)

    if len(keypoints) > n_keypoints:
        keypoints = keypoints[:n_keypoints]
        descriptors = descriptors[:n_keypoints]

    return keypoints, descriptors


def _harris_resp(image: np.ndarray, corners: np.ndarray,
                 block_size: int = 3, k: float = 0.04) -> np.ndarray:
    """计算角点的 Harris 响应值"""
    Ix = _sobel_x(image)
    Iy = _sobel_y(image)
    Ixx = _gaussian_filter(Ix ** 2, block_size)
    Iyy = _gaussian_filter(Iy ** 2, block_size)
    Ixy = _gaussian_filter(Ix * Iy, block_size)

    responses = np.zeros(len(corners))
    h, w = image.shape
    for i, (x, y) in enumerate(corners):
        if 0 <= y < h and 0 <= x < w:
            det = Ixx[y, x] * Iyy[y, x] - Ixy[y, x] ** 2
            trace = Ixx[y, x] + Iyy[y, x]
            responses[i] = det - k * trace ** 2
    return responses


def _downsample_img(image: np.ndarray, scale: float) -> np.ndarray:
    """下采样图像"""
    h, w = image.shape[:2]
    new_h, new_w = max(1, int(h * scale)), max(1, int(w * scale))
    row_idx = np.linspace(0, h - 1, new_h)
    col_idx = np.linspace(0, w - 1, new_w)
    r0 = np.floor(row_idx).astype(int)
    r1 = np.minimum(r0 + 1, h - 1)
    c0 = np.floor(col_idx).astype(int)
    c1 = np.minimum(c0 + 1, w - 1)
    dr = row_idx - r0
    dc = col_idx - c0
    result = np.zeros((new_h, new_w), dtype=image.dtype)
    for i in range(new_h):
        for j in range(new_w):
            result[i, j] = ((1 - dr[i]) * (1 - dc[j]) * image[r0[i], c0[j]] +
                            dr[i] * (1 - dc[j]) * image[r1[i], c0[j]] +
                            (1 - dr[i]) * dc[j] * image[r0[i], c1[j]] +
                            dr[i] * dc[j] * image[r1[i], c1[j]])
    return result


# ============================================================
#  BRIEF 描述子
# ============================================================

def _brief_desc(image: np.ndarray, keypoints: np.ndarray,
                patch_size: int = 31, n_pairs: int = 256) -> np.ndarray:
    """计算 BRIEF 二进制描述子"""
    h, w = image.shape
    half = patch_size // 2
    n_bytes = n_pairs // 8

    rng = np.random.RandomState(42)
    pairs = rng.randint(-half, half + 1, (n_pairs, 4))
    smoothed = _gaussian_filter(image, 2.0)

    descriptors = []
    for x, y in keypoints:
        x, y = int(x), int(y)
        if x < half or x >= w - half or y < half or y >= h - half:
            descriptors.append(np.zeros(n_bytes, dtype=np.uint8))
            continue
        desc = np.zeros(n_bytes, dtype=np.uint8)
        for i in range(n_pairs):
            dx1, dy1, dx2, dy2 = pairs[i]
            if smoothed[y + dy1, x + dx1] < smoothed[y + dy2, x + dx2]:
                desc[i // 8] |= (1 << (i % 8))
        descriptors.append(desc)
    return np.array(descriptors, dtype=np.uint8)


def brief_descriptor(image: np.ndarray, keypoints: np.ndarray,
                     patch_size: int = 31) -> np.ndarray:
    """
    BRIEF 描述子（公开接口）

    Args:
        image: 灰度图像
        keypoints: 关键点 (N, 2)
        patch_size: 采样区域大小

    Returns:
        描述子 (N, 32) uint8
    """
    if image.ndim == 3:
        image = np.mean(image, axis=2)
    return _brief_desc(image.astype(np.float64), keypoints, patch_size)


# ============================================================
#  特征匹配
# ============================================================

def match_features(desc1: np.ndarray, desc2: np.ndarray,
                   method: str = 'bf', ratio_threshold: float = 0.75,
                   cross_check: bool = True) -> np.ndarray:
    """
    特征匹配

    Args:
        desc1: 描述子 1 (N, D)
        desc2: 描述子 2 (M, D)
        method: 'bf' 暴力匹配, 'ratio' Lowe 比率测试
        ratio_threshold: 比率测试阈值
        cross_check: 是否交叉验证

    Returns:
        匹配对 (K, 2)，每行 [idx1, idx2]
    """
    if len(desc1) == 0 or len(desc2) == 0:
        return np.array([]).reshape(0, 2).astype(int)

    if desc1.dtype == np.uint8:
        dist_matrix = _hamming_dist_matrix(desc1, desc2)
    else:
        dist_matrix = _euclidean_dist_matrix(desc1, desc2)

    if method == 'ratio':
        matches = _ratio_test(dist_matrix, ratio_threshold)
    else:
        matches = []
        idx2_for_1 = np.argmin(dist_matrix, axis=1)
        if cross_check:
            idx1_for_2 = np.argmin(dist_matrix, axis=0)
            for i in range(len(desc1)):
                j = idx2_for_1[i]
                if idx1_for_2[j] == i:
                    matches.append([i, j])
        else:
            for i in range(len(desc1)):
                matches.append([i, idx2_for_1[i]])

    return np.array(matches, dtype=int) if matches else np.array([]).reshape(0, 2).astype(int)


def _hamming_dist_matrix(desc1: np.ndarray, desc2: np.ndarray) -> np.ndarray:
    """汉明距离矩阵"""
    popcount = np.array([bin(i).count('1') for i in range(256)], dtype=int)
    n, m = len(desc1), len(desc2)
    dist = np.zeros((n, m), dtype=int)
    for i in range(n):
        for j in range(m):
            xor = np.bitwise_xor(desc1[i], desc2[j])
            dist[i, j] = sum(popcount[b] for b in xor)
    return dist


def _euclidean_dist_matrix(desc1: np.ndarray, desc2: np.ndarray) -> np.ndarray:
    """欧氏距离矩阵"""
    sq1 = np.sum(desc1.astype(float) ** 2, axis=1, keepdims=True)
    sq2 = np.sum(desc2.astype(float) ** 2, axis=1, keepdims=True)
    cross = desc1.astype(float) @ desc2.astype(float).T
    return np.sqrt(np.maximum(sq1 + sq2.T - 2 * cross, 0))


def _ratio_test(dist_matrix: np.ndarray, threshold: float) -> list:
    """Lowe 比率测试"""
    matches = []
    for i in range(dist_matrix.shape[0]):
        sorted_idx = np.argsort(dist_matrix[i])
        if len(sorted_idx) >= 2:
            d1 = dist_matrix[i, sorted_idx[0]]
            d2 = dist_matrix[i, sorted_idx[1]]
            if d2 > 1e-10 and d1 / d2 < threshold:
                matches.append([i, sorted_idx[0]])
        elif len(sorted_idx) == 1:
            matches.append([i, sorted_idx[0]])
    return matches


# ============================================================
#  RANSAC 单应性 / 基础矩阵
# ============================================================

def ransac_homography(src_pts: np.ndarray, dst_pts: np.ndarray,
                      n_iterations: int = 1000,
                      threshold: float = 3.0) -> Tuple[np.ndarray, np.ndarray]:
    """
    RANSAC 估计单应性矩阵

    Args:
        src_pts: 源点 (N, 2)
        dst_pts: 目标点 (N, 2)
        n_iterations: 迭代次数
        threshold: 内点阈值（像素）

    Returns:
        (H, inlier_mask)
    """
    n = len(src_pts)
    best_H = np.eye(3)
    best_inliers = 0
    best_mask = np.zeros(n, dtype=bool)

    for _ in range(n_iterations):
        idx = np.random.choice(n, 4, replace=False)
        H = _compute_homography_dlt(src_pts[idx], dst_pts[idx])
        if H is None:
            continue

        src_h = np.column_stack([src_pts, np.ones(n)])
        proj = (H @ src_h.T).T
        proj = proj[:, :2] / (proj[:, 2:3] + 1e-15)
        errors = np.sqrt(np.sum((proj - dst_pts) ** 2, axis=1))
        mask = errors < threshold
        n_inliers = np.sum(mask)

        if n_inliers > best_inliers:
            best_inliers = n_inliers
            best_H = H
            best_mask = mask

    if best_inliers >= 4:
        H = _compute_homography_dlt(src_pts[best_mask], dst_pts[best_mask])
        if H is not None:
            best_H = H

    return best_H, best_mask


def _compute_homography_dlt(src: np.ndarray, dst: np.ndarray) -> np.ndarray:
    """DLT 计算单应性矩阵"""
    n = len(src)
    A = []
    for i in range(n):
        x, y = src[i]
        u, v = dst[i]
        A.append([-x, -y, -1, 0, 0, 0, u * x, u * y, u])
        A.append([0, 0, 0, -x, -y, -1, v * x, v * y, v])
    A = np.array(A)
    try:
        _, _, Vt = np.linalg.svd(A)
        H = Vt[-1].reshape(3, 3)
        H /= H[2, 2]
        return H
    except Exception:
        return None


def estimate_fundamental_matrix(pts1: np.ndarray, pts2: np.ndarray,
                                method: str = 'ransac',
                                threshold: float = 1.0,
                                n_iterations: int = 1000) -> Tuple[np.ndarray, np.ndarray]:
    """
    估计基础矩阵

    Args:
        pts1: 图像 1 的点 (N, 2)
        pts2: 图像 2 的点 (N, 2)
        method: '8point' 或 'ransac'
        threshold: RANSAC 内点阈值
        n_iterations: RANSAC 迭代次数

    Returns:
        (F, inlier_mask)
    """
    n = len(pts1)

    if method == '8point' or n <= 8:
        F = _eight_point_algorithm(pts1, pts2)
        return F if F is not None else np.eye(3), np.ones(n, dtype=bool)

    best_F = np.eye(3)
    best_inliers = 0
    best_mask = np.zeros(n, dtype=bool)

    for _ in range(n_iterations):
        idx = np.random.choice(n, 8, replace=False)
        F = _eight_point_algorithm(pts1[idx], pts2[idx])
        if F is None:
            continue

        errors = _sampson_distance(pts1, pts2, F)
        mask = errors < threshold
        n_inliers = np.sum(mask)

        if n_inliers > best_inliers:
            best_inliers = n_inliers
            best_F = F
            best_mask = mask

    if best_inliers >= 8:
        F = _eight_point_algorithm(pts1[best_mask], pts2[best_mask])
        if F is not None:
            best_F = F

    return best_F, best_mask


def _eight_point_algorithm(pts1: np.ndarray, pts2: np.ndarray) -> np.ndarray:
    """八点法计算基础矩阵"""
    pts1_n, T1 = _normalize_pts(pts1)
    pts2_n, T2 = _normalize_pts(pts2)

    n = len(pts1_n)
    A = np.zeros((n, 9))
    for i in range(n):
        x1, y1 = pts1_n[i]
        x2, y2 = pts2_n[i]
        A[i] = [x2 * x1, x2 * y1, x2, y2 * x1, y2 * y1, y2, x1, y1, 1]

    try:
        _, _, Vt = np.linalg.svd(A)
        F = Vt[-1].reshape(3, 3)
        U, S, Vt2 = np.linalg.svd(F)
        S[2] = 0
        F = U @ np.diag(S) @ Vt2
        F = T2.T @ F @ T1
        F /= F[2, 2] if abs(F[2, 2]) > 1e-10 else 1
        return F
    except Exception:
        return None


def _normalize_pts(pts: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    """归一化点坐标"""
    mean = np.mean(pts, axis=0)
    centered = pts - mean
    avg_dist = np.mean(np.sqrt(np.sum(centered ** 2, axis=1)))
    scale = np.sqrt(2) / (avg_dist + 1e-10)
    T = np.array([[scale, 0, -scale * mean[0]],
                  [0, scale, -scale * mean[1]],
                  [0, 0, 1]])
    pts_h = np.column_stack([pts, np.ones(len(pts))])
    pts_n = (T @ pts_h.T).T[:, :2]
    return pts_n, T


def _sampson_distance(pts1: np.ndarray, pts2: np.ndarray,
                      F: np.ndarray) -> np.ndarray:
    """Sampson 距离"""
    n = len(pts1)
    p1_h = np.column_stack([pts1, np.ones(n)])
    p2_h = np.column_stack([pts2, np.ones(n)])
    Fp1 = (F @ p1_h.T).T
    Ftp2 = (F.T @ p2_h.T).T
    num = np.sum(p2_h * Fp1, axis=1) ** 2
    denom = Fp1[:, 0] ** 2 + Fp1[:, 1] ** 2 + Ftp2[:, 0] ** 2 + Ftp2[:, 1] ** 2
    return np.sqrt(num / (denom + 1e-10))
