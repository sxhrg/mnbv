"""
HaLa 计算机视觉 - 光流

提供光流计算功能。
"""

from typing import Union, Optional, Tuple
import numpy as np


def lucas_kanade(prev_frame: np.ndarray, next_frame: np.ndarray,
                 points: np.ndarray, window_size: int = 15,
                 max_level: int = 3) -> Tuple[np.ndarray, np.ndarray]:
    """
    Lucas-Kanade 光流（稀疏）

    Args:
        prev_frame: 前一帧（灰度）
        next_frame: 当前帧（灰度）
        points: 跟踪点 (N, 2)
        window_size: 窗口大小
        max_level: 金字塔层数

    Returns:
        (新位置, 状态)
        新位置: (N, 2)
        状态: (N,) 1=成功, 0=失败

    Examples:
        >>> new_pts, status = lucas_kanade(prev, curr, points)
        >>> good_new = new_pts[status == 1]
    """
    if prev_frame.ndim == 3:
        prev_frame = np.mean(prev_frame, axis=2)
    if next_frame.ndim == 3:
        next_frame = np.mean(next_frame, axis=2)

    prev_frame = prev_frame.astype(np.float64)
    next_frame = next_frame.astype(np.float64)

    # 构建金字塔
    prev_pyramid = _build_pyramid(prev_frame, max_level)
    next_pyramid = _build_pyramid(next_frame, max_level)

    # 初始化输出
    new_points = points.copy().astype(np.float64)
    status = np.ones(len(points), dtype=np.uint8)

    half_win = window_size // 2

    # 从粗到细
    for level in range(max_level - 1, -1, -1):
        scale = 2 ** level
        prev_img = prev_pyramid[level]
        next_img = next_pyramid[level]

        # 计算梯度
        Ix = _sobel_x(prev_img)
        Iy = _sobel_y(prev_img)

        for i, pt in enumerate(new_points):
            if status[i] == 0:
                continue

            # 缩放点坐标
            x, y = pt / scale

            # 检查边界
            if (x < half_win or x >= prev_img.shape[1] - half_win or
                y < half_win or y >= prev_img.shape[0] - half_win):
                status[i] = 0
                continue

            # 提取窗口
            x_int, y_int = int(x), int(y)
            Ix_win = Ix[y_int-half_win:y_int+half_win+1, x_int-half_win:x_int+half_win+1]
            Iy_win = Iy[y_int-half_win:y_int+half_win+1, x_int-half_win:x_int+half_win+1]

            # 构建 A^T A 矩阵
            A = np.array([
                [np.sum(Ix_win ** 2), np.sum(Ix_win * Iy_win)],
                [np.sum(Ix_win * Iy_win), np.sum(Iy_win ** 2)]
            ])

            # 检查矩阵条件
            det = np.linalg.det(A)
            if abs(det) < 1e-6:
                status[i] = 0
                continue

            # 迭代求解
            for _ in range(10):
                x_int, y_int = int(x), int(y)
                if (x_int < half_win or x_int >= prev_img.shape[1] - half_win or
                    y_int < half_win or y_int >= prev_img.shape[0] - half_win):
                    status[i] = 0
                    break

                prev_win = prev_img[y_int-half_win:y_int+half_win+1, x_int-half_win:x_int+half_win+1]
                next_win = next_img[y_int-half_win:y_int+half_win+1, x_int-half_win:x_int+half_win+1]

                It = next_win - prev_win

                # 构建 b 向量
                b = np.array([
                    -np.sum(Ix_win * It),
                    -np.sum(Iy_win * It)
                ])

                # 求解
                try:
                    v = np.linalg.solve(A, b)
                except:
                    status[i] = 0
                    break

                x += v[0]
                y += v[1]

                if np.sqrt(v[0]**2 + v[1]**2) < 0.01:
                    break

            if status[i] == 1:
                new_points[i] = np.array([x, y]) * scale

    return new_points, status


