"""
HaLa 图像处理 - 特征检测

提供角点检测、斑点检测、特征描述、模板匹配等功能。
所有实现仅依赖 numpy，从零实现 Harris、HOG、LBP 等算法。
"""

import numpy as np
from dataclasses import dataclass
from typing import Dict, List, Optional, Tuple, Union


# ============ 辅助函数 ============

def _gaussian_kernel_2d(sigma, truncate=4.0):
    """生成二维高斯核"""
    radius = int(truncate * sigma + 0.5)
    if radius < 1:
        radius = 1
    x = np.arange(-radius, radius + 1, dtype=np.float64)
    k1d = np.exp(-0.5 * (x / sigma) ** 2)
    k1d /= k1d.sum()
    return np.outer(k1d, k1d)


def _correlate2d(image, kernel):
    """二维相关（不翻转核），mode='same'，reflect 填充"""
    image = image.astype(np.float64)
    kernel = kernel.astype(np.float64)
    kh, kw = kernel.shape
    ih, iw = image.shape
    ph, pw = kh // 2, kw // 2

    padded = np.pad(image, ((ph, ph), (pw, pw)), mode='reflect')

    shape = (ih, iw, kh, kw)
    strides = padded.strides * 2
    windows = np.lib.stride_tricks.as_strided(padded, shape=shape, strides=strides)

    return np.einsum('ijkl,kl->ij', windows, kernel)


def _gaussian_smooth(image, sigma):
    """高斯平滑"""
    if sigma <= 0:
        return image.astype(np.float64)
    k = _gaussian_kernel_2d(sigma)
    return _correlate2d(image, k)


def _nms_peaks(response, min_distance=5, threshold_rel=0.1, num_peaks=None):
    """非极大值抑制提取峰值坐标"""
    h, w = response.shape
    threshold = threshold_rel * response.max()

    # 局部最大值检测
    pad = min_distance
    padded = np.pad(response, pad, mode='constant', constant_values=-np.inf)

    peaks = []
    for i in range(pad, pad + h):
        for j in range(pad, pad + w):
            val = padded[i, j]
            if val < threshold:
                continue
            region = padded[i - pad:i + pad + 1, j - pad:j + pad + 1]
            if val >= region.max():
                peaks.append((i - pad, j - pad, val))

    # 按响应值排序
    peaks.sort(key=lambda p: p[2], reverse=True)

    if num_peaks is not None:
        peaks = peaks[:num_peaks]

    if not peaks:
        return np.empty((0, 2), dtype=np.int64)

    coords = np.array([(p[0], p[1]) for p in peaks], dtype=np.int64)
    return coords


# ============ 角点检测 ============

def corner_harris(image: np.ndarray, k: float = 0.05, sigma: float = 1.0) -> np.ndarray:
    """
    Harris 角点检测

    计算 Harris 角点响应函数：R = det(M) - k * trace(M)^2
    其中 M 是结构张量（梯度外积的高斯加权和）。

    参数
    ----
    image : ndarray
        输入灰度图像
    k : float
        Harris 参数（通常 0.04-0.06）
    sigma : float
        高斯平滑参数

    返回
    ----
    response : ndarray
        角点响应图像

    示例
    ----
    >>> response = corner_harris(gray_img)
    >>> corners = np.argwhere(response > 0.01 * response.max())
    """
    img = image.astype(np.float64)

    # Sobel 梯度
    kx = np.array([[-1, 0, 1],
                    [-2, 0, 2],
                    [-1, 0, 1]], dtype=np.float64)
    ky = np.array([[-1, -2, -1],
                    [0,  0,  0],
                    [1,  2,  1]], dtype=np.float64)

    Ix = _correlate2d(img, kx)
    Iy = _correlate2d(img, ky)

    # 结构张量分量
    Ixx = Ix * Ix
    Iyy = Iy * Iy
    Ixy = Ix * Iy

    # 高斯加权
    Sxx = _gaussian_smooth(Ixx, sigma)
    Syy = _gaussian_smooth(Iyy, sigma)
    Sxy = _gaussian_smooth(Ixy, sigma)

    # Harris 响应
    det = Sxx * Syy - Sxy * Sxy
    trace = Sxx + Syy
    response = det - k * trace * trace

    return response


def corner_shi_tomasi(image: np.ndarray, sigma: float = 1.0) -> np.ndarray:
    """
    Shi-Tomasi 角点检测

    使用结构张量的最小特征值作为角点响应。

    参数
    ----
    image : ndarray
        输入灰度图像
    sigma : float
        高斯平滑参数

    返回
    ----
    response : ndarray
        角点响应图像（最小特征值）
    """
    img = image.astype(np.float64)

    kx = np.array([[-1, 0, 1],
                    [-2, 0, 2],
                    [-1, 0, 1]], dtype=np.float64)
    ky = np.array([[-1, -2, -1],
                    [0,  0,  0],
                    [1,  2,  1]], dtype=np.float64)

    Ix = _correlate2d(img, kx)
    Iy = _correlate2d(img, ky)

    Sxx = _gaussian_smooth(Ix * Ix, sigma)
    Syy = _gaussian_smooth(Iy * Iy, sigma)
    Sxy = _gaussian_smooth(Ix * Iy, sigma)

    # 最小特征值: lambda_min = (trace - sqrt(trace^2 - 4*det)) / 2
    trace = Sxx + Syy
    det = Sxx * Syy - Sxy * Sxy
    discriminant = np.maximum(trace * trace - 4 * det, 0)
    lambda_min = (trace - np.sqrt(discriminant)) / 2.0

    return lambda_min


# ============ 斑点检测 ============

def blob_dog(image: np.ndarray, min_sigma: float = 1, max_sigma: float = 50,
             sigma_ratio: float = 1.6, threshold: float = 0.5) -> np.ndarray:
    """
    高斯差分 (DoG) 斑点检测

    在不同尺度的高斯差分中检测极值点。

    参数
    ----
    image : ndarray
        输入灰度图像
    min_sigma : float
        最小标准差
    max_sigma : float
        最大标准差
    sigma_ratio : float
        相邻尺度的比率
    threshold : float
        检测阈值

    返回
    ----
    blobs : ndarray
        斑点数组 (N, 3)，每行为 (y, x, sigma)

    示例
    ----
    >>> blobs = blob_dog(gray_img, max_sigma=30)
    """
    img = image.astype(np.float64)

    # 生成尺度序列
    sigmas = []
    s = min_sigma
    while s <= max_sigma:
        sigmas.append(s)
        s *= sigma_ratio
    sigmas = np.array(sigmas)

    if len(sigmas) < 2:
        return np.empty((0, 3), dtype=np.float64)

    # 计算各尺度的高斯平滑
    gaussian_images = [_gaussian_smooth(img, s) for s in sigmas]

    # 高斯差分
    dog_images = []
    for i in range(len(gaussian_images) - 1):
        dog = gaussian_images[i + 1] - gaussian_images[i]
        # 尺度归一化
        dog *= sigmas[i]
        dog_images.append(dog)

    dog_stack = np.stack(dog_images, axis=0)

    # 在 3D 空间中检测极值
    blobs = []
    n_scales, h, w = dog_stack.shape

    for s in range(1, n_scales - 1):
        for i in range(1, h - 1):
            for j in range(1, w - 1):
                val = dog_stack[s, i, j]
                if abs(val) < threshold:
                    continue
                # 26 邻域
                cube = dog_stack[s - 1:s + 2, i - 1:i + 2, j - 1:j + 2]
                if val == cube.max() or val == cube.min():
                    blobs.append((i, j, sigmas[s]))

    if not blobs:
        return np.empty((0, 3), dtype=np.float64)

    return np.array(blobs, dtype=np.float64)


