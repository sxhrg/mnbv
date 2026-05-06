"""
HaLa 图像处理 - 滤波

提供图像平滑、边缘检测、去噪等滤波功能。
所有实现仅依赖 numpy，从零实现卷积、高斯滤波、Canny 等算法。
"""

import numpy as np
from typing import Union, Tuple, Optional


# ============ 基础卷积 ============

def convolve2d(image: np.ndarray, kernel: np.ndarray, mode: str = 'same') -> np.ndarray:
    """
    二维卷积（从零实现）

    参数
    ----
    image : ndarray
        输入图像 (H, W) 或 (H, W, C)
    kernel : ndarray
        卷积核 (kH, kW)
    mode : str
        输出模式: 'same', 'full', 'valid'

    返回
    ----
    result : ndarray
        卷积结果
    """
    if image.ndim == 3:
        return np.stack([convolve2d(image[:, :, c], kernel, mode=mode)
                         for c in range(image.shape[2])], axis=-1)

    image = image.astype(np.float64)
    kernel = kernel.astype(np.float64)
    kh, kw = kernel.shape
    ih, iw = image.shape

    # 翻转核（卷积 = 相关 + 翻转核）
    kernel_flipped = kernel[::-1, ::-1]

    if mode == 'full':
        ph, pw = kh - 1, kw - 1
        out_h, out_w = ih + kh - 1, iw + kw - 1
    elif mode == 'valid':
        ph, pw = 0, 0
        out_h, out_w = ih - kh + 1, iw - kw + 1
    else:  # 'same'
        ph, pw = kh // 2, kw // 2
        out_h, out_w = ih, iw

    # 填充
    padded = np.pad(image, ((ph, kh - 1 - ph), (pw, kw - 1 - pw)), mode='constant')

    # 使用 stride tricks 构建滑动窗口视图以加速
    shape = (out_h, out_w, kh, kw)
    strides = padded.strides * 2
    windows = np.lib.stride_tricks.as_strided(padded, shape=shape, strides=strides)

    result = np.einsum('ijkl,kl->ij', windows, kernel_flipped)
    return result


def _correlate2d(image, kernel):
    """二维相关（不翻转核），mode='same'"""
    if image.ndim == 3:
        return np.stack([_correlate2d(image[:, :, c], kernel)
                         for c in range(image.shape[2])], axis=-1)

    image = image.astype(np.float64)
    kernel = kernel.astype(np.float64)
    kh, kw = kernel.shape
    ih, iw = image.shape
    ph, pw = kh // 2, kw // 2

    padded = np.pad(image, ((ph, ph), (pw, pw)), mode='reflect')

    shape = (ih, iw, kh, kw)
    strides = padded.strides * 2
    windows = np.lib.stride_tricks.as_strided(padded, shape=shape, strides=strides)

    result = np.einsum('ijkl,kl->ij', windows, kernel)
    return result


def _separable_convolve(image, kernel_row, kernel_col):
    """可分离卷积：先按行卷积，再按列卷积"""
    # 行方向
    kr = kernel_row.ravel().astype(np.float64)
    kc = kernel_col.ravel().astype(np.float64)

    temp = _correlate2d(image, kr.reshape(1, -1))
    result = _correlate2d(temp, kc.reshape(-1, 1))
    return result


# ============ 高斯核 ============

def _gaussian_kernel_1d(sigma, truncate=4.0):
    """生成一维高斯核"""
    radius = int(truncate * sigma + 0.5)
    if radius < 1:
        radius = 1
    x = np.arange(-radius, radius + 1, dtype=np.float64)
    kernel = np.exp(-0.5 * (x / sigma) ** 2)
    kernel /= kernel.sum()
    return kernel


def _gaussian_kernel_2d(sigma, truncate=4.0):
    """生成二维高斯核"""
    k1d = _gaussian_kernel_1d(sigma, truncate)
    return np.outer(k1d, k1d)


# ============ 平滑滤波 ============