def farneback(prev_frame: np.ndarray, next_frame: np.ndarray,
              pyr_scale: float = 0.5, levels: int = 3,
              winsize: int = 15, iterations: int = 3,
              poly_n: int = 5, poly_sigma: float = 1.2) -> np.ndarray:
    """
    Farneback 光流（稠密）

    Args:
        prev_frame: 前一帧（灰度）
        next_frame: 当前帧（灰度）
        pyr_scale: 金字塔缩放因子
        levels: 金字塔层数
        winsize: 窗口大小
        iterations: 迭代次数
        poly_n: 多项式展开邻域大小
        poly_sigma: 高斯标准差

    Returns:
        光流场 (H, W, 2)，包含 (u, v) 分量

    Examples:
        >>> flow = farneback(prev, curr)
        >>> u, v = flow[:, :, 0], flow[:, :, 1]
    """
    if prev_frame.ndim == 3:
        prev_frame = np.mean(prev_frame, axis=2)
    if next_frame.ndim == 3:
        next_frame = np.mean(next_frame, axis=2)

    prev_frame = prev_frame.astype(np.float64)
    next_frame = next_frame.astype(np.float64)

    h, w = prev_frame.shape
    flow = np.zeros((h, w, 2))

    # 构建金字塔
    prev_pyramid = [prev_frame]
    next_pyramid = [next_frame]

    for _ in range(levels - 1):
        prev_pyramid.append(_downsample(prev_pyramid[-1], pyr_scale))
        next_pyramid.append(_downsample(next_pyramid[-1], pyr_scale))

    # 从粗到细
    for level in range(levels - 1, -1, -1):
        prev_img = prev_pyramid[level]
        next_img = next_pyramid[level]
        lh, lw = prev_img.shape

        # 上采样光流
        if level < levels - 1:
            flow = _upsample_flow(flow, (lh, lw)) / pyr_scale

        # 计算多项式展开系数
        prev_poly = _polynomial_expansion(prev_img, poly_n, poly_sigma)
        next_poly = _polynomial_expansion(next_img, poly_n, poly_sigma)

        # 迭代优化
        for _ in range(iterations):
            flow = _update_flow(prev_poly, next_poly, flow, winsize)

    return flow


def horn_schunck(prev_frame: np.ndarray, next_frame: np.ndarray,
                 alpha: float = 1.0, iterations: int = 100) -> np.ndarray:
    """
    Horn-Schunck 光流

    Args:
        prev_frame: 前一帧（灰度）
        next_frame: 当前帧（灰度）
        alpha: 平滑权重
        iterations: 迭代次数

    Returns:
        光流场 (H, W, 2)
    """
    if prev_frame.ndim == 3:
        prev_frame = np.mean(prev_frame, axis=2)
    if next_frame.ndim == 3:
        next_frame = np.mean(next_frame, axis=2)

    prev_frame = prev_frame.astype(np.float64)
    next_frame = next_frame.astype(np.float64)

    h, w = prev_frame.shape

    # 计算梯度
    Ix = _sobel_x(prev_frame)
    Iy = _sobel_y(prev_frame)
    It = next_frame - prev_frame

    # 初始化光流
    u = np.zeros((h, w))
    v = np.zeros((h, w))

    # 拉普拉斯核
    kernel = np.array([[0, 1, 0], [1, 0, 1], [0, 1, 0]]) / 4

    # 迭代求解
    for _ in range(iterations):
        u_avg = _convolve2d(u, kernel)
        v_avg = _convolve2d(v, kernel)

        # 更新
        denom = alpha ** 2 + Ix ** 2 + Iy ** 2
        u = u_avg - Ix * (Ix * u_avg + Iy * v_avg + It) / denom
        v = v_avg - Iy * (Ix * u_avg + Iy * v_avg + It) / denom

    return np.stack([u, v], axis=-1)


def flow_to_color(flow: np.ndarray, max_flow: Optional[float] = None) -> np.ndarray:
    """
    将光流转换为彩色可视化

    Args:
        flow: 光流场 (H, W, 2)
        max_flow: 最大流量（用于归一化）

    Returns:
        彩色图像 (H, W, 3)
    """
    u = flow[:, :, 0]
    v = flow[:, :, 1]

    # 计算幅值和角度
    magnitude = np.sqrt(u ** 2 + v ** 2)
    angle = np.arctan2(v, u)

    if max_flow is None:
        max_flow = np.max(magnitude)

    # HSV 颜色空间
    h = (angle + np.pi) / (2 * np.pi)  # 色调
    s = np.clip(magnitude / (max_flow + 1e-10), 0, 1)  # 饱和度
    v = np.ones_like(h)  # 明度

    # HSV 到 RGB
    rgb = _hsv_to_rgb(h, s, v)

    return (rgb * 255).astype(np.uint8)


# ============ 辅助函数 ============

def _build_pyramid(image: np.ndarray, levels: int) -> list:
    """构建图像金字塔"""
    pyramid = [image]
    for _ in range(levels - 1):
        pyramid.append(_downsample(pyramid[-1], 0.5))
    return pyramid


def _downsample(image: np.ndarray, scale: float) -> np.ndarray:
    """下采样（纯 NumPy 双线性插值）"""
    h, w = image.shape
    new_h, new_w = int(h * scale), int(w * scale)
    if new_h < 1 or new_w < 1:
        return image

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