def blob_log(image: np.ndarray, min_sigma: float = 1, max_sigma: float = 50,
             num_sigma: int = 10, threshold: float = 0.2) -> np.ndarray:
    """
    拉普拉斯高斯 (LoG) 斑点检测

    使用尺度归一化的 LoG 响应检测斑点。

    参数
    ----
    image : ndarray
        输入灰度图像
    min_sigma : float
        最小标准差
    max_sigma : float
        最大标准差
    num_sigma : int
        尺度数量
    threshold : float
        检测阈值

    返回
    ----
    blobs : ndarray
        斑点数组 (N, 3)，每行为 (y, x, sigma)
    """
    img = image.astype(np.float64)

    sigmas = np.linspace(min_sigma, max_sigma, num_sigma)

    # 使用 DoG 近似 LoG
    log_images = []
    for s in sigmas:
        # LoG 近似：sigma^2 * laplacian(gaussian(img, sigma))
        smoothed = _gaussian_smooth(img, s)
        lap_kernel = np.array([[0,  1, 0],
                                [1, -4, 1],
                                [0,  1, 0]], dtype=np.float64)
        lap = _correlate2d(smoothed, lap_kernel)
        # 尺度归一化
        log_images.append(lap * s * s)

    log_stack = np.stack(log_images, axis=0)

    # 检测极值
    blobs = []
    n_scales, h, w = log_stack.shape

    for s in range(1, n_scales - 1):
        for i in range(1, h - 1):
            for j in range(1, w - 1):
                val = log_stack[s, i, j]
                if abs(val) < threshold:
                    continue
                cube = log_stack[s - 1:s + 2, i - 1:i + 2, j - 1:j + 2]
                if val == cube.max() or val == cube.min():
                    blobs.append((i, j, sigmas[s]))

    if not blobs:
        return np.empty((0, 3), dtype=np.float64)

    return np.array(blobs, dtype=np.float64)


def blob_doh(image: np.ndarray, min_sigma: float = 1, max_sigma: float = 30,
             num_sigma: int = 10, threshold: float = 0.01) -> np.ndarray:
    """
    Hessian 行列式 (DoH) 斑点检测

    使用 Hessian 矩阵行列式检测斑点。

    参数
    ----
    image : ndarray
        输入灰度图像
    min_sigma : float
        最小标准差
    max_sigma : float
        最大标准差
    num_sigma : int
        尺度数量
    threshold : float
        检测阈值

    返回
    ----
    blobs : ndarray
        斑点数组 (N, 3)，每行为 (y, x, sigma)
    """
    img = image.astype(np.float64)

    sigmas = np.linspace(min_sigma, max_sigma, num_sigma)

    # 二阶导数核
    dxx_kernel = np.array([[1, -2, 1]], dtype=np.float64)
    dyy_kernel = np.array([[1], [-2], [1]], dtype=np.float64)
    dxy_kernel = np.array([[1, 0, -1],
                            [0, 0,  0],
                            [-1, 0, 1]], dtype=np.float64) * 0.25

    doh_images = []
    for s in sigmas:
        smoothed = _gaussian_smooth(img, s)
        Hxx = _correlate2d(smoothed, dxx_kernel)
        Hyy = _correlate2d(smoothed, dyy_kernel)
        Hxy = _correlate2d(smoothed, dxy_kernel)

        # Hessian 行列式（尺度归一化）
        det_H = (Hxx * Hyy - Hxy * Hxy) * s ** 4
        doh_images.append(det_H)

    doh_stack = np.stack(doh_images, axis=0)

    # 检测极值
    blobs = []
    n_scales, h, w = doh_stack.shape

    for s_idx in range(1, n_scales - 1):
        for i in range(1, h - 1):
            for j in range(1, w - 1):
                val = doh_stack[s_idx, i, j]
                if val < threshold:
                    continue
                cube = doh_stack[s_idx - 1:s_idx + 2, i - 1:i + 2, j - 1:j + 2]
                if val == cube.max():
                    blobs.append((i, j, sigmas[s_idx]))

    if not blobs:
        return np.empty((0, 3), dtype=np.float64)

    return np.array(blobs, dtype=np.float64)


# ============ 特征描述 ============