def gaussian(image: np.ndarray, sigma: float = 1.0, truncate: float = 4.0) -> np.ndarray:
    """
    高斯滤波（可分离卷积实现）

    参数
    ----
    image : ndarray
        输入图像
    sigma : float
        高斯核标准差
    truncate : float
        截断半径（sigma 的倍数）

    返回
    ----
    filtered : ndarray
        滤波后的图像

    示例
    ----
    >>> smoothed = gaussian(img, sigma=2.0)
    """
    if sigma <= 0:
        return image.astype(np.float64)

    k1d = _gaussian_kernel_1d(sigma, truncate)
    return _separable_convolve(image, k1d, k1d)


def median(image: np.ndarray, size: int = 3) -> np.ndarray:
    """
    中值滤波（从零实现）

    参数
    ----
    image : ndarray
        输入图像
    size : int
        滤波器窗口大小

    返回
    ----
    filtered : ndarray
        滤波后的图像

    示例
    ----
    >>> denoised = median(img, size=5)
    """
    if image.ndim == 3:
        return np.stack([median(image[:, :, c], size) for c in range(image.shape[2])], axis=-1)

    img = image.astype(np.float64)
    h, w = img.shape
    pad_r = size // 2

    padded = np.pad(img, pad_r, mode='reflect')

    # 构建滑动窗口
    shape = (h, w, size, size)
    strides = padded.strides * 2
    windows = np.lib.stride_tricks.as_strided(padded, shape=shape, strides=strides)

    # 对每个窗口取中值
    result = np.median(windows.reshape(h, w, -1), axis=2)
    return result


def bilateral(image: np.ndarray, sigma_color: float = 0.1,
              sigma_space: float = 15.0) -> np.ndarray:
    """
    双边滤波（保边平滑，从零实现）

    参数
    ----
    image : ndarray
        输入图像（值范围 0-1）
    sigma_color : float
        颜色空间标准差
    sigma_space : float
        空间标准差

    返回
    ----
    filtered : ndarray
        滤波后的图像

    示例
    ----
    >>> smoothed = bilateral(img, sigma_color=0.1, sigma_space=15)
    """
    if image.ndim == 3:
        return np.stack([bilateral(image[:, :, c], sigma_color, sigma_space)
                         for c in range(image.shape[2])], axis=-1)

    img = image.astype(np.float64)
    h, w = img.shape

    radius = int(2 * sigma_space + 0.5)
    if radius < 1:
        radius = 1

    padded = np.pad(img, radius, mode='reflect')

    result = np.zeros_like(img)
    weight_sum = np.zeros_like(img)

    # 空间高斯权重（预计算）
    y_off, x_off = np.mgrid[-radius:radius + 1, -radius:radius + 1]
    spatial_weight = np.exp(-(y_off ** 2 + x_off ** 2) / (2 * sigma_space ** 2))

    for dy in range(-radius, radius + 1):
        for dx in range(-radius, radius + 1):
            neighbor = padded[radius + dy:radius + dy + h,
                              radius + dx:radius + dx + w]
            color_diff = neighbor - img
            color_weight = np.exp(-(color_diff ** 2) / (2 * sigma_color ** 2))
            w_total = spatial_weight[dy + radius, dx + radius] * color_weight
            result += w_total * neighbor
            weight_sum += w_total

    weight_sum = np.where(weight_sum == 0, 1, weight_sum)
    return result / weight_sum


# ============ 边缘检测 ============

def sobel(image: np.ndarray, axis: int = None) -> np.ndarray:
    """
    Sobel 边缘检测

    参数
    ----
    image : ndarray
        输入图像（灰度）
    axis : int, optional
        计算方向: 0=垂直, 1=水平, None=幅值

    返回
    ----
    edges : ndarray
        边缘图像

    示例
    ----
    >>> edges = sobel(gray_img)
    """
    img = image.astype(np.float64)

    # Sobel 核
    kx = np.array([[-1, 0, 1],
                    [-2, 0, 2],
                    [-1, 0, 1]], dtype=np.float64)
    ky = np.array([[-1, -2, -1],
                    [0,  0,  0],
                    [1,  2,  1]], dtype=np.float64)

    if axis == 0:
        return _correlate2d(img, ky)
    elif axis == 1:
        return _correlate2d(img, kx)
    else:
        gx = _correlate2d(img, kx)
        gy = _correlate2d(img, ky)
        return np.hypot(gx, gy)