def _upsample_flow(flow: np.ndarray, size: Tuple[int, int]) -> np.ndarray:
    """上采样光流（纯 NumPy 双线性插值）"""
    h, w = size
    old_h, old_w = flow.shape[:2]

    row_idx = np.linspace(0, old_h - 1, h)
    col_idx = np.linspace(0, old_w - 1, w)

    r0 = np.floor(row_idx).astype(int)
    r1 = np.minimum(r0 + 1, old_h - 1)
    c0 = np.floor(col_idx).astype(int)
    c1 = np.minimum(c0 + 1, old_w - 1)

    dr = row_idx - r0
    dc = col_idx - c0

    result = np.zeros((h, w, 2), dtype=flow.dtype)
    for ch in range(2):
        for i in range(h):
            for j in range(w):
                result[i, j, ch] = (
                    (1 - dr[i]) * (1 - dc[j]) * flow[r0[i], c0[j], ch] +
                    dr[i] * (1 - dc[j]) * flow[r1[i], c0[j], ch] +
                    (1 - dr[i]) * dc[j] * flow[r0[i], c1[j], ch] +
                    dr[i] * dc[j] * flow[r1[i], c1[j], ch]
                )
    return result


def _sobel_x(image: np.ndarray) -> np.ndarray:
    """Sobel X 梯度"""
    kernel = np.array([[-1, 0, 1], [-2, 0, 2], [-1, 0, 1]]) / 8
    return _convolve2d(image, kernel)


def _sobel_y(image: np.ndarray) -> np.ndarray:
    """Sobel Y 梯度"""
    kernel = np.array([[-1, -2, -1], [0, 0, 0], [1, 2, 1]]) / 8
    return _convolve2d(image, kernel)


def _convolve2d(image: np.ndarray, kernel: np.ndarray) -> np.ndarray:
    """2D 卷积（纯 NumPy 实现）"""
    kh, kw = kernel.shape
    ph, pw = kh // 2, kw // 2
    h, w = image.shape

    padded = np.zeros((h + 2 * ph, w + 2 * pw), dtype=image.dtype)
    padded[ph:ph + h, pw:pw + w] = image

    result = np.zeros_like(image, dtype=np.float64)
    for i in range(kh):
        for j in range(kw):
            result += kernel[i, j] * padded[i:i + h, j:j + w]

    return result


def _polynomial_expansion(image: np.ndarray, n: int, sigma: float) -> dict:
    """多项式展开（简化版）"""
    # 计算梯度
    Ix = _sobel_x(image)
    Iy = _sobel_y(image)

    return {'image': image, 'Ix': Ix, 'Iy': Iy}


def _update_flow(prev_poly: dict, next_poly: dict,
                 flow: np.ndarray, winsize: int) -> np.ndarray:
    """更新光流（简化版）"""
    Ix = prev_poly['Ix']
    Iy = prev_poly['Iy']
    It = next_poly['image'] - prev_poly['image']

    # 简化的 Lucas-Kanade 更新
    half_win = winsize // 2
    h, w = Ix.shape

    new_flow = flow.copy()

    for y in range(half_win, h - half_win):
        for x in range(half_win, w - half_win):
            Ix_win = Ix[y-half_win:y+half_win+1, x-half_win:x+half_win+1]
            Iy_win = Iy[y-half_win:y+half_win+1, x-half_win:x+half_win+1]
            It_win = It[y-half_win:y+half_win+1, x-half_win:x+half_win+1]

            A = np.array([
                [np.sum(Ix_win ** 2), np.sum(Ix_win * Iy_win)],
                [np.sum(Ix_win * Iy_win), np.sum(Iy_win ** 2)]
            ])

            b = np.array([
                -np.sum(Ix_win * It_win),
                -np.sum(Iy_win * It_win)
            ])

            det = np.linalg.det(A)
            if abs(det) > 1e-6:
                v = np.linalg.solve(A, b)
                new_flow[y, x] = flow[y, x] + v

    return new_flow


def _hsv_to_rgb(h: np.ndarray, s: np.ndarray, v: np.ndarray) -> np.ndarray:
    """HSV 到 RGB 转换"""
    c = v * s
    x = c * (1 - np.abs((h * 6) % 2 - 1))
    m = v - c

    h6 = (h * 6).astype(int) % 6

    rgb = np.zeros(h.shape + (3,))

    mask = h6 == 0
    rgb[mask] = np.stack([c[mask], x[mask], np.zeros_like(c[mask])], axis=-1)
    mask = h6 == 1
    rgb[mask] = np.stack([x[mask], c[mask], np.zeros_like(c[mask])], axis=-1)
    mask = h6 == 2
    rgb[mask] = np.stack([np.zeros_like(c[mask]), c[mask], x[mask]], axis=-1)
    mask = h6 == 3
    rgb[mask] = np.stack([np.zeros_like(c[mask]), x[mask], c[mask]], axis=-1)
    mask = h6 == 4
    rgb[mask] = np.stack([x[mask], np.zeros_like(c[mask]), c[mask]], axis=-1)
    mask = h6 == 5
    rgb[mask] = np.stack([c[mask], np.zeros_like(c[mask]), x[mask]], axis=-1)

    rgb += m[:, :, np.newaxis]

    return rgb