def hog(image: np.ndarray, orientations: int = 9, pixels_per_cell: Tuple = (8, 8),
        cells_per_block: Tuple = (3, 3), visualize: bool = False,
        feature_vector: bool = True) -> Union[np.ndarray, Tuple[np.ndarray, np.ndarray]]:
    """
    方向梯度直方图 (HOG) 特征

    参数
    ----
    image : ndarray
        输入灰度图像
    orientations : int
        方向 bin 数量
    pixels_per_cell : tuple
        每个 cell 的像素数 (cy, cx)
    cells_per_block : tuple
        每个 block 的 cell 数 (by, bx)
    visualize : bool
        是否返回可视化图像
    feature_vector : bool
        是否返回一维特征向量

    返回
    ----
    features : ndarray
        HOG 特征
    hog_image : ndarray (如果 visualize=True)
        可视化图像

    示例
    ----
    >>> features, hog_img = hog(gray_img, visualize=True)
    """
    img = image.astype(np.float64)
    h, w = img.shape

    cy, cx = pixels_per_cell
    by, bx = cells_per_block

    # 梯度
    kx = np.array([[-1, 0, 1]], dtype=np.float64)
    ky = np.array([[-1], [0], [1]], dtype=np.float64)
    gx = _correlate2d(img, kx)
    gy = _correlate2d(img, ky)

    magnitude = np.hypot(gx, gy)
    angle = np.rad2deg(np.arctan2(gy, gx)) % 180  # 无符号方向 [0, 180)

    # Cell 数量
    n_cells_y = h // cy
    n_cells_x = w // cx

    # 计算每个 cell 的方向直方图
    hist = np.zeros((n_cells_y, n_cells_x, orientations), dtype=np.float64)
    bin_width = 180.0 / orientations

    for ci in range(n_cells_y):
        for cj in range(n_cells_x):
            r0, r1 = ci * cy, (ci + 1) * cy
            c0, c1 = cj * cx, (cj + 1) * cx

            cell_mag = magnitude[r0:r1, c0:c1]
            cell_ang = angle[r0:r1, c0:c1]

            for ori in range(orientations):
                lo = ori * bin_width
                hi = (ori + 1) * bin_width
                mask = (cell_ang >= lo) & (cell_ang < hi)
                hist[ci, cj, ori] = np.sum(cell_mag[mask])

    # Block 归一化 (L2-norm)
    n_blocks_y = n_cells_y - by + 1
    n_blocks_x = n_cells_x - bx + 1

    if n_blocks_y <= 0 or n_blocks_x <= 0:
        features = hist.ravel()
        if visualize:
            return features, np.zeros_like(img)
        return features

    normalized = []
    for bi in range(n_blocks_y):
        for bj in range(n_blocks_x):
            block = hist[bi:bi + by, bj:bj + bx].ravel()
            norm = np.sqrt(np.sum(block ** 2) + 1e-6)
            normalized.append(block / norm)

    features = np.concatenate(normalized)

    if not feature_vector:
        features = np.array(normalized).reshape(n_blocks_y, n_blocks_x, -1)

    if visualize:
        # 简单可视化：在每个 cell 中画方向线
        hog_image = np.zeros_like(img)
        center_angles = np.arange(orientations) * bin_width + bin_width / 2.0

        for ci in range(n_cells_y):
            for cj in range(n_cells_x):
                center_y = ci * cy + cy // 2
                center_x = cj * cx + cx // 2

                for ori in range(orientations):
                    strength = hist[ci, cj, ori]
                    if strength < 1e-6:
                        continue
                    ang_rad = np.deg2rad(center_angles[ori])
                    dx = np.cos(ang_rad) * strength
                    dy = np.sin(ang_rad) * strength
                    length = min(cy, cx) // 2

                    # 画线（简化：只设置端点附近像素）
                    for t in np.linspace(-0.5, 0.5, length):
                        py = int(center_y + t * dy / (np.abs(dy) + 1e-6) * length)
                        px = int(center_x + t * dx / (np.abs(dx) + 1e-6) * length)
                        if 0 <= py < h and 0 <= px < w:
                            hog_image[py, px] = max(hog_image[py, px], strength)

        # 归一化可视化
        if hog_image.max() > 0:
            hog_image = hog_image / hog_image.max()

        return features, hog_image

    return features


def lbp(image: np.ndarray, P: int = 8, R: float = 1.0, method: str = 'default') -> np.ndarray:
    """
    局部二值模式 (LBP) 特征

    对每个像素，比较其与圆形邻域上 P 个采样点的灰度值，
    生成二进制编码。

    参数
    ----
    image : ndarray
        输入灰度图像
    P : int
        采样点数量
    R : float
        采样半径
    method : str
        方法: 'default' (标准 LBP), 'uniform' (均匀 LBP)

    返回
    ----
    lbp_image : ndarray
        LBP 特征图像

    示例
    ----
    >>> lbp_img = lbp(gray_img, P=8, R=1)
    >>> hist, _ = np.histogram(lbp_img, bins=256)
    """
    img = image.astype(np.float64)
    h, w = img.shape

    # 采样点坐标（圆形分布）
    angles = np.array([2 * np.pi * p / P for p in range(P)])
    sample_y = -R * np.cos(angles)  # 注意：图像 y 轴向下
    sample_x = R * np.sin(angles)

    result = np.zeros((h, w), dtype=np.float64)

    for p in range(P):
        sy, sx = sample_y[p], sample_x[p]

        # 双线性插值获取采样点值
        fy = np.floor(sy).astype(int)
        fx = np.floor(sx).astype(int)
        cy_ = fy + 1
        cx_ = fx + 1
        ty = sy - fy
        tx = sx - fx

        for i in range(max(0, -fy), min(h, h - cy_)):
            for j in range(max(0, -fx), min(w, w - cx_)):
                # 双线性插值
                val = ((1 - ty) * (1 - tx) * img[i + fy, j + fx] +
                       ty * (1 - tx) * img[i + cy_, j + fx] +
                       (1 - ty) * tx * img[i + fy, j + cx_] +
                       ty * tx * img[i + cy_, j + cx_])

                if val >= img[i, j]:
                    result[i, j] += 2 ** p

    if method == 'uniform':
        # 均匀 LBP：计算 0-1 和 1-0 转换次数
        uniform = np.zeros_like(result)
        for i in range(h):
            for j in range(w):
                code = int(result[i, j])
                # 计算转换次数
                binary = format(code, f'0{P}b')
                transitions = sum(binary[k] != binary[(k + 1) % P]
                                  for k in range(P))
                if transitions <= 2:
                    uniform[i, j] = result[i, j]
                else:
                    uniform[i, j] = P + 1  # 非均匀模式
        return uniform

    return result


# ============ 模板匹配 ============