def prewitt(image: np.ndarray, axis: int = None) -> np.ndarray:
    """
    Prewitt 边缘检测

    参数
    ----
    image : ndarray
        输入图像（灰度）
    axis : int, optional
        计算方向: 0=垂直, 1=水平, None=幅值

    返回
    ----
    edges : ndarray
        边缘图像
    """
    img = image.astype(np.float64)

    kx = np.array([[-1, 0, 1],
                    [-1, 0, 1],
                    [-1, 0, 1]], dtype=np.float64)
    ky = np.array([[-1, -1, -1],
                    [0,  0,  0],
                    [1,  1,  1]], dtype=np.float64)

    if axis == 0:
        return _correlate2d(img, ky)
    elif axis == 1:
        return _correlate2d(img, kx)
    else:
        gx = _correlate2d(img, kx)
        gy = _correlate2d(img, ky)
        return np.hypot(gx, gy)


def laplacian(image: np.ndarray) -> np.ndarray:
    """
    拉普拉斯边缘检测

    参数
    ----
    image : ndarray
        输入图像（灰度）

    返回
    ----
    edges : ndarray
        边缘图像
    """
    kernel = np.array([[0,  1, 0],
                        [1, -4, 1],
                        [0,  1, 0]], dtype=np.float64)
    return _correlate2d(image.astype(np.float64), kernel)


def canny(image: np.ndarray, low_threshold: float = 0.1,
          high_threshold: float = 0.2, sigma: float = 1.0) -> np.ndarray:
    """
    Canny 边缘检测（完整流水线：高斯平滑 -> 梯度 -> 非极大值抑制 -> 双阈值滞后）

    参数
    ----
    image : ndarray
        输入灰度图像
    low_threshold : float
        低阈值
    high_threshold : float
        高阈值
    sigma : float
        高斯平滑标准差

    返回
    ----
    edges : ndarray
        二值边缘图像 (bool)

    示例
    ----
    >>> edges = canny(gray_img, sigma=2.0)
    """
    img = image.astype(np.float64)

    # 1. 高斯平滑
    smoothed = gaussian(img, sigma=sigma)

    # 2. 计算梯度（Sobel）
    kx = np.array([[-1, 0, 1],
                    [-2, 0, 2],
                    [-1, 0, 1]], dtype=np.float64)
    ky = np.array([[-1, -2, -1],
                    [0,  0,  0],
                    [1,  2,  1]], dtype=np.float64)

    gx = _correlate2d(smoothed, kx)
    gy = _correlate2d(smoothed, ky)

    magnitude = np.hypot(gx, gy)
    angle = np.arctan2(gy, gx)

    # 3. 非极大值抑制 (NMS)
    h, w = magnitude.shape
    nms = np.zeros_like(magnitude)

    # 将角度量化到 0, 45, 90, 135 度
    angle_deg = np.rad2deg(angle) % 180

    for i in range(1, h - 1):
        for j in range(1, w - 1):
            a = angle_deg[i, j]
            m = magnitude[i, j]

            # 沿梯度方向的两个邻居
            if (0 <= a < 22.5) or (157.5 <= a <= 180):
                n1, n2 = magnitude[i, j - 1], magnitude[i, j + 1]
            elif 22.5 <= a < 67.5:
                n1, n2 = magnitude[i - 1, j + 1], magnitude[i + 1, j - 1]
            elif 67.5 <= a < 112.5:
                n1, n2 = magnitude[i - 1, j], magnitude[i + 1, j]
            else:
                n1, n2 = magnitude[i - 1, j - 1], magnitude[i + 1, j + 1]

            if m >= n1 and m >= n2:
                nms[i, j] = m

    # 4. 双阈值 + 滞后追踪
    strong = nms >= high_threshold
    weak = (nms >= low_threshold) & (~strong)

    edges = strong.copy()

    # 滞后追踪：弱边缘如果与强边缘 8-连通则保留
    changed = True
    while changed:
        changed = False
        for i in range(1, h - 1):
            for j in range(1, w - 1):
                if weak[i, j] and not edges[i, j]:
                    # 检查 8 邻域是否有强边缘
                    if edges[i - 1:i + 2, j - 1:j + 2].any():
                        edges[i, j] = True
                        changed = True

    return edges