def _prepare_template_match_arrays(image: np.ndarray,
                                   template: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    img = np.asarray(image, dtype=np.float64)
    tmpl = np.asarray(template, dtype=np.float64)

    if img.ndim not in (2, 3) or tmpl.ndim not in (2, 3):
        raise ValueError("image and template must be 2D or 3D arrays")
    if img.ndim != tmpl.ndim:
        raise ValueError("image and template must have the same number of dimensions")
    if img.ndim == 3 and img.shape[2] != tmpl.shape[2]:
        raise ValueError("image and template must have the same channel count")

    return img, tmpl


def _pad_template_match_input(image: np.ndarray,
                              template_shape: Tuple[int, int],
                              mode: str) -> np.ndarray:
    th, tw = template_shape
    ph, pw = th // 2, tw // 2
    return np.pad(image, ((ph, th - 1 - ph), (pw, tw - 1 - pw)), mode=mode)


def _match_template_ncc_single(image: np.ndarray,
                               template: np.ndarray,
                               pad_input: bool = False,
                               mode: str = 'constant') -> np.ndarray:
    img = np.asarray(image, dtype=np.float64)
    tmpl = np.asarray(template, dtype=np.float64)

    if pad_input:
        img = _pad_template_match_input(img, tmpl.shape, mode)

    th, tw = tmpl.shape
    ih, iw = img.shape
    out_h = ih - th + 1
    out_w = iw - tw + 1

    if out_h <= 0 or out_w <= 0:
        return np.zeros((0, 0), dtype=np.float64)

    tmpl_mean = tmpl.mean()
    tmpl_centered = tmpl - tmpl_mean
    tmpl_norm = np.sqrt(np.sum(tmpl_centered ** 2))

    if tmpl_norm < 1e-10:
        return np.zeros((out_h, out_w), dtype=np.float64)

    result = np.zeros((out_h, out_w), dtype=np.float64)
    img_integral = np.cumsum(np.cumsum(img, axis=0), axis=1)
    img2_integral = np.cumsum(np.cumsum(img ** 2, axis=0), axis=1)

    def _rect_sum(integral, r0, c0, r1, c1):
        s = integral[r1, c1]
        if r0 > 0:
            s -= integral[r0 - 1, c1]
        if c0 > 0:
            s -= integral[r1, c0 - 1]
        if r0 > 0 and c0 > 0:
            s += integral[r0 - 1, c0 - 1]
        return s

    n = th * tw

    for i in range(out_h):
        for j in range(out_w):
            win_sum = _rect_sum(img_integral, i, j, i + th - 1, j + tw - 1)
            win_sum2 = _rect_sum(img2_integral, i, j, i + th - 1, j + tw - 1)
            win_mean = win_sum / n
            win_var = win_sum2 / n - win_mean ** 2
            win_std = np.sqrt(max(win_var, 0.0)) * np.sqrt(n)

            if win_std < 1e-10:
                result[i, j] = 0.0
                continue

            window = img[i:i + th, j:j + tw]
            result[i, j] = np.sum((window - win_mean) * tmpl_centered) / (win_std * tmpl_norm)

    return result


def _match_template_ssd_single(image: np.ndarray,
                               template: np.ndarray,
                               pad_input: bool = False,
                               mode: str = 'constant') -> np.ndarray:
    img = np.asarray(image, dtype=np.float64)
    tmpl = np.asarray(template, dtype=np.float64)

    if pad_input:
        img = _pad_template_match_input(img, tmpl.shape, mode)

    th, tw = tmpl.shape
    ih, iw = img.shape
    out_h = ih - th + 1
    out_w = iw - tw + 1

    if out_h <= 0 or out_w <= 0:
        return np.zeros((0, 0), dtype=np.float64)

    result = np.zeros((out_h, out_w), dtype=np.float64)
    for i in range(out_h):
        for j in range(out_w):
            diff = img[i:i + th, j:j + tw] - tmpl
            result[i, j] = np.sum(diff * diff)

    return result


def match_template(image: np.ndarray, template: np.ndarray,
                   pad_input: bool = False, mode: str = 'constant') -> np.ndarray:
    """
    归一化互相关模板匹配

    参数
    ----
    image : ndarray
        输入图像
    template : ndarray
        模板图像
    pad_input : bool
        是否填充输入使输出与输入同大小
    mode : str
        填充模式

    返回
    ----
    result : ndarray
        匹配结果（归一化相关系数图，值范围 [-1, 1]）

    示例
    ----
    >>> result = match_template(image, template)
    >>> y, x = np.unravel_index(np.argmax(result), result.shape)
    """
    img, tmpl = _prepare_template_match_arrays(image, template)

    if img.ndim == 3:
        # 多通道：对每个通道计算后取平均
        results = [
            _match_template_ncc_single(img[:, :, c], tmpl[:, :, c], pad_input, mode)
            for c in range(img.shape[2])
        ]
        return np.mean(np.stack(results, axis=0), axis=0)

    return _match_template_ncc_single(img, tmpl, pad_input, mode)

    # 模板统计
    tmpl_mean = tmpl.mean()
    tmpl_centered = tmpl - tmpl_mean
    tmpl_norm = np.sqrt(np.sum(tmpl_centered ** 2))

    if tmpl_norm < 1e-10:
        return np.zeros((out_h, out_w), dtype=np.float64)

    # 滑动窗口归一化互相关
    result = np.zeros((out_h, out_w), dtype=np.float64)

    # 使用积分图加速均值和方差计算
    img_integral = np.cumsum(np.cumsum(img, axis=0), axis=1)
    img2_integral = np.cumsum(np.cumsum(img ** 2, axis=0), axis=1)

    def _rect_sum(integral, r0, c0, r1, c1):
        """计算矩形区域和"""
        s = integral[r1, c1]
        if r0 > 0:
            s -= integral[r0 - 1, c1]
        if c0 > 0:
            s -= integral[r1, c0 - 1]
        if r0 > 0 and c0 > 0:
            s += integral[r0 - 1, c0 - 1]
        return s

    n = th * tw

    for i in range(out_h):
        for j in range(out_w):
            # 窗口统计
            win_sum = _rect_sum(img_integral, i, j, i + th - 1, j + tw - 1)
            win_sum2 = _rect_sum(img2_integral, i, j, i + th - 1, j + tw - 1)
            win_mean = win_sum / n
            win_var = win_sum2 / n - win_mean ** 2
            win_std = np.sqrt(max(win_var, 0)) * np.sqrt(n)

            if win_std < 1e-10:
                result[i, j] = 0
                continue

            # 互相关
            window = img[i:i + th, j:j + tw]
            ncc = np.sum((window - win_mean) * tmpl_centered) / (win_std * tmpl_norm)
            result[i, j] = ncc

    return result


def match_template_ssd(image: np.ndarray, template: np.ndarray,
                       pad_input: bool = False, mode: str = 'constant') -> np.ndarray:
    img, tmpl = _prepare_template_match_arrays(image, template)

    if img.ndim == 3:
        results = [
            _match_template_ssd_single(img[:, :, c], tmpl[:, :, c], pad_input, mode)
            for c in range(img.shape[2])
        ]
        return np.sum(np.stack(results, axis=0), axis=0)

    return _match_template_ssd_single(img, tmpl, pad_input, mode)


# ============ Topic 08: Registration, stitching, and blending ============

@dataclass(frozen=True)
class RegistrationResult:
    tx: float
    ty: float
    rotation: float
    scale: float
    matrix: np.ndarray
    error: float
    inlier_count: int
    total_matches: int

    def to_dict(self) -> Dict[str, object]:
        return {
            "tx": float(self.tx),
            "ty": float(self.ty),
            "rotation": float(self.rotation),
            "scale": float(self.scale),
            "matrix": np.asarray(self.matrix, dtype=np.float64).tolist(),
            "error": float(self.error),
            "inlier_count": int(self.inlier_count),
            "total_matches": int(self.total_matches),
        }


def _identity_registration(total_matches: int = 0, error: float = np.inf) -> RegistrationResult:
    matrix = np.eye(3, dtype=np.float64)
    return RegistrationResult(
        tx=0.0,
        ty=0.0,
        rotation=0.0,
        scale=1.0,
        matrix=matrix,
        error=float(error),
        inlier_count=0,
        total_matches=int(total_matches),
    )


def _registration_from_matrix(matrix: np.ndarray,
                              *,
                              error: float,
                              inlier_count: int,
                              total_matches: int) -> RegistrationResult:
    H = np.asarray(matrix, dtype=np.float64)
    if H.shape != (3, 3) or not np.all(np.isfinite(H)):
        return _identity_registration(total_matches=total_matches, error=error)
    if abs(H[2, 2]) > 1e-12:
        H = H / H[2, 2]
    scale = float(np.hypot(H[0, 0], H[1, 0]))
    rotation = float(np.arctan2(H[1, 0], H[0, 0])) if scale > 1e-12 else 0.0
    return RegistrationResult(
        tx=float(H[0, 2]),
        ty=float(H[1, 2]),
        rotation=rotation,
        scale=scale if scale > 1e-12 else 1.0,
        matrix=H,
        error=float(error),
        inlier_count=int(inlier_count),
        total_matches=int(total_matches),
    )


def _as_gray_float(image: np.ndarray) -> np.ndarray:
    img = np.asarray(image, dtype=np.float64)
    if img.ndim == 2:
        return img
    if img.ndim != 3:
        raise ValueError("expected a 2D or 3D image")
    if img.shape[2] >= 3:
        return 0.299 * img[..., 0] + 0.587 * img[..., 1] + 0.114 * img[..., 2]
    return img[..., 0]


def _extract_patch_descriptors(image: np.ndarray,
                               max_features: int = 500,
                               patch_radius: int = 4) -> Tuple[np.ndarray, np.ndarray]:
    gray = _as_gray_float(image)
    response = corner_harris(gray, k=0.04, sigma=1.2)
    coords = _nms_peaks(
        response,
        min_distance=max(2, patch_radius),
        threshold_rel=0.05,
        num_peaks=max_features * 4,
    )
    if coords.size == 0:
        return np.empty((0, 2), dtype=np.float64), np.empty((0, 0), dtype=np.float64)

    pad = patch_radius
    size = 2 * pad + 1
    padded = np.pad(gray, pad, mode='reflect')
    points: List[Tuple[float, float]] = []
    descs: List[np.ndarray] = []

    for y, x in coords:
        patch = padded[y:y + size, x:x + size]
        if patch.shape != (size, size):
            continue
        patch = patch.astype(np.float64, copy=False)
        patch = patch - patch.mean()
        norm = np.linalg.norm(patch.ravel())
        if norm < 1e-8:
            continue
        descs.append((patch / norm).ravel())
        points.append((float(x), float(y)))
        if len(points) >= max_features:
            break

    if not points:
        return np.empty((0, 2), dtype=np.float64), np.empty((0, size * size), dtype=np.float64)

    return np.asarray(points, dtype=np.float64), np.asarray(descs, dtype=np.float64)


def _match_descriptors(desc_a: np.ndarray,
                       desc_b: np.ndarray,
                       *,
                       ratio: float = 0.85,
                       max_matches: Optional[int] = None) -> np.ndarray:
    if desc_a.size == 0 or desc_b.size == 0:
        return np.empty((0, 2), dtype=np.int32)
    if desc_b.shape[0] < 2:
        return np.empty((0, 2), dtype=np.int32)

    similarity = np.clip(desc_a @ desc_b.T, -1.0, 1.0)
    distance = 2.0 - 2.0 * similarity
    candidates = []

    for idx_a in range(distance.shape[0]):
        order = np.argsort(distance[idx_a])[:2]
        best_j, second_j = int(order[0]), int(order[1])
        best_d = float(distance[idx_a, best_j])
        second_d = float(distance[idx_a, second_j])
        if best_d < ratio * (second_d + 1e-12):
            candidates.append((best_d, idx_a, best_j))

    candidates.sort(key=lambda item: item[0])
    used_b = set()
    matches = []
    for _, idx_a, idx_b in candidates:
        if idx_b in used_b:
            continue
        used_b.add(idx_b)
        matches.append((idx_a, idx_b))
        if max_matches is not None and len(matches) >= max_matches:
            break

    if not matches:
        return np.empty((0, 2), dtype=np.int32)
    return np.asarray(matches, dtype=np.int32)


def _normalize_homography_points(points: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    pts = np.asarray(points, dtype=np.float64)
    centroid = pts.mean(axis=0)
    centered = pts - centroid
    radius = np.sqrt(np.sum(centered ** 2, axis=1))
    mean_radius = float(radius.mean())
    scale = np.sqrt(2.0) / max(mean_radius, 1e-12)
    T = np.array([
        [scale, 0.0, -scale * centroid[0]],
        [0.0, scale, -scale * centroid[1]],
        [0.0, 0.0, 1.0],
    ], dtype=np.float64)
    homog = np.column_stack([pts, np.ones(len(pts), dtype=np.float64)])
    normalized = (T @ homog.T).T[:, :2]
    return normalized, T


def _estimate_homography_dlt(src_points: np.ndarray, dst_points: np.ndarray) -> Optional[np.ndarray]:
    src = np.asarray(src_points, dtype=np.float64)
    dst = np.asarray(dst_points, dtype=np.float64)
    if src.shape != dst.shape or src.ndim != 2 or src.shape[1] != 2 or src.shape[0] < 4:
        return None

    src_norm, T_src = _normalize_homography_points(src)
    dst_norm, T_dst = _normalize_homography_points(dst)

    A = []
    for (x, y), (u, v) in zip(src_norm, dst_norm):
        A.append([-x, -y, -1.0, 0.0, 0.0, 0.0, u * x, u * y, u])
        A.append([0.0, 0.0, 0.0, -x, -y, -1.0, v * x, v * y, v])
    A = np.asarray(A, dtype=np.float64)

    try:
        # Keep the full right-singular basis so the 4-point 8x9 system
        # still exposes the nullspace homography vector in vh[-1].
        _, _, vh = np.linalg.svd(A, full_matrices=True)
    except np.linalg.LinAlgError:
        return None

    Hn = vh[-1].reshape(3, 3)

    H = np.linalg.inv(T_dst) @ Hn @ T_src
    if abs(H[2, 2]) < 1e-12:
        return None
    return H / H[2, 2]


def _project_points_homography(points: np.ndarray, H: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    pts = np.asarray(points, dtype=np.float64)
    homog = np.column_stack([pts, np.ones(len(pts), dtype=np.float64)])
    mapped = (np.asarray(H, dtype=np.float64) @ homog.T).T
    w = mapped[:, 2]
    valid = np.abs(w) > 1e-12
    out = np.zeros((len(pts), 2), dtype=np.float64)
    if np.any(valid):
        out[valid] = mapped[valid, :2] / w[valid, None]
    return out, valid


def ransac_homography(src_points: np.ndarray,
                      dst_points: np.ndarray,
                      threshold: float = 3.0,
                      max_iters: int = 512,
                      seed: int = 0) -> RegistrationResult:
    src = np.asarray(src_points, dtype=np.float64)
    dst = np.asarray(dst_points, dtype=np.float64)
    if src.shape != dst.shape or src.ndim != 2 or src.shape[1] != 2 or src.shape[0] < 4:
        return _identity_registration(total_matches=int(src.shape[0]) if src.ndim == 2 else 0)

    threshold = float(max(threshold, 1e-6))
    max_iters = int(max(max_iters, 1))
    rng = np.random.default_rng(seed)

    best_inliers: Optional[np.ndarray] = None
    best_H: Optional[np.ndarray] = None
    best_error = np.inf
    n_points = src.shape[0]

    for _ in range(max_iters):
        choice = rng.choice(n_points, size=4, replace=False)
        H = _estimate_homography_dlt(src[choice], dst[choice])
        if H is None:
            continue
        projected, valid = _project_points_homography(src, H)
        if not np.any(valid):
            continue
        error_sq = np.sum((projected - dst) ** 2, axis=1)
        error_sq[~valid] = np.inf
        inliers = error_sq <= threshold * threshold
        count = int(np.count_nonzero(inliers))
        if count < 4:
            continue
        rmse = float(np.sqrt(np.mean(error_sq[inliers])))
        if best_inliers is None or count > int(np.count_nonzero(best_inliers)) or (
            count == int(np.count_nonzero(best_inliers)) and rmse < best_error
        ):
            best_inliers = inliers
            best_H = H
            best_error = rmse

    if best_inliers is None or best_H is None:
        return _identity_registration(total_matches=n_points)

    refined_H = _estimate_homography_dlt(src[best_inliers], dst[best_inliers])
    if refined_H is None:
        refined_H = best_H

    projected, valid = _project_points_homography(src, refined_H)
    error_sq = np.sum((projected - dst) ** 2, axis=1)
    error_sq[~valid] = np.inf
    inliers = error_sq <= threshold * threshold
    count = int(np.count_nonzero(inliers))
    if count >= 4:
        rmse = float(np.sqrt(np.mean(error_sq[inliers])))
    else:
        inliers = best_inliers
        count = int(np.count_nonzero(best_inliers))
        rmse = best_error
        refined_H = best_H

    return _registration_from_matrix(
        refined_H,
        error=rmse,
        inlier_count=count,
        total_matches=n_points,
    )


def register_phase_correlation(reference: np.ndarray, moving: np.ndarray) -> RegistrationResult:
    ref = _as_gray_float(reference)
    mov = _as_gray_float(moving)
    h = min(ref.shape[0], mov.shape[0])
    w = min(ref.shape[1], mov.shape[1])
    if h <= 0 or w <= 0:
        return _identity_registration()

    ref = ref[:h, :w]
    mov = mov[:h, :w]

    F_ref = np.fft.fft2(ref)
    F_mov = np.fft.fft2(mov)
    cross_power = F_mov * np.conj(F_ref)
    cross_power /= np.maximum(np.abs(cross_power), 1e-12)
    correlation = np.fft.ifft2(cross_power)
    peak = np.unravel_index(np.argmax(np.abs(correlation)), correlation.shape)

    dy = int(peak[0])
    dx = int(peak[1])
    if dy > h // 2:
        dy -= h
    if dx > w // 2:
        dx -= w

    y0_ref = max(0, -dy)
    y1_ref = min(h, h - dy)
    x0_ref = max(0, -dx)
    x1_ref = min(w, w - dx)
    y0_mov = y0_ref + dy
    y1_mov = y1_ref + dy
    x0_mov = x0_ref + dx
    x1_mov = x1_ref + dx

    if y1_ref <= y0_ref or x1_ref <= x0_ref:
        error = np.inf
    else:
        ref_overlap = ref[y0_ref:y1_ref, x0_ref:x1_ref]
        mov_overlap = mov[y0_mov:y1_mov, x0_mov:x1_mov]
        ref_center = ref_overlap - ref_overlap.mean()
        mov_center = mov_overlap - mov_overlap.mean()
        denom = np.linalg.norm(ref_center.ravel()) * np.linalg.norm(mov_center.ravel())
        score = float(np.sum(ref_center * mov_center) / denom) if denom > 1e-12 else 0.0
        error = 1.0 - score

    H = np.array([
        [1.0, 0.0, float(dx)],
        [0.0, 1.0, float(dy)],
        [0.0, 0.0, 1.0],
    ], dtype=np.float64)
    return _registration_from_matrix(H, error=error, inlier_count=1, total_matches=1)


def register_features(reference: np.ndarray,
                      moving: np.ndarray,
                      max_features: int = 500,
                      ransac_threshold: float = 3.0,
                      ransac_iters: int = 512) -> RegistrationResult:
    ref = _as_gray_float(reference)
    mov = _as_gray_float(moving)

    pts_ref, desc_ref = _extract_patch_descriptors(ref, max_features=max_features)
    pts_mov, desc_mov = _extract_patch_descriptors(mov, max_features=max_features)
    if len(pts_ref) < 4 or len(pts_mov) < 4:
        return _identity_registration()

    matches = _match_descriptors(desc_ref, desc_mov, ratio=0.85, max_matches=max_features)
    if matches.shape[0] < 4:
        return _identity_registration(total_matches=int(matches.shape[0]))

    src = pts_ref[matches[:, 0]]
    dst = pts_mov[matches[:, 1]]
    result = ransac_homography(src, dst, threshold=ransac_threshold, max_iters=ransac_iters)
    return RegistrationResult(
        tx=result.tx,
        ty=result.ty,
        rotation=result.rotation,
        scale=result.scale,
        matrix=result.matrix,
        error=result.error,
        inlier_count=result.inlier_count,
        total_matches=int(matches.shape[0]),
    )


def _prepare_blend_mask(mask: np.ndarray, image_shape: Tuple[int, ...]) -> np.ndarray:
    m = np.asarray(mask, dtype=np.float64)
    if len(image_shape) == 2:
        if m.ndim == 3:
            m = m[..., 0]
        if m.shape != image_shape:
            raise ValueError("mask shape must match the image shape")
        return np.clip(m, 0.0, 1.0)

    if m.ndim == 2:
        m = m[..., np.newaxis]
    if m.ndim != 3 or m.shape[0] != image_shape[0] or m.shape[1] != image_shape[1]:
        raise ValueError("mask shape must match the image height and width")
    if m.shape[2] not in (1, image_shape[2]):
        raise ValueError("mask channel count must be 1 or match the image channel count")
    return np.clip(m, 0.0, 1.0)


def blend_alpha(img_a: np.ndarray, img_b: np.ndarray, mask: np.ndarray) -> np.ndarray:
    a = np.asarray(img_a, dtype=np.float64)
    b = np.asarray(img_b, dtype=np.float64)
    if a.shape != b.shape:
        raise ValueError("img_a and img_b must have the same shape")
    alpha = _prepare_blend_mask(mask, a.shape)
    return alpha * a + (1.0 - alpha) * b


def blend_linear(img_a: np.ndarray,
                 img_b: np.ndarray,
                 weight_a: np.ndarray,
                 weight_b: np.ndarray) -> np.ndarray:
    a = np.asarray(img_a, dtype=np.float64)
    b = np.asarray(img_b, dtype=np.float64)
    if a.shape != b.shape:
        raise ValueError("img_a and img_b must have the same shape")

    wa = np.maximum(_prepare_blend_mask(weight_a, a.shape), 0.0)
    wb = np.maximum(_prepare_blend_mask(weight_b, a.shape), 0.0)
    denom = wa + wb
    numer = wa * a + wb * b
    if a.ndim == 2:
        return np.where(denom > 1e-12, numer / np.maximum(denom, 1e-12), 0.5 * (a + b))
    return np.where(denom > 1e-12, numer / np.maximum(denom, 1e-12), 0.5 * (a + b))


def _pyr_down(image: np.ndarray) -> np.ndarray:
    img = np.asarray(image, dtype=np.float64)
    pad_h = img.shape[0] % 2
    pad_w = img.shape[1] % 2
    pad_spec = [(0, pad_h), (0, pad_w)]
    if img.ndim == 3:
        pad_spec.append((0, 0))
    padded = np.pad(img, pad_spec, mode='edge')
    if img.ndim == 2:
        return 0.25 * (
            padded[0::2, 0::2] + padded[1::2, 0::2] +
            padded[0::2, 1::2] + padded[1::2, 1::2]
        )
    return 0.25 * (
        padded[0::2, 0::2, :] + padded[1::2, 0::2, :] +
        padded[0::2, 1::2, :] + padded[1::2, 1::2, :]
    )


def _pyr_up(image: np.ndarray, target_shape: Tuple[int, ...]) -> np.ndarray:
    img = np.asarray(image, dtype=np.float64)
    up = np.repeat(np.repeat(img, 2, axis=0), 2, axis=1)
    target_h, target_w = target_shape[:2]
    if up.shape[0] < target_h or up.shape[1] < target_w:
        pad_spec = [
            (0, max(0, target_h - up.shape[0])),
            (0, max(0, target_w - up.shape[1])),
        ]
        if up.ndim == 3:
            pad_spec.append((0, 0))
        up = np.pad(up, pad_spec, mode='edge')
    slices = (slice(0, target_h), slice(0, target_w))
    if up.ndim == 3:
        slices += (slice(None),)
    return up[slices]


def _laplacian_pyramid(image: np.ndarray, num_levels: int) -> List[np.ndarray]:
    img = np.asarray(image, dtype=np.float64)
    levels = [img]
    for _ in range(1, max(1, num_levels)):
        if levels[-1].shape[0] <= 1 or levels[-1].shape[1] <= 1:
            break
        levels.append(_pyr_down(levels[-1]))

    laplacian = []
    for level in range(len(levels) - 1):
        expanded = _pyr_up(levels[level + 1], levels[level].shape)
        laplacian.append(levels[level] - expanded)
    laplacian.append(levels[-1])
    return laplacian


def _reconstruct_laplacian(levels: List[np.ndarray]) -> np.ndarray:
    current = np.asarray(levels[-1], dtype=np.float64)
    for level in range(len(levels) - 2, -1, -1):
        current = _pyr_up(current, levels[level].shape) + levels[level]
    return current


def blend_multiband(img_a: np.ndarray,
                    img_b: np.ndarray,
                    mask: np.ndarray,
                    num_levels: int = 5) -> np.ndarray:
    a = np.asarray(img_a, dtype=np.float64)
    b = np.asarray(img_b, dtype=np.float64)
    if a.shape != b.shape:
        raise ValueError("img_a and img_b must have the same shape")

    alpha = _prepare_blend_mask(mask, a.shape)
    if a.ndim == 3 and alpha.ndim == 2:
        alpha = alpha[..., np.newaxis]

    max_levels = 1
    h, w = a.shape[:2]
    while max_levels < max(1, num_levels) and h > 1 and w > 1:
        h = (h + 1) // 2
        w = (w + 1) // 2
        max_levels += 1

    if max_levels <= 1:
        return blend_alpha(a, b, alpha)

    lap_a = _laplacian_pyramid(a, max_levels)
    lap_b = _laplacian_pyramid(b, max_levels)
    gauss_mask = [alpha]
    for _ in range(1, max_levels):
        gauss_mask.append(_pyr_down(gauss_mask[-1]))

    blended_levels = []
    for la, lb, gm in zip(lap_a, lap_b, gauss_mask):
        if la.ndim == 3 and gm.ndim == 2:
            gm = gm[..., np.newaxis]
        blended_levels.append(gm * la + (1.0 - gm) * lb)

    return _reconstruct_laplacian(blended_levels)


def _support_mask(image: np.ndarray) -> np.ndarray:
    img = np.asarray(image, dtype=np.float64)
    if img.ndim == 2:
        return (np.abs(img) > 1e-12).astype(np.float64)
    return np.any(np.abs(img) > 1e-12, axis=2).astype(np.float64)


def _blend_feather_with_masks(img_a: np.ndarray,
                              img_b: np.ndarray,
                              mask_a: np.ndarray,
                              mask_b: np.ndarray,
                              feather_width: int = 31) -> np.ndarray:
    a = np.asarray(img_a, dtype=np.float64)
    b = np.asarray(img_b, dtype=np.float64)
    ma = np.asarray(mask_a, dtype=np.float64)
    mb = np.asarray(mask_b, dtype=np.float64)
    if a.shape != b.shape:
        raise ValueError("img_a and img_b must have the same shape")
    if ma.shape != a.shape[:2] or mb.shape != a.shape[:2]:
        raise ValueError("mask_a and mask_b must match image height and width")

    feather_width = max(int(feather_width), 1)
    out = np.zeros_like(a, dtype=np.float64)
    h, w = a.shape[:2]

    for y in range(h):
        row_a = ma[y] > 1e-8
        row_b = mb[y] > 1e-8
        overlap = np.flatnonzero(row_a & row_b)
        start = end = None
        if overlap.size:
            start = int(overlap[0])
            end = int(overlap[-1])
            half_band = max(1, feather_width // 2)
            seam = 0.5 * (start + end)
            t_start = max(start, int(np.floor(seam)) - half_band)
            t_end = min(end, int(np.floor(seam)) + half_band)
        else:
            t_start = t_end = None

        wa = np.zeros(w, dtype=np.float64)
        wb = np.zeros(w, dtype=np.float64)
        wa[row_a & ~row_b] = ma[y, row_a & ~row_b]
        wb[row_b & ~row_a] = mb[y, row_b & ~row_a]

        if overlap.size:
            both_idx = np.flatnonzero(row_a & row_b)
            if t_end is not None and t_start is not None and t_end > t_start:
                ramp_b = np.zeros_like(both_idx, dtype=np.float64)
                left_mask = both_idx <= t_start
                right_mask = both_idx >= t_end
                mid_mask = (~left_mask) & (~right_mask)
                ramp_b[left_mask] = 0.0
                ramp_b[right_mask] = 1.0
                ramp_b[mid_mask] = (both_idx[mid_mask] - t_start) / float(t_end - t_start)
            else:
                ramp_b = (both_idx >= end).astype(np.float64)
            wa[both_idx] = ma[y, both_idx] * (1.0 - ramp_b)
            wb[both_idx] = mb[y, both_idx] * ramp_b

        denom = wa + wb
        valid = denom > 1e-12
        if a.ndim == 2:
            out[y, valid] = (wa[valid] * a[y, valid] + wb[valid] * b[y, valid]) / denom[valid]
        else:
            out[y, valid, :] = (
                wa[valid, None] * a[y, valid, :] +
                wb[valid, None] * b[y, valid, :]
            ) / denom[valid, None]

    return out


def blend_feather(img_a: np.ndarray, img_b: np.ndarray, feather_width: int = 31) -> np.ndarray:
    a = np.asarray(img_a, dtype=np.float64)
    b = np.asarray(img_b, dtype=np.float64)
    if a.shape != b.shape:
        raise ValueError("img_a and img_b must have the same shape")
    return _blend_feather_with_masks(a, b, _support_mask(a), _support_mask(b), feather_width=feather_width)


def _warp_image_homography(image: np.ndarray,
                           H: np.ndarray,
                           output_shape: Tuple[int, int]) -> np.ndarray:
    img = np.asarray(image, dtype=np.float64)
    out_h, out_w = int(output_shape[0]), int(output_shape[1])
    if out_h <= 0 or out_w <= 0:
        raise ValueError("output_shape must be positive")

    try:
        H_inv = np.linalg.inv(np.asarray(H, dtype=np.float64))
    except np.linalg.LinAlgError:
        H_inv = np.eye(3, dtype=np.float64)

    ys, xs = np.indices((out_h, out_w), dtype=np.float64)
    homog = np.stack([xs.ravel(), ys.ravel(), np.ones(out_h * out_w, dtype=np.float64)], axis=0)
    src = H_inv @ homog
    w = src[2]
    valid = np.abs(w) > 1e-12
    src_x = np.zeros(out_h * out_w, dtype=np.float64)
    src_y = np.zeros(out_h * out_w, dtype=np.float64)
    src_x[valid] = src[0, valid] / w[valid]
    src_y[valid] = src[1, valid] / w[valid]

    x0 = np.floor(src_x).astype(np.int64)
    y0 = np.floor(src_y).astype(np.int64)
    x1 = x0 + 1
    y1 = y0 + 1
    fx = src_x - x0
    fy = src_y - y0

    inside = valid & (x0 >= 0) & (y0 >= 0) & (x1 < img.shape[1]) & (y1 < img.shape[0])
    out = np.zeros((out_h * out_w,) + (() if img.ndim == 2 else (img.shape[2],)), dtype=np.float64)
    if np.any(inside):
        idx = np.flatnonzero(inside)
        if img.ndim == 2:
            Ia = img[y0[idx], x0[idx]]
            Ib = img[y0[idx], x1[idx]]
            Ic = img[y1[idx], x0[idx]]
            Id = img[y1[idx], x1[idx]]
            out[idx] = (
                (1.0 - fy[idx]) * (1.0 - fx[idx]) * Ia +
                (1.0 - fy[idx]) * fx[idx] * Ib +
                fy[idx] * (1.0 - fx[idx]) * Ic +
                fy[idx] * fx[idx] * Id
            )
        else:
            Ia = img[y0[idx], x0[idx], :]
            Ib = img[y0[idx], x1[idx], :]
            Ic = img[y1[idx], x0[idx], :]
            Id = img[y1[idx], x1[idx], :]
            out[idx, :] = (
                (1.0 - fy[idx, None]) * (1.0 - fx[idx, None]) * Ia +
                (1.0 - fy[idx, None]) * fx[idx, None] * Ib +
                fy[idx, None] * (1.0 - fx[idx, None]) * Ic +
                fy[idx, None] * fx[idx, None] * Id
            )

    if img.ndim == 2:
        return out.reshape(out_h, out_w)
    return out.reshape(out_h, out_w, img.shape[2])


def _translation_homography(tx: float, ty: float) -> np.ndarray:
    return np.array([
        [1.0, 0.0, float(tx)],
        [0.0, 1.0, float(ty)],
        [0.0, 0.0, 1.0],
    ], dtype=np.float64)


def stitch_pair(left: np.ndarray,
                right: np.ndarray,
                max_features: int = 500,
                ransac_threshold: float = 3.0) -> np.ndarray:
    img_left = np.asarray(left, dtype=np.float64)
    img_right = np.asarray(right, dtype=np.float64)
    if img_left.ndim not in (2, 3) or img_right.ndim not in (2, 3):
        raise ValueError("left and right must be 2D or 3D images")
    if img_left.ndim != img_right.ndim:
        raise ValueError("left and right must have the same number of dimensions")
    if img_left.ndim == 3 and img_left.shape[2] != img_right.shape[2]:
        raise ValueError("left and right must have the same channel count")

    reg = register_features(
        _as_gray_float(img_right),
        _as_gray_float(img_left),
        max_features=max_features,
        ransac_threshold=ransac_threshold,
        ransac_iters=512,
    )
    if reg.inlier_count < 4 or not np.isfinite(reg.error) or reg.error > 8.0:
        reg = register_phase_correlation(_as_gray_float(img_right), _as_gray_float(img_left))

    H_right_to_left = np.asarray(reg.matrix, dtype=np.float64)

    h_left, w_left = img_left.shape[:2]
    h_right, w_right = img_right.shape[:2]
    left_corners = np.array([
        [0.0, 0.0],
        [w_left - 1.0, 0.0],
        [w_left - 1.0, h_left - 1.0],
        [0.0, h_left - 1.0],
    ], dtype=np.float64)
    right_corners = np.array([
        [0.0, 0.0],
        [w_right - 1.0, 0.0],
        [w_right - 1.0, h_right - 1.0],
        [0.0, h_right - 1.0],
    ], dtype=np.float64)
    mapped_right, valid = _project_points_homography(right_corners, H_right_to_left)
    if not np.all(valid):
        mapped_right = right_corners + np.array([reg.tx, reg.ty], dtype=np.float64)

    min_x = min(0.0, float(mapped_right[:, 0].min()))
    min_y = min(0.0, float(mapped_right[:, 1].min()))
    max_x = max(float(left_corners[:, 0].max()), float(mapped_right[:, 0].max()))
    max_y = max(float(left_corners[:, 1].max()), float(mapped_right[:, 1].max()))

    origin_x = np.floor(min_x)
    origin_y = np.floor(min_y)
    out_w = int(np.ceil(max_x) - origin_x + 1.0)
    out_h = int(np.ceil(max_y) - origin_y + 1.0)

    H_offset = _translation_homography(-origin_x, -origin_y)
    H_left_canvas = H_offset
    H_right_canvas = H_offset @ H_right_to_left

    left_canvas = _warp_image_homography(img_left, H_left_canvas, (out_h, out_w))
    right_canvas = _warp_image_homography(img_right, H_right_canvas, (out_h, out_w))
    left_mask = _warp_image_homography(np.ones((h_left, w_left), dtype=np.float64), H_left_canvas, (out_h, out_w))
    right_mask = _warp_image_homography(np.ones((h_right, w_right), dtype=np.float64), H_right_canvas, (out_h, out_w))

    return _blend_feather_with_masks(
        left_canvas,
        right_canvas,
        np.clip(left_mask, 0.0, 1.0),
        np.clip(right_mask, 0.0, 1.0),
        feather_width=48,
    )