# ============ 锐化 ============

def sharpen(image: np.ndarray, amount: float = 1.0) -> np.ndarray:
    """
    锐化图像（非锐化掩模方法）

    参数
    ----
    image : ndarray
        输入图像
    amount : float
        锐化强度

    返回
    ----
    sharpened : ndarray
        锐化后的图像

    示例
    ----
    >>> sharp = sharpen(img, amount=1.5)
    """
    blurred = gaussian(image, sigma=1.0)
    return image.astype(np.float64) + amount * (image.astype(np.float64) - blurred)


def unsharp_mask(image: np.ndarray, radius: float = 1.0, amount: float = 1.0,
                 threshold: float = 0.0) -> np.ndarray:
    """
    非锐化掩模

    参数
    ----
    image : ndarray
        输入图像
    radius : float
        高斯模糊半径（sigma）
    amount : float
        锐化强度
    threshold : float
        差异阈值，低于此值的差异不被锐化

    返回
    ----
    sharpened : ndarray
        锐化后的图像
    """
    img = image.astype(np.float64)
    blurred = gaussian(img, sigma=radius)
    diff = img - blurred

    if threshold > 0:
        mask = np.abs(diff) >= threshold
        diff = diff * mask

    return img + amount * diff


# ============ 去噪 / 恢复 ============

def wiener(image: np.ndarray, noise_var: float = None, psf: np.ndarray = None) -> np.ndarray:
    """
    维纳去卷积（频域实现）

    参数
    ----
    image : ndarray
        输入图像（灰度）
    noise_var : float, optional
        噪声方差估计。若为 None，自动估计。
    psf : ndarray, optional
        点扩散函数。若为 None，使用 5x5 均值核。

    返回
    ----
    restored : ndarray
        恢复后的图像
    """
    img = image.astype(np.float64)

    if psf is None:
        psf = np.ones((5, 5), dtype=np.float64) / 25.0

    if noise_var is None:
        noise_var = np.var(img) * 0.01

    h, w = img.shape[:2]

    # 将 PSF 零填充到图像大小
    psf_padded = np.zeros((h, w), dtype=np.float64)
    kh, kw = psf.shape
    psf_padded[:kh, :kw] = psf

    # 频域
    F_img = np.fft.fft2(img)
    F_psf = np.fft.fft2(psf_padded)

    # 维纳滤波: H* / (|H|^2 + NSR)
    conj_psf = np.conj(F_psf)
    power_psf = np.abs(F_psf) ** 2

    signal_var = np.var(img)
    nsr = noise_var / (signal_var + 1e-10)

    F_restored = conj_psf / (power_psf + nsr) * F_img

    restored = np.real(np.fft.ifft2(F_restored))
    return restored


def denoise_tv(image: np.ndarray, weight: float = 0.1, max_iter: int = 200,
               eps: float = 1e-3) -> np.ndarray:
    """
    全变分去噪（ROF 模型，使用 split Bregman / Chambolle 投影算法）

    参数
    ----
    image : ndarray
        输入图像
    weight : float
        正则化权重（越大越平滑）
    max_iter : int
        最大迭代次数
    eps : float
        收敛阈值

    返回
    ----
    denoised : ndarray
        去噪后的图像

    示例
    ----
    >>> clean = denoise_tv(noisy_img, weight=0.1)
    """
    if image.ndim == 3:
        return np.stack([denoise_tv(image[:, :, c], weight, max_iter, eps)
                         for c in range(image.shape[2])], axis=-1)

    img = image.astype(np.float64)
    h, w = img.shape

    # Chambolle 投影算法
    p = np.zeros((h, w, 2), dtype=np.float64)
    tau = 0.25

    for _ in range(max_iter):
        # div(p)
        div_p = np.zeros((h, w), dtype=np.float64)
        div_p[:, 1:] += p[:, 1:, 0] - p[:, :-1, 0]
        div_p[:, 0] += p[:, 0, 0]
        div_p[1:, :] += p[1:, :, 1] - p[:-1, :, 1]
        div_p[0, :] += p[0, :, 1]

        u = img + weight * div_p

        # gradient of u
        grad = np.zeros((h, w, 2), dtype=np.float64)
        grad[:-1, :, 1] = u[1:, :] - u[:-1, :]
        grad[:, :-1, 0] = u[:, 1:] - u[:, :-1]

        # update p
        grad_norm = np.sqrt(grad[:, :, 0] ** 2 + grad[:, :, 1] ** 2)
        denom = 1.0 + tau / weight * grad_norm
        p_new = (p + tau / weight * grad) / denom[:, :, np.newaxis]

        # 收敛检查
        change = np.max(np.abs(p_new - p))
        p = p_new
        if change < eps:
            break

    # 最终结果
    div_p = np.zeros((h, w), dtype=np.float64)
    div_p[:, 1:] += p[:, 1:, 0] - p[:, :-1, 0]
    div_p[:, 0] += p[:, 0, 0]
    div_p[1:, :] += p[1:, :, 1] - p[:-1, :, 1]
    div_p[0, :] += p[0, :, 1]

    return img + weight * div_p


def denoise_nl_means(image: np.ndarray, patch_size: int = 7,
                     patch_distance: int = 11, h: float = 0.1) -> np.ndarray:
    """
    非局部均值去噪（从零实现）

    参数
    ----
    image : ndarray
        输入图像
    patch_size : int
        块大小
    patch_distance : int
        搜索窗口半径
    h : float
        滤波强度参数

    返回
    ----
    denoised : ndarray
        去噪后的图像
    """
    if image.ndim == 3:
        return np.stack([denoise_nl_means(image[:, :, c], patch_size, patch_distance, h)
                         for c in range(image.shape[2])], axis=-1)

    img = image.astype(np.float64)
    H, W = img.shape
    half_patch = patch_size // 2
    pad_size = half_patch + patch_distance

    padded = np.pad(img, pad_size, mode='reflect')

    result = np.zeros_like(img)
    weight_sum = np.zeros_like(img)

    h2 = h * h * patch_size * patch_size

    for dy in range(-patch_distance, patch_distance + 1):
        for dx in range(-patch_distance, patch_distance + 1):
            # 计算所有像素位置的 patch 距离（向量化）
            # 对于偏移 (dy, dx)，计算每个像素处 patch 的 SSD
            ssd = np.zeros((H, W), dtype=np.float64)
            for py in range(-half_patch, half_patch + 1):
                for px in range(-half_patch, half_patch + 1):
                    r1 = pad_size + py
                    c1 = pad_size + px
                    r2 = pad_size + dy + py
                    c2 = pad_size + dx + px
                    diff = padded[r1:r1 + H, c1:c1 + W] - padded[r2:r2 + H, c2:c2 + W]
                    ssd += diff * diff

            w = np.exp(-ssd / h2)
            shifted = padded[pad_size + dy:pad_size + dy + H,
                             pad_size + dx:pad_size + dx + W]
            result += w * shifted
            weight_sum += w

    weight_sum = np.where(weight_sum == 0, 1, weight_sum)
    return result / weight_sum
