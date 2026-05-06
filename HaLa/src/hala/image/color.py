"""
HaLa 图像处理 - 颜色空间

提供颜色空间转换、颜色调整、直方图处理等功能。
所有实现仅依赖 numpy，从零实现 RGB/HSV/Lab/YCbCr 转换及 CLAHE 等算法。
"""

import ctypes as _ctypes
import math
import time

import numpy as np
from dataclasses import dataclass, fields
from enum import Enum
from typing import Any, Dict, Mapping, Optional, Sequence, Tuple, Union

from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.image._surface import get_c_library


HALA_IMAGE_OBJECT_SCHEMA_VERSION = 1
HALA_IMAGE_OBJECT_VERSION_TAG = "hala.image.pixel_colorspace.foundation.v1"
HALA_IMAGE_COLORSPACE_RECORD_CONTRACT_ID = "hala.image.color_space_record.contract.v1"
HALA_IMAGE_COLORSPACE_TABLE_CONTRACT_ID = "hala.image.color_space_table.contract.v1"
HALA_IMAGE_PIXEL_OBJECT_CONTRACT_ID = "hala.image.pixel_object.contract.v1"
HALA_IMAGE_CONVERSION_TRACE_CONTRACT_ID = "hala.image.conversion_trajectory_record.contract.v1"
HALA_IMAGE_PRECISION_CARD_CONTRACT_ID = "hala.image.precision_card.contract.v1"
_HALA_IMAGE_WORKSPACE_TARGETS = (
    "desktop_shell.workspace",
    "task_scheduler",
    "project_space",
)
_HALA_IMAGE_COLORSPACE_RECORD_SEMANTIC_TAGS = (
    "formal_object",
    "channel_ranges_frozen",
    "alias_resolution_frozen",
    "result_interpretation_requires_colorspace_record",
)
_HALA_IMAGE_COLORSPACE_TABLE_SEMANTIC_TAGS = (
    "formal_object",
    "record_order_frozen",
    "alias_lookup_frozen",
    "workspace_carrier",
)
_HALA_IMAGE_PIXEL_OBJECT_SEMANTIC_TAGS = (
    "formal_object",
    "channel_values_follow_colorspace_order",
    "range_enforced_by_colorspace_record",
    "workspace_carrier",
)
_HALA_IMAGE_CONVERSION_TRACE_SEMANTIC_TAGS = (
    "formal_object",
    "cache_carrier",
    "diagnostic_aligned",
    "explainable_conversion_path",
)
_HALA_IMAGE_PRECISION_CARD_SEMANTIC_TAGS = (
    "formal_object",
    "acceptance_carrier",
    "numeric_gate_input",
    "result_interpretation_card",
)


# ============ 颜色空间转换 ============

def rgb2gray(image: np.ndarray) -> np.ndarray:
    """
    RGB 转灰度

    使用 ITU-R BT.601 标准加权: 0.2989*R + 0.5870*G + 0.1140*B

    参数
    ----
    image : ndarray
        RGB 图像 (H, W, 3)

    返回
    ----
    gray : ndarray
        灰度图像 (H, W)

    示例
    ----
    >>> gray = rgb2gray(rgb_img)
    """
    img = image.astype(np.float64)
    if img.ndim == 2:
        return img
    return 0.2989 * img[:, :, 0] + 0.5870 * img[:, :, 1] + 0.1140 * img[:, :, 2]


def gray2rgb(image: np.ndarray) -> np.ndarray:
    """
    灰度转 RGB

    参数
    ----
    image : ndarray
        灰度图像 (H, W)

    返回
    ----
    rgb : ndarray
        RGB 图像 (H, W, 3)
    """
    if image.ndim == 3:
        return image.copy()
    return np.stack([image, image, image], axis=-1)


def rgb2hsv(image: np.ndarray) -> np.ndarray:
    """
    RGB 转 HSV

    参数
    ----
    image : ndarray
        RGB 图像（值范围 0-1 或 0-255）

    返回
    ----
    hsv : ndarray
        HSV 图像 (H: 0-1, S: 0-1, V: 0-1)
    """
    return convert_image_colorspace(image, "rgb", "hsv")

    img = image.astype(np.float64)
    if img.max() > 1.0:
        img = img / 255.0

    r, g, b = img[:, :, 0], img[:, :, 1], img[:, :, 2]
    maxc = np.maximum(np.maximum(r, g), b)
    minc = np.minimum(np.minimum(r, g), b)
    diff = maxc - minc

    v = maxc

    s = np.zeros_like(v)
    mask = maxc != 0
    s[mask] = diff[mask] / maxc[mask]

    h = np.zeros_like(v)
    mask_diff = diff != 0

    # R 是最大值
    mask_r = mask_diff & (r == maxc)
    h[mask_r] = ((g[mask_r] - b[mask_r]) / diff[mask_r]) % 6

    # G 是最大值
    mask_g = mask_diff & (g == maxc)
    h[mask_g] = (b[mask_g] - r[mask_g]) / diff[mask_g] + 2

    # B 是最大值
    mask_b = mask_diff & (b == maxc)
    h[mask_b] = (r[mask_b] - g[mask_b]) / diff[mask_b] + 4

    h = (h / 6.0) % 1.0

    return np.stack([h, s, v], axis=-1)


def hsv2rgb(image: np.ndarray) -> np.ndarray:
    """
    HSV 转 RGB

    参数
    ----
    image : ndarray
        HSV 图像 (H: 0-1, S: 0-1, V: 0-1)

    返回
    ----
    rgb : ndarray
        RGB 图像 (0-1)
    """
    return convert_image_colorspace(image, "hsv", "rgb")

    h, s, v = image[:, :, 0], image[:, :, 1], image[:, :, 2]

    i = (h * 6.0).astype(np.int32)
    f = h * 6.0 - i
    p = v * (1.0 - s)
    q = v * (1.0 - s * f)
    t = v * (1.0 - s * (1.0 - f))
    i = i % 6

    rgb = np.zeros_like(image)

    mask = i == 0
    rgb[mask] = np.stack([v[mask], t[mask], p[mask]], axis=-1)
    mask = i == 1
    rgb[mask] = np.stack([q[mask], v[mask], p[mask]], axis=-1)
    mask = i == 2
    rgb[mask] = np.stack([p[mask], v[mask], t[mask]], axis=-1)
    mask = i == 3
    rgb[mask] = np.stack([p[mask], q[mask], v[mask]], axis=-1)
    mask = i == 4
    rgb[mask] = np.stack([t[mask], p[mask], v[mask]], axis=-1)
    mask = i == 5
    rgb[mask] = np.stack([v[mask], p[mask], q[mask]], axis=-1)

    return rgb


def rgb2lab(image: np.ndarray) -> np.ndarray:
    """
    RGB 转 CIELAB（经由 XYZ 中间空间）

    参数
    ----
    image : ndarray
        RGB 图像（值范围 0-1）

    返回
    ----
    lab : ndarray
        Lab 图像 (L: 0-100, a: ~-128 to 128, b: ~-128 to 128)
    """
    return convert_image_colorspace(image, "srgb", "lab")

    img = image.astype(np.float64)
    if img.max() > 1.0:
        img = img / 255.0

    # sRGB -> 线性 RGB（逆 gamma）
    mask = img > 0.04045
    linear = np.where(mask, ((img + 0.055) / 1.055) ** 2.4, img / 12.92)

    r, g, b = linear[:, :, 0], linear[:, :, 1], linear[:, :, 2]

    # 线性 RGB -> XYZ (D65 白点)
    x = 0.4124564 * r + 0.3575761 * g + 0.1804375 * b
    y = 0.2126729 * r + 0.7151522 * g + 0.0721750 * b
    z = 0.0193339 * r + 0.1191920 * g + 0.9503041 * b

    # D65 白点参考值
    xn, yn, zn = 0.95047, 1.00000, 1.08883

    x = x / xn
    y = y / yn
    z = z / zn

    # XYZ -> Lab
    epsilon = 0.008856
    kappa = 903.3

    fx = np.where(x > epsilon, np.cbrt(x), (kappa * x + 16) / 116)
    fy = np.where(y > epsilon, np.cbrt(y), (kappa * y + 16) / 116)
    fz = np.where(z > epsilon, np.cbrt(z), (kappa * z + 16) / 116)

    L = 116 * fy - 16
    a = 500 * (fx - fy)
    b_ch = 200 * (fy - fz)

    return np.stack([L, a, b_ch], axis=-1)


def lab2rgb(image: np.ndarray) -> np.ndarray:
    """
    CIELAB 转 RGB（经由 XYZ 中间空间）

    参数
    ----
    image : ndarray
        Lab 图像

    返回
    ----
    rgb : ndarray
        RGB 图像 (0-1)
    """
    return convert_image_colorspace(image, "lab", "srgb")

    L, a, b_ch = image[:, :, 0], image[:, :, 1], image[:, :, 2]

    # Lab -> XYZ
    fy = (L + 16) / 116
    fx = a / 500 + fy
    fz = fy - b_ch / 200

    epsilon = 0.008856
    kappa = 903.3

    x = np.where(fx ** 3 > epsilon, fx ** 3, (116 * fx - 16) / kappa)
    y = np.where(L > kappa * epsilon, ((L + 16) / 116) ** 3, L / kappa)
    z = np.where(fz ** 3 > epsilon, fz ** 3, (116 * fz - 16) / kappa)

    # D65 白点
    xn, yn, zn = 0.95047, 1.00000, 1.08883
    x = x * xn
    y = y * yn
    z = z * zn

    # XYZ -> 线性 RGB
    r = 3.2404542 * x - 1.5371385 * y - 0.4985314 * z
    g = -0.9692660 * x + 1.8760108 * y + 0.0415560 * z
    b = 0.0556434 * x - 0.2040259 * y + 1.0572252 * z

    # 线性 RGB -> sRGB（gamma）
    r = np.clip(r, 0, None)
    g = np.clip(g, 0, None)
    b = np.clip(b, 0, None)

    mask_r = r > 0.0031308
    mask_g = g > 0.0031308
    mask_b = b > 0.0031308

    r = np.where(mask_r, 1.055 * np.power(r, 1 / 2.4) - 0.055, 12.92 * r)
    g = np.where(mask_g, 1.055 * np.power(g, 1 / 2.4) - 0.055, 12.92 * g)
    b = np.where(mask_b, 1.055 * np.power(b, 1 / 2.4) - 0.055, 12.92 * b)

    rgb = np.stack([r, g, b], axis=-1)
    return np.clip(rgb, 0, 1)


def rgb2ycbcr(image: np.ndarray) -> np.ndarray:
    """
    RGB 转 YCbCr

    参数
    ----
    image : ndarray
        RGB 图像

    返回
    ----
    ycbcr : ndarray
        YCbCr 图像
    """
    img = image.astype(np.float64)
    if img.max() <= 1.0:
        img = img * 255.0

    r, g, b = img[:, :, 0], img[:, :, 1], img[:, :, 2]

    y = 16 + 65.481 * r / 255 + 128.553 * g / 255 + 24.966 * b / 255
    cb = 128 - 37.797 * r / 255 - 74.203 * g / 255 + 112.0 * b / 255
    cr = 128 + 112.0 * r / 255 - 93.786 * g / 255 - 18.214 * b / 255

    return np.stack([y, cb, cr], axis=-1)


def ycbcr2rgb(image: np.ndarray) -> np.ndarray:
    """
    YCbCr 转 RGB

    参数
    ----
    image : ndarray
        YCbCr 图像

    返回
    ----
    rgb : ndarray
        RGB 图像 (0-1)
    """
    y, cb, cr = image[:, :, 0], image[:, :, 1], image[:, :, 2]

    r = 298.082 * (y - 16) / 256 + 408.583 * (cr - 128) / 256
    g = 298.082 * (y - 16) / 256 - 100.291 * (cb - 128) / 256 - 208.120 * (cr - 128) / 256
    b = 298.082 * (y - 16) / 256 + 516.412 * (cb - 128) / 256

    rgb = np.stack([r, g, b], axis=-1)
    return np.clip(rgb / 255.0, 0, 1)


# ============ 颜色调整 ============

def adjust_brightness(image: np.ndarray, factor: float) -> np.ndarray:
    """
    调整亮度

    参数
    ----
    image : ndarray
        输入图像
    factor : float
        亮度因子 (>1 变亮, <1 变暗)

    返回
    ----
    adjusted : ndarray
        调整后的图像

    示例
    ----
    >>> brighter = adjust_brightness(img, 1.5)
    """
    img = image.astype(np.float64)
    upper = 1.0 if image.max() <= 1.0 else 255.0
    return np.clip(img * factor, 0, upper)


def adjust_contrast(image: np.ndarray, factor: float) -> np.ndarray:
    """
    调整对比度

    参数
    ----
    image : ndarray
        输入图像
    factor : float
        对比度因子 (>1 增加对比度, <1 降低对比度)

    返回
    ----
    adjusted : ndarray
        调整后的图像

    示例
    ----
    >>> high_contrast = adjust_contrast(img, 1.5)
    """
    img = image.astype(np.float64)
    mean = np.mean(img)
    upper = 1.0 if image.max() <= 1.0 else 255.0
    return np.clip((img - mean) * factor + mean, 0, upper)


def adjust_gamma(image: np.ndarray, gamma: float = 1.0, gain: float = 1.0) -> np.ndarray:
    """
    Gamma 校正

    output = gain * input^gamma

    参数
    ----
    image : ndarray
        输入图像
    gamma : float
        Gamma 值 (<1 变亮, >1 变暗)
    gain : float
        增益

    返回
    ----
    adjusted : ndarray
        调整后的图像

    示例
    ----
    >>> corrected = adjust_gamma(img, gamma=0.5)
    """
    img = image.astype(np.float64)
    if img.max() > 1.0:
        img = img / 255.0
    result = gain * np.power(np.clip(img, 0, 1), gamma)
    return np.clip(result, 0, 1)


# ============ 直方图处理 ============

def histogram(image: np.ndarray, bins: int = 256) -> Tuple[np.ndarray, np.ndarray]:
    """
    计算图像直方图

    参数
    ----
    image : ndarray
        输入图像
    bins : int
        直方图 bin 数量

    返回
    ----
    hist : ndarray
        直方图
    bin_centers : ndarray
        bin 中心值

    示例
    ----
    >>> hist, bins = histogram(gray_img)
    >>> plt.bar(bins, hist)
    """
    hist, bin_edges = np.histogram(image.ravel(), bins=bins)
    bin_centers = (bin_edges[:-1] + bin_edges[1:]) / 2.0
    return hist, bin_centers


def histeq(image: np.ndarray, bins: int = 256) -> np.ndarray:
    """
    直方图均衡化

    参数
    ----
    image : ndarray
        输入灰度图像
    bins : int
        直方图 bin 数量

    返回
    ----
    equalized : ndarray
        均衡化后的图像

    示例
    ----
    >>> equalized = histeq(gray_img)
    """
    img = image.astype(np.float64)

    hist, bin_edges = np.histogram(img.ravel(), bins=bins, density=True)
    cdf = hist.cumsum()
    cdf = cdf / cdf[-1]  # 归一化到 [0, 1]

    # 使用线性插值映射
    bin_centers = (bin_edges[:-1] + bin_edges[1:]) / 2.0
    equalized = np.interp(img.ravel(), bin_centers, cdf)
    return equalized.reshape(image.shape)


def clahe(image: np.ndarray, clip_limit: float = 0.01,
          grid_size: Tuple[int, int] = None, bins: int = 256) -> np.ndarray:
    """
    对比度受限自适应直方图均衡化 (CLAHE)

    将图像分成网格块，对每个块进行裁剪限制的直方图均衡化，
    然后使用双线性插值合并结果。

    参数
    ----
    image : ndarray
        输入灰度图像
    clip_limit : float
        裁剪限制（相对于直方图均匀分布的比例）
    grid_size : tuple, optional
        网格大小 (rows, cols)，默认为 (8, 8)
    bins : int
        直方图 bin 数量

    返回
    ----
    equalized : ndarray
        均衡化后的图像

    示例
    ----
    >>> enhanced = clahe(gray_img, clip_limit=0.03)
    """
    img = image.astype(np.float64)
    if img.max() > 1.0:
        img = img / 255.0

    h, w = img.shape

    if grid_size is None:
        grid_size = (8, 8)
    nr, nc = grid_size

    # 每个块的大小
    tile_h = h // nr
    tile_w = w // nc

    if tile_h < 2 or tile_w < 2:
        return histeq(img, bins)

    # 对每个块计算裁剪后的 CDF
    # 存储每个块的映射函数
    maps = np.zeros((nr, nc, bins), dtype=np.float64)

    for ti in range(nr):
        for tj in range(nc):
            r0 = ti * tile_h
            r1 = r0 + tile_h if ti < nr - 1 else h
            c0 = tj * tile_w
            c1 = c0 + tile_w if tj < nc - 1 else w

            tile = img[r0:r1, c0:c1]
            tile_pixels = tile.size

            # 计算直方图
            hist_vals, _ = np.histogram(tile.ravel(), bins=bins, range=(0, 1))
            hist_vals = hist_vals.astype(np.float64)

            # 裁剪
            clip_val = max(1, int(clip_limit * tile_pixels / bins))
            excess = 0
            for k in range(bins):
                if hist_vals[k] > clip_val:
                    excess += hist_vals[k] - clip_val
                    hist_vals[k] = clip_val

            # 均匀分配多余部分
            avg_excess = excess // bins
            hist_vals += avg_excess

            # CDF
            cdf = hist_vals.cumsum()
            if cdf[-1] > 0:
                cdf = cdf / cdf[-1]
            maps[ti, tj] = cdf

    # 双线性插值合并
    result = np.zeros_like(img)

    for i in range(h):
        for j in range(w):
            # 确定像素所在的块
            ti = min(int(i / tile_h), nr - 1)
            tj = min(int(j / tile_w), nc - 1)

            # 像素在块内的相对位置
            ri = (i - ti * tile_h) / tile_h - 0.5
            rj = (j - tj * tile_w) / tile_w - 0.5

            # 确定相邻的 4 个块
            ti0 = max(0, ti + (0 if ri >= 0 else -1))
            ti1 = min(nr - 1, ti0 + 1)
            tj0 = max(0, tj + (0 if rj >= 0 else -1))
            tj1 = min(nc - 1, tj0 + 1)

            # 插值权重
            fy = abs(ri) if ri >= 0 else 1 + ri
            fx = abs(rj) if rj >= 0 else 1 + rj
            fy = max(0, min(1, fy))
            fx = max(0, min(1, fx))

            # 像素值对应的 bin
            val = img[i, j]
            bin_idx = min(int(val * bins), bins - 1)

            # 双线性插值
            v00 = maps[ti0, tj0, bin_idx]
            v01 = maps[ti0, tj1, bin_idx]
            v10 = maps[ti1, tj0, bin_idx]
            v11 = maps[ti1, tj1, bin_idx]

            result[i, j] = (v00 * (1 - fy) * (1 - fx) +
                            v01 * (1 - fy) * fx +
                            v10 * fy * (1 - fx) +
                            v11 * fy * fx)

    return result


def _plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
    if isinstance(value, np.ndarray):
        return value.tolist()
    if isinstance(value, (np.floating, np.integer)):
        return value.item()
    if hasattr(value, "to_dict"):
        return value.to_dict()
    if isinstance(value, tuple):
        return [_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_plain_value(item) for item in value]
    if isinstance(value, dict):
        return {key: _plain_value(item) for key, item in value.items()}
    return value


def _dataclass_to_dict(value: Any) -> Dict[str, Any]:
    return {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}


def _workspace_record(kind: str, version_tag: str, payload: Any) -> Dict[str, Any]:
    return {
        "kind": kind,
        "version_tag": version_tag,
        "payload": _plain_value(payload),
    }


def _diagnostic(
    code: str,
    severity: DiagnosticSeverity,
    message: str,
    **context: Any,
) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=severity, message=message, context=context)


def _normalize_colorspace_name(name: str) -> str:
    return "".join(ch for ch in str(name).lower() if ch.isalnum())


_COLORSPACE_SPECS = (
    ("gray", "Grayscale", 1, False, True, None, (0.0,), (1.0,)),
    ("rgb", "Linear RGB", 3, False, True, "D65", (0.0, 0.0, 0.0), (1.0, 1.0, 1.0)),
    ("srgb", "sRGB", 3, False, False, "D65", (0.0, 0.0, 0.0), (1.0, 1.0, 1.0)),
    ("bgr", "BGR", 3, False, True, "D65", (0.0, 0.0, 0.0), (1.0, 1.0, 1.0)),
    ("rgba", "Linear RGBA", 4, True, True, "D65", (0.0, 0.0, 0.0, 0.0), (1.0, 1.0, 1.0, 1.0)),
    ("bgra", "BGRA", 4, True, True, "D65", (0.0, 0.0, 0.0, 0.0), (1.0, 1.0, 1.0, 1.0)),
    ("hsv", "HSV", 3, False, False, None, (0.0, 0.0, 0.0), (360.0, 1.0, 1.0)),
    ("hsl", "HSL", 3, False, False, None, (0.0, 0.0, 0.0), (360.0, 1.0, 1.0)),
    ("xyz", "CIE XYZ", 3, False, True, "D65", (0.0, 0.0, 0.0), (1.0, 1.0, 1.0)),
    ("lab", "CIE Lab", 3, False, False, "D65", (0.0, -128.0, -128.0), (100.0, 127.0, 127.0)),
    ("luv", "CIE Luv", 3, False, False, "D65", (0.0, -134.0, -140.0), (100.0, 220.0, 122.0)),
    ("ycbcr601", "YCbCr BT.601", 3, False, False, None, (0.0, -0.5, -0.5), (1.0, 0.5, 0.5)),
    ("ycbcr709", "YCbCr BT.709", 3, False, False, None, (0.0, -0.5, -0.5), (1.0, 0.5, 0.5)),
    ("ycbcr2020", "YCbCr BT.2020", 3, False, False, None, (0.0, -0.5, -0.5), (1.0, 0.5, 0.5)),
    ("yuv", "YUV", 3, False, False, None, (0.0, -0.5, -0.5), (1.0, 0.5, 0.5)),
    ("cmy", "CMY", 3, False, False, None, (0.0, 0.0, 0.0), (1.0, 1.0, 1.0)),
    ("cmyk", "CMYK", 4, False, False, None, (0.0, 0.0, 0.0, 0.0), (1.0, 1.0, 1.0, 1.0)),
    ("lch", "CIE LCH", 3, False, False, None, (0.0, 0.0, 0.0), (100.0, 181.0, 360.0)),
    ("oklab", "Oklab", 3, False, False, None, (0.0, -0.5, -0.5), (1.0, 0.5, 0.5)),
    ("oklch", "Oklch", 3, False, False, None, (0.0, 0.0, 0.0), (1.0, 0.5, 360.0)),
    ("rec2020", "Rec.2020", 3, False, True, "D65", (0.0, 0.0, 0.0), (1.0, 1.0, 1.0)),
    ("displayp3", "Display P3", 3, False, True, "D65", (0.0, 0.0, 0.0), (1.0, 1.0, 1.0)),
    ("adobergb", "Adobe RGB", 3, False, True, "D65", (0.0, 0.0, 0.0), (1.0, 1.0, 1.0)),
    ("prophoto", "ProPhoto RGB", 3, False, True, "D50", (0.0, 0.0, 0.0), (1.0, 1.0, 1.0)),
)

_COLORSPACE_ALIAS_SPECS = {
    "gray": ("grey", "grayscale", "greyscale"),
    "rgb": ("linear_rgb",),
    "srgb": ("standard_rgb", "s_rgb"),
    "rgba": ("linear_rgba",),
    "bgra": ("bgra8888",),
    "xyz": ("cie_xyz",),
    "lab": ("cielab", "cie_lab"),
    "luv": ("cieluv", "cie_luv"),
    "ycbcr601": ("ycbcr_bt601", "ycbcr_bt_601", "bt601"),
    "ycbcr709": ("ycbcr_bt709", "ycbcr_bt_709", "bt709"),
    "ycbcr2020": ("ycbcr_bt2020", "ycbcr_bt_2020", "bt2020"),
    "lch": ("cielch", "cie_lch"),
    "oklab": ("ok_lab",),
    "oklch": ("ok_lch",),
    "rec2020": ("rec_2020", "bt_2020"),
    "displayp3": ("display_p3", "p3"),
    "adobergb": ("adobe_rgb",),
    "prophoto": ("prophoto_rgb",),
}

_D65_XN = 0.95047
_D65_YN = 1.0
_D65_ZN = 1.08883
_WORKING_RGB_ILLUMINANT = "D65"

_SRGB_TO_XYZ = (
    (0.4124564, 0.3575761, 0.1804375),
    (0.2126729, 0.7151522, 0.0721750),
    (0.0193339, 0.1191920, 0.9503041),
)

_XYZ_TO_SRGB = (
    (3.2404542, -1.5371385, -0.4985314),
    (-0.9692660, 1.8760108, 0.0415560),
    (0.0556434, -0.2040259, 1.0572252),
)

_REC2020_TO_XYZ = (
    (0.6369580, 0.1446169, 0.1688810),
    (0.2627002, 0.6779981, 0.0593017),
    (0.0000000, 0.0280727, 1.0609851),
)

_P3_TO_XYZ = (
    (0.4865709, 0.2656677, 0.1982173),
    (0.2289746, 0.6917385, 0.0792869),
    (0.0000000, 0.0451134, 1.0439444),
)

_ADOBE_TO_XYZ = (
    (0.5767309, 0.1855540, 0.1881852),
    (0.2973769, 0.6273491, 0.0752741),
    (0.0270343, 0.0706872, 0.9911085),
)

_PROPHOTO_TO_XYZ = (
    (0.7977604, 0.1351917, 0.0313534),
    (0.2880711, 0.7118432, 0.0000857),
    (0.0000000, 0.0000000, 0.8251046),
)

_D65_TO_D50 = (
    (1.0478112437, 0.0228866025, -0.0501269760),
    (0.0295423983, 0.9904844035, -0.0170490956),
    (-0.0092344897, 0.0150436168, 0.7521316355),
)

_D50_TO_D65 = (
    (0.9555766150, -0.0230393447, 0.0631636322),
    (-0.0282895442, 1.0099416174, 0.0210076550),
    (0.0122981657, -0.0204830252, 1.3299098264),
)


def _mat3_mul(mat: Tuple[Tuple[float, float, float], ...], vec: Tuple[float, float, float]) -> Tuple[float, float, float]:
    return (
        mat[0][0] * vec[0] + mat[0][1] * vec[1] + mat[0][2] * vec[2],
        mat[1][0] * vec[0] + mat[1][1] * vec[1] + mat[1][2] * vec[2],
        mat[2][0] * vec[0] + mat[2][1] * vec[1] + mat[2][2] * vec[2],
    )


def _mat3_inverse(mat: Tuple[Tuple[float, float, float], ...]) -> Tuple[Tuple[float, float, float], ...]:
    det = (
        mat[0][0] * (mat[1][1] * mat[2][2] - mat[1][2] * mat[2][1])
        - mat[0][1] * (mat[1][0] * mat[2][2] - mat[1][2] * mat[2][0])
        + mat[0][2] * (mat[1][0] * mat[2][1] - mat[1][1] * mat[2][0])
    )
    inv_det = 1.0 / det
    return (
        (
            (mat[1][1] * mat[2][2] - mat[1][2] * mat[2][1]) * inv_det,
            (mat[0][2] * mat[2][1] - mat[0][1] * mat[2][2]) * inv_det,
            (mat[0][1] * mat[1][2] - mat[0][2] * mat[1][1]) * inv_det,
        ),
        (
            (mat[1][2] * mat[2][0] - mat[1][0] * mat[2][2]) * inv_det,
            (mat[0][0] * mat[2][2] - mat[0][2] * mat[2][0]) * inv_det,
            (mat[0][2] * mat[1][0] - mat[0][0] * mat[1][2]) * inv_det,
        ),
        (
            (mat[1][0] * mat[2][1] - mat[1][1] * mat[2][0]) * inv_det,
            (mat[0][1] * mat[2][0] - mat[0][0] * mat[2][1]) * inv_det,
            (mat[0][0] * mat[1][1] - mat[0][1] * mat[1][0]) * inv_det,
        ),
    )


_WHITEPOINT_ADAPTATION_MATRICES = {
    ("D50", "D65"): _D50_TO_D65,
    ("D65", "D50"): _D65_TO_D50,
}

_XYZ_TO_REC2020 = _mat3_inverse(_REC2020_TO_XYZ)
_XYZ_TO_P3 = _mat3_inverse(_P3_TO_XYZ)
_XYZ_TO_ADOBE = _mat3_inverse(_ADOBE_TO_XYZ)
_XYZ_TO_PROPHOTO = _mat3_inverse(_PROPHOTO_TO_XYZ)


def _normalize_illuminant(name: Optional[str]) -> str:
    return str(name or "").upper()


def _adapt_xyz_whitepoint(
    xyz: Tuple[float, float, float],
    source_illuminant: Optional[str],
    destination_illuminant: Optional[str],
) -> Tuple[float, float, float]:
    source = _normalize_illuminant(source_illuminant)
    destination = _normalize_illuminant(destination_illuminant)
    if not source or not destination or source == destination:
        return xyz

    adaptation = _WHITEPOINT_ADAPTATION_MATRICES.get((source, destination))
    if adaptation is None:
        return xyz
    return _mat3_mul(adaptation, xyz)


def _adapt_xyz_to_working_illuminant(
    record: "ColorSpaceRecord",
    xyz: Tuple[float, float, float],
) -> Tuple[float, float, float]:
    return _adapt_xyz_whitepoint(xyz, record.illuminant, _WORKING_RGB_ILLUMINANT)


def _adapt_xyz_from_working_illuminant(
    record: "ColorSpaceRecord",
    xyz: Tuple[float, float, float],
) -> Tuple[float, float, float]:
    return _adapt_xyz_whitepoint(xyz, _WORKING_RGB_ILLUMINANT, record.illuminant)


@dataclass(frozen=True)
class ColorSpaceRecord:
    identifier: str
    name: str
    channels: int
    has_alpha: bool
    is_linear: bool
    illuminant: Optional[str]
    channel_min: Tuple[float, ...]
    channel_max: Tuple[float, ...]
    workflow_roles: Tuple[str, ...]
    integrations: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    aliases: Tuple[str, ...] = ()
    contract_id: str = HALA_IMAGE_COLORSPACE_RECORD_CONTRACT_ID
    semantic_tags: Tuple[str, ...] = _HALA_IMAGE_COLORSPACE_RECORD_SEMANTIC_TAGS
    schema_version: int = HALA_IMAGE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_IMAGE_OBJECT_VERSION_TAG
    asset_path: str = "visual_result_object_pack/color_space_table/record"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ColorSpaceTable:
    table_id: str
    records: Tuple[ColorSpaceRecord, ...]
    workflow_roles: Tuple[str, ...]
    integrations: Tuple[str, ...]
    diagnostics: Tuple[DiagnosticRecord, ...]
    contract_id: str = HALA_IMAGE_COLORSPACE_TABLE_CONTRACT_ID
    semantic_tags: Tuple[str, ...] = _HALA_IMAGE_COLORSPACE_TABLE_SEMANTIC_TAGS
    schema_version: int = HALA_IMAGE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_IMAGE_OBJECT_VERSION_TAG
    asset_path: str = "visual_result_object_pack/color_space_table"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("image_color_space_table", self.version_tag, self)


@dataclass(frozen=True)
class PixelObject:
    colorspace: ColorSpaceRecord
    values: Tuple[float, ...]
    source_dtype: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    contract_id: str = HALA_IMAGE_PIXEL_OBJECT_CONTRACT_ID
    semantic_tags: Tuple[str, ...] = _HALA_IMAGE_PIXEL_OBJECT_SEMANTIC_TAGS
    workspace_targets: Tuple[str, ...] = _HALA_IMAGE_WORKSPACE_TARGETS
    schema_version: int = HALA_IMAGE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_IMAGE_OBJECT_VERSION_TAG
    asset_path: str = "visual_result_object_pack/pixel_object"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("image_pixel_object", self.version_tag, self)


@dataclass(frozen=True)
class ColorConversionTraceStep:
    step_index: int
    source_colorspace: str
    destination_colorspace: str
    max_error: float
    elapsed_us: float

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ColorConversionTrace:
    source_colorspace: str
    destination_colorspace: str
    path: Tuple[str, ...]
    pixels_processed: int
    gamut_clipped: bool
    diagnostics: Tuple[DiagnosticRecord, ...]
    steps: Tuple[ColorConversionTraceStep, ...] = ()
    total_elapsed_us: float = 0.0
    final_step_max_error: float = 0.0
    backend: str = "python"
    contract_id: str = HALA_IMAGE_CONVERSION_TRACE_CONTRACT_ID
    semantic_tags: Tuple[str, ...] = _HALA_IMAGE_CONVERSION_TRACE_SEMANTIC_TAGS
    workspace_targets: Tuple[str, ...] = _HALA_IMAGE_WORKSPACE_TARGETS
    schema_version: int = HALA_IMAGE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_IMAGE_OBJECT_VERSION_TAG
    asset_path: str = "image_video_processing_cache_pack/conversion_trajectory_record"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("image_conversion_trajectory_record", self.version_tag, self)


@dataclass(frozen=True)
class PrecisionCard:
    source_colorspace: str
    destination_colorspace: str
    max_roundtrip_error: float
    mean_roundtrip_error: float
    max_channel_error: float
    sample_count: int
    is_lossless: bool
    note: str
    diagnostics: Tuple[DiagnosticRecord, ...]
    contract_level: str = ""
    interpretation_status: str = ""
    performance_path: str = ""
    stage: str = "foundation_frozen"
    contract_id: str = HALA_IMAGE_PRECISION_CARD_CONTRACT_ID
    semantic_tags: Tuple[str, ...] = _HALA_IMAGE_PRECISION_CARD_SEMANTIC_TAGS
    workspace_targets: Tuple[str, ...] = _HALA_IMAGE_WORKSPACE_TARGETS
    schema_version: int = HALA_IMAGE_OBJECT_SCHEMA_VERSION
    version_tag: str = HALA_IMAGE_OBJECT_VERSION_TAG
    asset_path: str = "image_video_processing_cache_pack/precision_card"

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)

    def to_workspace_record(self) -> Dict[str, Any]:
        return _workspace_record("image_precision_card", self.version_tag, self)


ConversionTrajectoryRecord = ColorConversionTrace


def _make_record(spec: Tuple[Any, ...]) -> ColorSpaceRecord:
    identifier, name, channels, has_alpha, is_linear, illuminant, channel_min, channel_max = spec
    diagnostics = (
        _diagnostic(
            "HALA_IMAGE_COLORSPACE_FROZEN",
            DiagnosticSeverity.INFO,
            f"{name} is frozen as a formal pixel/colorspace object",
            colorspace=identifier,
        ),
    )
    return ColorSpaceRecord(
        identifier=identifier,
        name=name,
        channels=channels,
        has_alpha=has_alpha,
        is_linear=is_linear,
        illuminant=illuminant,
        channel_min=tuple(float(v) for v in channel_min),
        channel_max=tuple(float(v) for v in channel_max),
        workflow_roles=(
            "visual_object_modeling_and_capture_boundary_confirmation",
            "data_ingress_and_annotation_asset_loading",
            "algorithm_selection_and_processing_chain_configuration",
        ),
        integrations=(
            "desktop_shell.workspace",
            "task_scheduler",
            "project_space",
        ),
        diagnostics=diagnostics,
        aliases=tuple(_COLORSPACE_ALIAS_SPECS.get(identifier, ())),
    )


_COLORSPACE_RECORD_LIST = tuple(_make_record(spec) for spec in _COLORSPACE_SPECS)


def _colorspace_lookup_keys(record: ColorSpaceRecord) -> Tuple[str, ...]:
    keys = [_normalize_colorspace_name(record.identifier), _normalize_colorspace_name(record.name)]
    keys.extend(_normalize_colorspace_name(alias) for alias in record.aliases)
    return tuple(dict.fromkeys(key for key in keys if key))


_COLORSPACE_RECORDS = {
    key: record
    for record in _COLORSPACE_RECORD_LIST
    for key in _colorspace_lookup_keys(record)
}
_COLORSPACE_IDS = {
    record.identifier: index
    for index, record in enumerate(_COLORSPACE_RECORD_LIST)
}
_HALA_MAX_NDIM = 32
_HALA_DTYPE_F32 = 0
_HALA_DTYPE_F64 = 1
_HALA_DTYPE_I32 = 4
_HALA_DTYPE_U8 = 6
_HALA_DTYPE_BOOL = 7
_HALA_STATUS_OK = 0
_HALA_DELTA_E_CIE76 = 0
_HALA_DELTA_E_CIE94 = 1
_HALA_DELTA_E_CIEDE2000 = 2
_HALA_NUMPY_DTYPE_FROM_CODE = {
    _HALA_DTYPE_F32: np.dtype(np.float32),
    _HALA_DTYPE_F64: np.dtype(np.float64),
    _HALA_DTYPE_I32: np.dtype(np.int32),
    _HALA_DTYPE_U8: np.dtype(np.uint8),
    _HALA_DTYPE_BOOL: np.dtype(bool),
}
_HALA_NATIVE_PIXEL_API_CONFIGURED = False
_HALA_NATIVE_IMAGE_COLOR_API_CONFIGURED = False
_HALA_NATIVE_ADAPTATION_PROBE_ATOL = 1.0e-4
_HALA_NATIVE_ADAPTATION_PROBE_CACHE: Dict[Tuple[str, str], bool] = {}


class _HalaNativePixel(_ctypes.Structure):
    _fields_ = [
        ("ch", _ctypes.c_double * 8),
        ("num_channels", _ctypes.c_int32),
        ("colorspace", _ctypes.c_int32),
        ("source_dtype", _ctypes.c_int32),
    ]


class _HalaNativeTraceStep(_ctypes.Structure):
    _fields_ = [
        ("from_cs", _ctypes.c_int32),
        ("to_cs", _ctypes.c_int32),
        ("max_error", _ctypes.c_double),
        ("elapsed_us", _ctypes.c_double),
    ]


class _HalaNativeTrace(_ctypes.Structure):
    _fields_ = [
        ("steps", _HalaNativeTraceStep * 8),
        ("num_steps", _ctypes.c_int32),
        ("original_cs", _ctypes.c_int32),
        ("final_cs", _ctypes.c_int32),
        ("total_elapsed_us", _ctypes.c_double),
        ("gamut_clipped", _ctypes.c_bool),
        ("pixels_processed", _ctypes.c_int64),
    ]


class _HalaNativePrecisionCard(_ctypes.Structure):
    _fields_ = [
        ("src_cs", _ctypes.c_int32),
        ("dst_cs", _ctypes.c_int32),
        ("max_roundtrip_error", _ctypes.c_double),
        ("mean_roundtrip_error", _ctypes.c_double),
        ("max_channel_error", _ctypes.c_double),
        ("test_sample_count", _ctypes.c_int32),
        ("is_lossless", _ctypes.c_bool),
        ("notes", _ctypes.c_char_p),
    ]


class _HalaNativeArray(_ctypes.Structure):
    _fields_ = [
        ("data", _ctypes.c_void_p),
        ("shape", _ctypes.c_int64 * _HALA_MAX_NDIM),
        ("strides", _ctypes.c_int64 * _HALA_MAX_NDIM),
        ("ndim", _ctypes.c_int32),
        ("size", _ctypes.c_int64),
        ("dtype", _ctypes.c_int32),
        ("refcount", _ctypes.c_int32),
        ("flags", _ctypes.c_uint32),
        ("base", _ctypes.c_void_p),
    ]


def _native_colorspace_name(colorspace_id: int) -> str:
    if 0 <= colorspace_id < len(_COLORSPACE_RECORD_LIST):
        return _COLORSPACE_RECORD_LIST[colorspace_id].identifier
    return "rgb"


def _configure_native_pixel_api(lib: Any) -> Any:
    global _HALA_NATIVE_PIXEL_API_CONFIGURED
    if _HALA_NATIVE_PIXEL_API_CONFIGURED:
        return lib

    lib.hala_color_trace_enable.argtypes = [_ctypes.c_bool]
    lib.hala_color_trace_enable.restype = None
    lib.hala_color_trace_get_last.argtypes = []
    lib.hala_color_trace_get_last.restype = _ctypes.POINTER(_HalaNativeTrace)
    lib.hala_color_trace_reset.argtypes = []
    lib.hala_color_trace_reset.restype = None
    lib.hala_pixel_convert.argtypes = [_ctypes.POINTER(_HalaNativePixel), _ctypes.c_int32]
    lib.hala_pixel_convert.restype = _HalaNativePixel
    lib.hala_precision_card_compute.argtypes = [_ctypes.c_int32, _ctypes.c_int32, _ctypes.c_int32]
    lib.hala_precision_card_compute.restype = _HalaNativePrecisionCard

    _HALA_NATIVE_PIXEL_API_CONFIGURED = True
    return lib


def _configure_native_image_color_api(lib: Any) -> Any:
    global _HALA_NATIVE_IMAGE_COLOR_API_CONFIGURED
    if _HALA_NATIVE_IMAGE_COLOR_API_CONFIGURED:
        return lib

    lib = _configure_native_pixel_api(lib)
    required = (
        "hala_array_from_data",
        "hala_array_decref",
        "hala_image_convert_colorspace",
        "hala_image_split_channels",
        "hala_image_merge_channels",
        "hala_delta_e_map",
    )
    if any(not hasattr(lib, name) for name in required):
        return None

    lib.hala_array_from_data.argtypes = [
        _ctypes.c_void_p,
        _ctypes.c_int32,
        _ctypes.POINTER(_ctypes.c_int64),
        _ctypes.c_int32,
    ]
    lib.hala_array_from_data.restype = _ctypes.POINTER(_HalaNativeArray)
    lib.hala_array_decref.argtypes = [_ctypes.POINTER(_HalaNativeArray)]
    lib.hala_array_decref.restype = None
    lib.hala_image_convert_colorspace.argtypes = [
        _ctypes.POINTER(_HalaNativeArray),
        _ctypes.c_int32,
        _ctypes.c_int32,
    ]
    lib.hala_image_convert_colorspace.restype = _ctypes.POINTER(_HalaNativeArray)
    lib.hala_image_split_channels.argtypes = [
        _ctypes.POINTER(_HalaNativeArray),
        _ctypes.POINTER(_ctypes.POINTER(_HalaNativeArray)),
        _ctypes.POINTER(_ctypes.c_int32),
    ]
    lib.hala_image_split_channels.restype = _ctypes.c_int32
    lib.hala_image_merge_channels.argtypes = [
        _ctypes.POINTER(_ctypes.POINTER(_HalaNativeArray)),
        _ctypes.c_int32,
    ]
    lib.hala_image_merge_channels.restype = _ctypes.POINTER(_HalaNativeArray)
    lib.hala_delta_e_map.argtypes = [
        _ctypes.POINTER(_HalaNativeArray),
        _ctypes.POINTER(_HalaNativeArray),
        _ctypes.c_int32,
    ]
    lib.hala_delta_e_map.restype = _ctypes.POINTER(_HalaNativeArray)

    _HALA_NATIVE_IMAGE_COLOR_API_CONFIGURED = True
    return lib


def _get_native_pixel_lib() -> Any:
    lib = get_c_library()
    if lib is None:
        return None
    try:
        return _configure_native_pixel_api(lib)
    except Exception:
        return None


def _get_native_image_color_lib() -> Any:
    lib = get_c_library()
    if lib is None:
        return None
    try:
        return _configure_native_image_color_api(lib)
    except Exception:
        return None


def _clone_pixel_object(
    pixel: PixelObject,
    diagnostics: Tuple[DiagnosticRecord, ...],
) -> PixelObject:
    return PixelObject(
        colorspace=pixel.colorspace,
        values=pixel.values,
        source_dtype=pixel.source_dtype,
        diagnostics=diagnostics,
        workspace_targets=pixel.workspace_targets,
        schema_version=pixel.schema_version,
        version_tag=pixel.version_tag,
        asset_path=pixel.asset_path,
    )


def _preserve_identity_pixel_diagnostics(source: PixelObject, result: PixelObject) -> PixelObject:
    if not source.diagnostics:
        return result
    if source.colorspace.identifier != result.colorspace.identifier:
        return result
    if source.values != result.values:
        return result
    if source.diagnostics == result.diagnostics:
        return result
    return _clone_pixel_object(result, source.diagnostics)


def _conversion_path(source_colorspace: str, destination_colorspace: str) -> Tuple[str, ...]:
    if source_colorspace == destination_colorspace:
        return (source_colorspace,)
    if source_colorspace == "rgb" or destination_colorspace == "rgb":
        return (source_colorspace, destination_colorspace)
    return (source_colorspace, "rgb", destination_colorspace)


def _conversion_illuminant_adaptations(
    source_record: ColorSpaceRecord,
    destination_record: ColorSpaceRecord,
) -> Tuple[Dict[str, str], ...]:
    if source_record.identifier == destination_record.identifier:
        return ()

    adaptations = []
    source_illuminant = _normalize_illuminant(source_record.illuminant)
    destination_illuminant = _normalize_illuminant(destination_record.illuminant)

    if source_illuminant and source_illuminant != _WORKING_RGB_ILLUMINANT:
        adaptations.append(
            {
                "edge": "source_to_working_rgb",
                "source_illuminant": source_illuminant,
                "destination_illuminant": _WORKING_RGB_ILLUMINANT,
                "colorspace": source_record.identifier,
            }
        )
    if destination_illuminant and destination_illuminant != _WORKING_RGB_ILLUMINANT:
        adaptations.append(
            {
                "edge": "working_rgb_to_destination",
                "source_illuminant": _WORKING_RGB_ILLUMINANT,
                "destination_illuminant": destination_illuminant,
                "colorspace": destination_record.identifier,
            }
        )

    return tuple(adaptations)


def _conversion_trace_diagnostics(
    source_record: ColorSpaceRecord,
    destination_record: ColorSpaceRecord,
    *,
    path: Tuple[str, ...],
    backend: str,
    step_count: int,
    final_step_max_error: float,
    total_elapsed_us: float,
    message: str,
) -> Tuple[DiagnosticRecord, ...]:
    diagnostics = [
        _diagnostic(
            "HALA_IMAGE_CONVERSION_TRACE_READY",
            DiagnosticSeverity.INFO,
            message,
            path=path,
            backend=backend,
            step_count=step_count,
            final_step_max_error=final_step_max_error,
            total_elapsed_us=total_elapsed_us,
        )
    ]

    adaptations = _conversion_illuminant_adaptations(source_record, destination_record)
    if adaptations:
        diagnostics.append(
            _diagnostic(
                "HALA_IMAGE_ILLUMINANT_ADAPTATION_APPLIED",
                DiagnosticSeverity.INFO,
                "chromatic adaptation applied to honor the frozen colorspace illuminant contract",
                source_colorspace=source_record.identifier,
                destination_colorspace=destination_record.identifier,
                working_illuminant=_WORKING_RGB_ILLUMINANT,
                adaptation_count=len(adaptations),
                adaptations=adaptations,
            )
        )

    return tuple(diagnostics)


def _conversion_requires_illuminant_adaptation(
    source_record: ColorSpaceRecord,
    destination_record: ColorSpaceRecord,
) -> bool:
    return bool(_conversion_illuminant_adaptations(source_record, destination_record))


def _trace_steps_from_path(
    path: Tuple[str, ...],
    final_step_error: float,
    total_elapsed_us: float,
) -> Tuple[ColorConversionTraceStep, ...]:
    if not path:
        return ()

    if len(path) == 1:
        return ()

    if len(path) == 2:
        return (
            ColorConversionTraceStep(
                step_index=0,
                source_colorspace=path[0],
                destination_colorspace=path[1],
                max_error=final_step_error,
                elapsed_us=total_elapsed_us,
            ),
        )

    split_elapsed_us = total_elapsed_us * 0.5
    final_elapsed_us = total_elapsed_us - split_elapsed_us
    steps = [
        ColorConversionTraceStep(
            step_index=0,
            source_colorspace=path[0],
            destination_colorspace=path[1],
            max_error=0.0,
            elapsed_us=split_elapsed_us,
        )
    ]
    for index in range(1, len(path) - 1):
        is_final = index == len(path) - 2
        steps.append(
            ColorConversionTraceStep(
                step_index=index,
                source_colorspace=path[index],
                destination_colorspace=path[index + 1],
                max_error=final_step_error if is_final else 0.0,
                elapsed_us=final_elapsed_us if is_final else 0.0,
            )
        )
    return tuple(steps)


def _native_trace_steps(trace: _HalaNativeTrace) -> Tuple[ColorConversionTraceStep, ...]:
    step_count = max(0, min(int(trace.num_steps), len(trace.steps)))
    if step_count == 1:
        step = trace.steps[0]
        if int(step.from_cs) == int(step.to_cs):
            return ()
    steps = []
    for index in range(step_count):
        step = trace.steps[index]
        steps.append(
            ColorConversionTraceStep(
                step_index=index,
                source_colorspace=_native_colorspace_name(int(step.from_cs)),
                destination_colorspace=_native_colorspace_name(int(step.to_cs)),
                max_error=float(step.max_error),
                elapsed_us=float(step.elapsed_us),
            )
        )
    return tuple(steps)


def _max_abs_diff(left: np.ndarray, right: np.ndarray) -> float:
    if left.size == 0 or right.size == 0:
        return 0.0
    return float(np.max(np.abs(left - right)))


def _precision_note_fields(note: str) -> Dict[str, str]:
    tokens = [item for item in str(note).split(";") if item]
    contract_level = tokens[0] if tokens else ""
    interpretation_status = ""
    performance_path = ""
    stage = "foundation_frozen"
    for token in tokens[1:]:
        if token.startswith("performance_path="):
            performance_path = token.split("=", 1)[1]
        elif token.startswith("stage="):
            stage = token.split("=", 1)[1]
        elif not interpretation_status:
            interpretation_status = token
    return {
        "contract_level": contract_level,
        "interpretation_status": interpretation_status,
        "performance_path": performance_path,
        "stage": stage,
    }


def _native_trace_path(trace: _HalaNativeTrace) -> Tuple[str, ...]:
    path = [_native_colorspace_name(int(trace.original_cs))]
    step_count = max(0, min(int(trace.num_steps), len(trace.steps)))
    for index in range(step_count):
        name = _native_colorspace_name(int(trace.steps[index].to_cs))
        if path[-1] != name:
            path.append(name)
    return tuple(path)


def _python_converted_pixel_values(
    src_record: ColorSpaceRecord,
    dst_record: ColorSpaceRecord,
    values: np.ndarray,
) -> np.ndarray:
    src_values = np.asarray(values, dtype=np.float64)
    rgb = _pixel_to_linear_rgb(src_record, src_values)
    converted = np.asarray(_linear_rgb_to_pixel(dst_record, rgb), dtype=np.float64)
    if dst_record.has_alpha and src_record.has_alpha:
        converted[-1] = src_values[src_record.channels - 1]
    dst_min = np.asarray(dst_record.channel_min, dtype=np.float64)
    dst_max = np.asarray(dst_record.channel_max, dtype=np.float64)
    return np.clip(converted, dst_min, dst_max)


def _native_probe_pixel_values(
    lib: Any,
    src_record: ColorSpaceRecord,
    dst_record: ColorSpaceRecord,
    values: np.ndarray,
) -> np.ndarray:
    src_id = _COLORSPACE_IDS.get(src_record.identifier)
    dst_id = _COLORSPACE_IDS.get(dst_record.identifier)
    if src_id is None or dst_id is None:
        raise ValueError("unsupported colorspace id for native probe")

    src_pixel = _HalaNativePixel()
    src_pixel.num_channels = int(src_record.channels)
    src_pixel.colorspace = int(src_id)
    src_pixel.source_dtype = _HALA_DTYPE_F64
    for index, value in enumerate(np.asarray(values, dtype=np.float64)):
        src_pixel.ch[index] = float(value)

    native_pixel = lib.hala_pixel_convert(_ctypes.byref(src_pixel), int(dst_id))
    channel_count = int(native_pixel.num_channels)
    if channel_count <= 0 or channel_count > dst_record.channels:
        channel_count = dst_record.channels
    return np.asarray(
        [float(native_pixel.ch[index]) for index in range(channel_count)],
        dtype=np.float64,
    )


def _native_adaptation_probe_samples(record: ColorSpaceRecord) -> Tuple[np.ndarray, ...]:
    channel_min = np.asarray(record.channel_min, dtype=np.float64)
    channel_max = np.asarray(record.channel_max, dtype=np.float64)
    midpoint = 0.5 * (channel_min + channel_max)
    ratios = np.asarray(
        [math.fmod((index + 1) * 0.2718281828459045, 1.0) for index in range(record.channels)],
        dtype=np.float64,
    )
    shaped = channel_min + (channel_max - channel_min) * ratios
    return (
        channel_max,
        midpoint,
        shaped,
    )


def _native_pair_contract_qualified(
    lib: Any,
    src_record: ColorSpaceRecord,
    dst_record: ColorSpaceRecord,
) -> bool:
    if not _conversion_requires_illuminant_adaptation(src_record, dst_record):
        return True

    cache_key = (src_record.identifier, dst_record.identifier)
    cached = _HALA_NATIVE_ADAPTATION_PROBE_CACHE.get(cache_key)
    if cached is not None:
        return cached

    qualified = True
    try:
        for sample in _native_adaptation_probe_samples(src_record):
            expected = _python_converted_pixel_values(src_record, dst_record, sample)
            actual = _native_probe_pixel_values(lib, src_record, dst_record, sample)
            if expected.shape != actual.shape or not np.allclose(
                actual,
                expected,
                atol=_HALA_NATIVE_ADAPTATION_PROBE_ATOL,
                rtol=0.0,
            ):
                qualified = False
                break
    except Exception:
        qualified = False

    _HALA_NATIVE_ADAPTATION_PROBE_CACHE[cache_key] = qualified
    return qualified


def _native_convert_pixel_object(
    pixel: PixelObject,
    dst_record: ColorSpaceRecord,
) -> Optional[Tuple[PixelObject, ColorConversionTrace]]:
    lib = _get_native_pixel_lib()
    src_id = _COLORSPACE_IDS.get(pixel.colorspace.identifier)
    dst_id = _COLORSPACE_IDS.get(dst_record.identifier)
    if lib is None or src_id is None or dst_id is None:
        return None
    if not _native_pair_contract_qualified(lib, pixel.colorspace, dst_record):
        return None

    src_pixel = _HalaNativePixel()
    src_pixel.num_channels = int(pixel.colorspace.channels)
    src_pixel.colorspace = int(src_id)
    src_pixel.source_dtype = _HALA_DTYPE_F64
    for index, value in enumerate(pixel.values):
        src_pixel.ch[index] = float(value)

    native_trace = None
    try:
        lib.hala_color_trace_enable(True)
        lib.hala_color_trace_reset()
        native_pixel = lib.hala_pixel_convert(_ctypes.byref(src_pixel), int(dst_id))
        trace_ptr = lib.hala_color_trace_get_last()
        if trace_ptr:
            native_trace = trace_ptr.contents
    except Exception:
        return None
    finally:
        try:
            lib.hala_color_trace_enable(False)
        except Exception:
            pass

    channel_count = int(native_pixel.num_channels)
    if channel_count <= 0 or channel_count > dst_record.channels:
        channel_count = dst_record.channels

    converted = np.asarray(
        [float(native_pixel.ch[index]) for index in range(channel_count)],
        dtype=np.float64,
    )
    result = make_pixel_object(converted, dst_record.identifier, source_dtype=pixel.source_dtype)
    result = _preserve_identity_pixel_diagnostics(pixel, result)

    path = (
        (pixel.colorspace.identifier,)
        if pixel.colorspace.identifier == dst_record.identifier
        else (
            (pixel.colorspace.identifier, dst_record.identifier)
            if pixel.colorspace.identifier == "rgb" or dst_record.identifier == "rgb"
            else (pixel.colorspace.identifier, "rgb", dst_record.identifier)
        )
    )
    gamut_clipped = False
    steps = ()
    total_elapsed_us = 0.0
    final_step_max_error = 0.0
    if native_trace is not None:
        path = _native_trace_path(native_trace)
        gamut_clipped = bool(native_trace.gamut_clipped)
        steps = _native_trace_steps(native_trace)
        total_elapsed_us = float(native_trace.total_elapsed_us)
        if steps:
            final_step_max_error = steps[-1].max_error

    if gamut_clipped and not any(diag.code == "HALA_IMAGE_PIXEL_CLIPPED" for diag in result.diagnostics):
        result = _clone_pixel_object(
            result,
            result.diagnostics + (
                _diagnostic(
                    "HALA_IMAGE_PIXEL_CLIPPED",
                    DiagnosticSeverity.WARNING,
                    "pixel values were clipped into the frozen colorspace range",
                    colorspace=dst_record.identifier,
                ),
            ),
        )

    trace = ColorConversionTrace(
        source_colorspace=pixel.colorspace.identifier,
        destination_colorspace=dst_record.identifier,
        path=path,
        pixels_processed=1,
        gamut_clipped=gamut_clipped,
        diagnostics=_conversion_trace_diagnostics(
            pixel.colorspace,
            dst_record,
            path=path,
            backend="c_ctypes",
            step_count=len(steps),
            final_step_max_error=final_step_max_error,
            total_elapsed_us=total_elapsed_us,
            message="pixel conversion trace recorded through the frozen image workflow",
        ),
        steps=steps,
        total_elapsed_us=total_elapsed_us,
        final_step_max_error=final_step_max_error,
        backend="c_ctypes",
    )
    return result, trace


def _native_compute_precision_card(
    src_record: ColorSpaceRecord,
    dst_record: ColorSpaceRecord,
    actual_samples: int,
) -> Optional[PrecisionCard]:
    lib = _get_native_pixel_lib()
    src_id = _COLORSPACE_IDS.get(src_record.identifier)
    dst_id = _COLORSPACE_IDS.get(dst_record.identifier)
    if lib is None or src_id is None or dst_id is None:
        return None
    if not _native_pair_contract_qualified(lib, src_record, dst_record):
        return None

    try:
        native_card = lib.hala_precision_card_compute(int(src_id), int(dst_id), int(actual_samples))
    except Exception:
        return None

    note = native_card.notes.decode("utf-8") if native_card.notes else ""
    if not note:
        note = _precision_note(float(native_card.max_roundtrip_error), float(native_card.mean_roundtrip_error))
    note_fields = _precision_note_fields(note)
    severity = DiagnosticSeverity.INFO if "formal_external_contract" in note else DiagnosticSeverity.WARNING

    return PrecisionCard(
        source_colorspace=src_record.identifier,
        destination_colorspace=dst_record.identifier,
        max_roundtrip_error=float(native_card.max_roundtrip_error),
        mean_roundtrip_error=float(native_card.mean_roundtrip_error),
        max_channel_error=float(native_card.max_channel_error),
        sample_count=max(3, int(native_card.test_sample_count)),
        is_lossless=bool(native_card.is_lossless),
        note=note,
        diagnostics=(
            _diagnostic(
                "HALA_IMAGE_PRECISION_CARD_READY",
                severity,
                "precision card computed through the frozen pixel/colorspace workflow",
                source=src_record.identifier,
                destination=dst_record.identifier,
                samples=max(3, int(native_card.test_sample_count)),
                backend="c_ctypes",
                contract_level=note_fields["contract_level"],
                interpretation_status=note_fields["interpretation_status"],
                performance_path=note_fields["performance_path"],
                stage=note_fields["stage"],
            ),
        ),
        contract_level=note_fields["contract_level"],
        interpretation_status=note_fields["interpretation_status"],
        performance_path=note_fields["performance_path"],
        stage=note_fields["stage"],
    )


def _native_dtype_code(dtype: np.dtype) -> Optional[int]:
    np_dtype = np.dtype(dtype)
    if np_dtype == np.dtype(np.float32):
        return _HALA_DTYPE_F32
    if np_dtype == np.dtype(np.float64):
        return _HALA_DTYPE_F64
    if np_dtype == np.dtype(np.int32):
        return _HALA_DTYPE_I32
    if np_dtype == np.dtype(np.uint8):
        return _HALA_DTYPE_U8
    if np_dtype == np.dtype(bool):
        return _HALA_DTYPE_BOOL
    return None


def _native_array_from_numpy(lib: Any, array: np.ndarray) -> Optional[Tuple[np.ndarray, Any]]:
    native = np.ascontiguousarray(array)
    dtype_code = _native_dtype_code(native.dtype)
    if dtype_code is None:
        return None
    shape = (_ctypes.c_int64 * native.ndim)(*(int(dim) for dim in native.shape))
    handle = lib.hala_array_from_data(
        native.ctypes.data_as(_ctypes.c_void_p),
        _ctypes.c_int32(native.ndim),
        shape,
        _ctypes.c_int32(dtype_code),
    )
    if not handle:
        return None
    return native, handle


def _native_array_to_numpy(handle: Any) -> np.ndarray:
    if not handle:
        raise ValueError("null hala_array_t handle")

    array_view = handle.contents
    np_dtype = _HALA_NUMPY_DTYPE_FROM_CODE.get(int(array_view.dtype))
    if np_dtype is None:
        raise TypeError(f"unsupported HaLa image dtype code: {array_view.dtype}")

    size = int(array_view.size)
    nbytes = size * np_dtype.itemsize
    raw = _ctypes.string_at(array_view.data, nbytes)
    dense = np.frombuffer(raw, dtype=np_dtype, count=size).copy()
    shape = tuple(int(array_view.shape[index]) for index in range(int(array_view.ndim)))
    if not shape:
        return dense.reshape(())
    return dense.reshape(shape)


def _native_color_trace_to_record(
    source_record: ColorSpaceRecord,
    destination_record: ColorSpaceRecord,
    native_trace: Optional[_HalaNativeTrace],
    pixels_processed: int,
) -> ColorConversionTrace:
    path = _conversion_path(source_record.identifier, destination_record.identifier)
    gamut_clipped = False
    steps = ()
    total_elapsed_us = 0.0
    final_step_max_error = 0.0

    if native_trace is not None:
        path = _native_trace_path(native_trace)
        gamut_clipped = bool(native_trace.gamut_clipped)
        steps = _native_trace_steps(native_trace)
        total_elapsed_us = float(native_trace.total_elapsed_us)
        pixels_processed = max(1, int(native_trace.pixels_processed))
        if steps:
            final_step_max_error = steps[-1].max_error

    return ColorConversionTrace(
        source_colorspace=source_record.identifier,
        destination_colorspace=destination_record.identifier,
        path=path,
        pixels_processed=max(1, int(pixels_processed)),
        gamut_clipped=gamut_clipped,
        diagnostics=_conversion_trace_diagnostics(
            source_record,
            destination_record,
            path=path,
            backend="c_ctypes",
            step_count=len(steps),
            final_step_max_error=final_step_max_error,
            total_elapsed_us=total_elapsed_us,
            message="image conversion trace recorded through the formal image colorspace workflow",
        ),
        steps=steps,
        total_elapsed_us=total_elapsed_us,
        final_step_max_error=final_step_max_error,
        backend="c_ctypes",
    )


def _colorspace_uses_unit_interval(record: ColorSpaceRecord) -> bool:
    return all(float(value) >= 0.0 for value in record.channel_min) and all(
        float(value) <= 1.0 for value in record.channel_max
    )


def _coerce_image_to_formal_array(image: np.ndarray, record: ColorSpaceRecord) -> np.ndarray:
    array = np.asarray(image)

    if array.ndim == 2:
        if record.channels != 1:
            raise ValueError(
                f"colorspace {record.identifier} expects {record.channels} channels but received a 2D image"
            )
    elif array.ndim == 3:
        if array.shape[2] != record.channels:
            raise ValueError(
                f"colorspace {record.identifier} expects {record.channels} channels but received {array.shape[2]}"
            )
    else:
        raise ValueError("image colorspace conversion expects a 2D grayscale image or a 3D channel-last image")

    if np.issubdtype(array.dtype, np.bool_):
        result = array.astype(np.float64, copy=False)
    elif np.issubdtype(array.dtype, np.integer):
        result = array.astype(np.float64)
        if _colorspace_uses_unit_interval(record):
            info = np.iinfo(array.dtype)
            if info.max > 1:
                result /= float(info.max)
    else:
        result = array.astype(np.float64, copy=False)
        if _colorspace_uses_unit_interval(record):
            finite = result[np.isfinite(result)]
            if finite.size:
                finite_min = float(finite.min())
                finite_max = float(finite.max())
                if finite_min >= 0.0 and finite_max > 1.0 + 1.0e-12 and finite_max <= 255.0 + 1.0e-12:
                    result = result / 255.0

    return np.ascontiguousarray(result)


def _image_pixels_view(image: np.ndarray, channels: int) -> np.ndarray:
    array = np.asarray(image, dtype=np.float64)
    if channels == 1:
        return array.reshape(-1, 1)
    return array.reshape(-1, channels)


def _image_from_pixels(pixels: np.ndarray, height: int, width: int, channels: int) -> np.ndarray:
    if channels == 1:
        return pixels.reshape(height, width)
    return pixels.reshape(height, width, channels)


def _native_convert_image_colorspace(
    image: np.ndarray,
    src_record: ColorSpaceRecord,
    dst_record: ColorSpaceRecord,
) -> Optional[Tuple[np.ndarray, ColorConversionTrace]]:
    lib = _get_native_image_color_lib()
    src_id = _COLORSPACE_IDS.get(src_record.identifier)
    dst_id = _COLORSPACE_IDS.get(dst_record.identifier)
    if lib is None or src_id is None or dst_id is None:
        return None
    if not _native_pair_contract_qualified(lib, src_record, dst_record):
        return None

    bridge = _native_array_from_numpy(lib, image.astype(np.float64, copy=False))
    if bridge is None:
        return None
    _, src_handle = bridge

    out_handle = None
    native_trace = None
    try:
        lib.hala_color_trace_enable(True)
        lib.hala_color_trace_reset()
        out_handle = lib.hala_image_convert_colorspace(src_handle, int(src_id), int(dst_id))
        trace_ptr = lib.hala_color_trace_get_last()
        if trace_ptr:
            native_trace = trace_ptr.contents
        if not out_handle:
            return None
        converted = _native_array_to_numpy(out_handle)
    except Exception:
        return None
    finally:
        try:
            lib.hala_color_trace_enable(False)
        except Exception:
            pass
        if out_handle:
            lib.hala_array_decref(out_handle)
        lib.hala_array_decref(src_handle)

    trace = _native_color_trace_to_record(src_record, dst_record, native_trace, int(image.shape[0] * image.shape[1]))
    return converted, trace


def _native_split_image_channels(image: np.ndarray) -> Optional[Tuple[np.ndarray, ...]]:
    if image.ndim != 3:
        return None

    lib = _get_native_image_color_lib()
    if lib is None:
        return None

    bridge = _native_array_from_numpy(lib, image)
    if bridge is None:
        return None
    _, image_handle = bridge

    channel_handles = (_ctypes.POINTER(_HalaNativeArray) * int(image.shape[2]))()
    num_channels = _ctypes.c_int32(0)
    try:
        status = lib.hala_image_split_channels(image_handle, channel_handles, _ctypes.byref(num_channels))
        if int(status) != _HALA_STATUS_OK:
            return None
        return tuple(
            _native_array_to_numpy(channel_handles[index])
            for index in range(int(num_channels.value))
        )
    except Exception:
        return None
    finally:
        for index in range(int(num_channels.value)):
            if channel_handles[index]:
                lib.hala_array_decref(channel_handles[index])
        lib.hala_array_decref(image_handle)


def _native_merge_image_channels(channels: Sequence[np.ndarray]) -> Optional[np.ndarray]:
    if not channels:
        return None

    lib = _get_native_image_color_lib()
    if lib is None:
        return None

    common_dtype = np.result_type(*[np.asarray(channel).dtype for channel in channels])
    if _native_dtype_code(common_dtype) is None:
        return None

    native_channels = [np.ascontiguousarray(np.asarray(channel), dtype=common_dtype) for channel in channels]
    handles = []
    try:
        for channel in native_channels:
            bridge = _native_array_from_numpy(lib, channel)
            if bridge is None:
                return None
            _, handle = bridge
            handles.append(handle)

        handle_array = (_ctypes.POINTER(_HalaNativeArray) * len(handles))(*handles)
        out_handle = lib.hala_image_merge_channels(handle_array, _ctypes.c_int32(len(handles)))
        if not out_handle:
            return None
        try:
            return _native_array_to_numpy(out_handle)
        finally:
            lib.hala_array_decref(out_handle)
    except Exception:
        return None
    finally:
        for handle in handles:
            lib.hala_array_decref(handle)


def _native_delta_e_map(lab_a: np.ndarray, lab_b: np.ndarray, method_code: int) -> Optional[np.ndarray]:
    lib = _get_native_image_color_lib()
    if lib is None:
        return None

    bridge_a = _native_array_from_numpy(lib, np.ascontiguousarray(lab_a, dtype=np.float64))
    bridge_b = _native_array_from_numpy(lib, np.ascontiguousarray(lab_b, dtype=np.float64))
    if bridge_a is None or bridge_b is None:
        return None

    _, handle_a = bridge_a
    _, handle_b = bridge_b
    out_handle = None
    try:
        out_handle = lib.hala_delta_e_map(handle_a, handle_b, _ctypes.c_int32(method_code))
        if not out_handle:
            return None
        return _native_array_to_numpy(out_handle)
    except Exception:
        return None
    finally:
        if out_handle:
            lib.hala_array_decref(out_handle)
        lib.hala_array_decref(handle_a)
        lib.hala_array_decref(handle_b)


def list_color_spaces() -> Tuple[ColorSpaceRecord, ...]:
    return _COLORSPACE_RECORD_LIST


def build_color_space_table() -> ColorSpaceTable:
    records = list_color_spaces()
    return ColorSpaceTable(
        table_id="hala.image.colorspace.table.v1",
        records=records,
        workflow_roles=(
            "visual_object_modeling_and_capture_boundary_confirmation",
            "data_ingress_and_annotation_asset_loading",
            "algorithm_selection_and_processing_chain_configuration",
        ),
        integrations=_HALA_IMAGE_WORKSPACE_TARGETS,
        diagnostics=(
            _diagnostic(
                "HALA_IMAGE_COLORSPACE_TABLE_FROZEN",
                DiagnosticSeverity.INFO,
                "color space table is frozen as a formal image foundation object",
                record_count=len(records),
                alias_count=sum(len(record.aliases) for record in records),
            ),
        ),
    )


def describe_color_space(colorspace: str) -> ColorSpaceRecord:
    key = _normalize_colorspace_name(colorspace)
    if key not in _COLORSPACE_RECORDS:
        raise ValueError(f"unsupported colorspace: {colorspace}")
    return _COLORSPACE_RECORDS[key]


def make_pixel_object(
    values: Union[np.ndarray, Tuple[float, ...], list],
    colorspace: str = "rgb",
    source_dtype: str = "float64",
) -> PixelObject:
    record = describe_color_space(colorspace)
    array = np.asarray(values, dtype=np.float64).reshape(-1)
    diagnostics = []

    if array.size == record.channels - 1 and record.has_alpha:
        array = np.concatenate([array, np.array([record.channel_max[-1]], dtype=np.float64)])
        diagnostics.append(
            _diagnostic(
                "HALA_IMAGE_ALPHA_DEFAULTED",
                DiagnosticSeverity.INFO,
                "alpha channel defaulted to the colorspace maximum",
                colorspace=record.identifier,
            )
        )

    if array.size != record.channels:
        raise ValueError(
            f"colorspace {record.identifier} expects {record.channels} channels, got {array.size}"
        )

    clipped = np.clip(array, np.asarray(record.channel_min), np.asarray(record.channel_max))
    if not np.allclose(clipped, array):
        diagnostics.append(
            _diagnostic(
                "HALA_IMAGE_PIXEL_CLIPPED",
                DiagnosticSeverity.WARNING,
                "pixel values were clipped into the frozen colorspace range",
                colorspace=record.identifier,
            )
        )

    return PixelObject(
        colorspace=record,
        values=tuple(float(v) for v in clipped.tolist()),
        source_dtype=str(source_dtype),
        diagnostics=tuple(diagnostics),
    )


def _supported_python_conversion(colorspace: str) -> bool:
    return _normalize_colorspace_name(colorspace) in _COLORSPACE_RECORDS


def _cbrt(value: float) -> float:
    if value == 0.0:
        return 0.0
    return math.copysign(abs(value) ** (1.0 / 3.0), value)


def _lab_f(value: float) -> float:
    delta = 6.0 / 29.0
    delta3 = delta * delta * delta
    if value > delta3:
        return _cbrt(value)
    return value / (3.0 * delta * delta) + 4.0 / 29.0


def _lab_f_inv(value: float) -> float:
    delta = 6.0 / 29.0
    if value > delta:
        return value * value * value
    return 3.0 * delta * delta * (value - 4.0 / 29.0)


def _srgb_to_linear_pixel(values: Tuple[float, float, float]) -> Tuple[float, float, float]:
    output = []
    for value in values:
        if value <= 0.04045:
            output.append(value / 12.92)
        else:
            output.append(((value + 0.055) / 1.055) ** 2.4)
    return tuple(output)


def _linear_to_srgb_pixel(values: Tuple[float, float, float]) -> Tuple[float, float, float]:
    output = []
    for value in values:
        if value <= 0.0031308:
            output.append(12.92 * value)
        else:
            output.append(1.055 * (value ** (1.0 / 2.4)) - 0.055)
    return tuple(output)


def _xyz_to_lab_pixel(xyz: Tuple[float, float, float]) -> Tuple[float, float, float]:
    fx = _lab_f(xyz[0] / _D65_XN)
    fy = _lab_f(xyz[1] / _D65_YN)
    fz = _lab_f(xyz[2] / _D65_ZN)
    return (
        116.0 * fy - 16.0,
        500.0 * (fx - fy),
        200.0 * (fy - fz),
    )


def _lab_to_xyz_pixel(lab: Tuple[float, float, float]) -> Tuple[float, float, float]:
    l_value, a_value, b_value = lab
    fy = (l_value + 16.0) / 116.0
    fx = a_value / 500.0 + fy
    fz = fy - b_value / 200.0
    return (
        _D65_XN * _lab_f_inv(fx),
        _D65_YN * _lab_f_inv(fy),
        _D65_ZN * _lab_f_inv(fz),
    )


def _luv_u_prime(x_value: float, y_value: float, z_value: float) -> float:
    denom = x_value + 15.0 * y_value + 3.0 * z_value
    if abs(denom) < 1.0e-12:
        return 0.0
    return (4.0 * x_value) / denom


def _luv_v_prime(x_value: float, y_value: float, z_value: float) -> float:
    denom = x_value + 15.0 * y_value + 3.0 * z_value
    if abs(denom) < 1.0e-12:
        return 0.0
    return (9.0 * y_value) / denom


def _xyz_to_luv_pixel(xyz: Tuple[float, float, float]) -> Tuple[float, float, float]:
    x_value, y_value, z_value = xyz
    yr = y_value / _D65_YN
    delta = 6.0 / 29.0
    if yr > delta * delta * delta:
        l_value = 116.0 * _cbrt(yr) - 16.0
    else:
        l_value = ((29.0 / 3.0) ** 3) * yr
    un = _luv_u_prime(_D65_XN, _D65_YN, _D65_ZN)
    vn = _luv_v_prime(_D65_XN, _D65_YN, _D65_ZN)
    up = _luv_u_prime(x_value, y_value, z_value)
    vp = _luv_v_prime(x_value, y_value, z_value)
    return (
        l_value,
        13.0 * l_value * (up - un),
        13.0 * l_value * (vp - vn),
    )


def _luv_to_xyz_pixel(luv: Tuple[float, float, float]) -> Tuple[float, float, float]:
    l_value, u_value, v_value = luv
    if abs(l_value) < 1.0e-12:
        return (0.0, 0.0, 0.0)
    un = _luv_u_prime(_D65_XN, _D65_YN, _D65_ZN)
    vn = _luv_v_prime(_D65_XN, _D65_YN, _D65_ZN)
    up = u_value / (13.0 * l_value) + un
    vp = v_value / (13.0 * l_value) + vn
    if abs(vp) < 1.0e-12:
        return (0.0, 0.0, 0.0)
    if l_value > 8.0:
        y_value = _D65_YN * (((l_value + 16.0) / 116.0) ** 3)
    else:
        y_value = _D65_YN * l_value / ((29.0 / 3.0) ** 3)
    x_value = y_value * (9.0 * up) / (4.0 * vp)
    z_value = y_value * (12.0 - 3.0 * up - 20.0 * vp) / (4.0 * vp)
    return (x_value, y_value, z_value)


def _lab_to_lch_pixel(lab: Tuple[float, float, float]) -> Tuple[float, float, float]:
    l_value, a_value, b_value = lab
    chroma = math.sqrt(a_value * a_value + b_value * b_value)
    hue = math.degrees(math.atan2(b_value, a_value))
    if hue < 0.0:
        hue += 360.0
    return (l_value, chroma, hue)


def _lch_to_lab_pixel(lch: Tuple[float, float, float]) -> Tuple[float, float, float]:
    l_value, chroma, hue = lch
    hue_rad = math.radians(hue)
    return (
        l_value,
        chroma * math.cos(hue_rad),
        chroma * math.sin(hue_rad),
    )


def _rgb_to_hsv_pixel(rgb: Tuple[float, float, float]) -> Tuple[float, float, float]:
    red, green, blue = rgb
    cmax = max(red, green, blue)
    cmin = min(red, green, blue)
    delta = cmax - cmin
    if abs(delta) < 1.0e-12:
        hue = 0.0
        saturation = 0.0
    else:
        saturation = delta / cmax if cmax > 0.0 else 0.0
        if cmax == red:
            hue = 60.0 * ((green - blue) / delta)
        elif cmax == green:
            hue = 60.0 * (((blue - red) / delta) + 2.0)
        else:
            hue = 60.0 * (((red - green) / delta) + 4.0)
        hue = math.fmod(hue, 360.0)
        if hue < 0.0:
            hue += 360.0
    return (hue, saturation, cmax)


def _hsv_to_rgb_pixel(hsv: Tuple[float, float, float]) -> Tuple[float, float, float]:
    hue, saturation, value = hsv
    chroma = value * saturation
    hp = (hue % 360.0) / 60.0
    x_value = chroma * (1.0 - abs((hp % 2.0) - 1.0))
    match = value - chroma
    if hp < 1.0:
        red1, green1, blue1 = chroma, x_value, 0.0
    elif hp < 2.0:
        red1, green1, blue1 = x_value, chroma, 0.0
    elif hp < 3.0:
        red1, green1, blue1 = 0.0, chroma, x_value
    elif hp < 4.0:
        red1, green1, blue1 = 0.0, x_value, chroma
    elif hp < 5.0:
        red1, green1, blue1 = x_value, 0.0, chroma
    else:
        red1, green1, blue1 = chroma, 0.0, x_value
    return (red1 + match, green1 + match, blue1 + match)


def _rgb_to_hsl_pixel(rgb: Tuple[float, float, float]) -> Tuple[float, float, float]:
    red, green, blue = rgb
    cmax = max(red, green, blue)
    cmin = min(red, green, blue)
    delta = cmax - cmin
    lightness = 0.5 * (cmax + cmin)
    if abs(delta) < 1.0e-12:
        return (0.0, 0.0, lightness)
    denom = 1.0 - abs(2.0 * lightness - 1.0)
    saturation = delta / denom if denom > 1.0e-12 else 0.0
    if cmax == red:
        hue = 60.0 * ((green - blue) / delta)
    elif cmax == green:
        hue = 60.0 * (((blue - red) / delta) + 2.0)
    else:
        hue = 60.0 * (((red - green) / delta) + 4.0)
    hue = math.fmod(hue, 360.0)
    if hue < 0.0:
        hue += 360.0
    return (hue, saturation, lightness)


def _hsl_to_rgb_pixel(hsl: Tuple[float, float, float]) -> Tuple[float, float, float]:
    hue, saturation, lightness = hsl
    if saturation == 0.0:
        return (lightness, lightness, lightness)
    chroma = (1.0 - abs(2.0 * lightness - 1.0)) * saturation
    hp = (hue % 360.0) / 60.0
    x_value = chroma * (1.0 - abs((hp % 2.0) - 1.0))
    match = lightness - chroma / 2.0
    if hp < 1.0:
        red1, green1, blue1 = chroma, x_value, 0.0
    elif hp < 2.0:
        red1, green1, blue1 = x_value, chroma, 0.0
    elif hp < 3.0:
        red1, green1, blue1 = 0.0, chroma, x_value
    elif hp < 4.0:
        red1, green1, blue1 = 0.0, x_value, chroma
    elif hp < 5.0:
        red1, green1, blue1 = x_value, 0.0, chroma
    else:
        red1, green1, blue1 = chroma, 0.0, x_value
    return (red1 + match, green1 + match, blue1 + match)


def _rgb_to_ycbcr601_pixel(rgb: Tuple[float, float, float]) -> Tuple[float, float, float]:
    red, green, blue = rgb
    return (
        0.299000 * red + 0.587000 * green + 0.114000 * blue,
        -0.168736 * red - 0.331264 * green + 0.500000 * blue,
        0.500000 * red - 0.418688 * green - 0.081312 * blue,
    )


def _ycbcr601_to_rgb_pixel(ycbcr: Tuple[float, float, float]) -> Tuple[float, float, float]:
    y_value, cb, cr = ycbcr
    return (
        y_value + 1.402000 * cr,
        y_value - 0.344136 * cb - 0.714136 * cr,
        y_value + 1.772000 * cb,
    )


def _rgb_to_ycbcr709_pixel(rgb: Tuple[float, float, float]) -> Tuple[float, float, float]:
    red, green, blue = rgb
    y_value = 0.2126 * red + 0.7152 * green + 0.0722 * blue
    return (
        y_value,
        (blue - y_value) / 1.8556,
        (red - y_value) / 1.5748,
    )


def _ycbcr709_to_rgb_pixel(ycbcr: Tuple[float, float, float]) -> Tuple[float, float, float]:
    y_value, cb, cr = ycbcr
    red = y_value + 1.5748 * cr
    blue = y_value + 1.8556 * cb
    green = (y_value - 0.2126 * red - 0.0722 * blue) / 0.7152
    return (red, green, blue)


def _rgb_to_ycbcr2020_pixel(rgb: Tuple[float, float, float]) -> Tuple[float, float, float]:
    red, green, blue = rgb
    y_value = 0.2627 * red + 0.6780 * green + 0.0593 * blue
    return (
        y_value,
        (blue - y_value) / 1.8814,
        (red - y_value) / 1.4746,
    )


def _ycbcr2020_to_rgb_pixel(ycbcr: Tuple[float, float, float]) -> Tuple[float, float, float]:
    y_value, cb, cr = ycbcr
    red = y_value + 1.4746 * cr
    blue = y_value + 1.8814 * cb
    green = (y_value - 0.2627 * red - 0.0593 * blue) / 0.6780
    return (red, green, blue)


def _rgb_to_cmy_pixel(rgb: Tuple[float, float, float]) -> Tuple[float, float, float]:
    return (1.0 - rgb[0], 1.0 - rgb[1], 1.0 - rgb[2])


def _cmy_to_rgb_pixel(cmy: Tuple[float, float, float]) -> Tuple[float, float, float]:
    return (1.0 - cmy[0], 1.0 - cmy[1], 1.0 - cmy[2])


def _cmy_to_cmyk_pixel(cmy: Tuple[float, float, float]) -> Tuple[float, float, float, float]:
    key = min(cmy)
    if key >= 1.0:
        return (0.0, 0.0, 0.0, 1.0)
    inv = 1.0 / (1.0 - key)
    return (
        (cmy[0] - key) * inv,
        (cmy[1] - key) * inv,
        (cmy[2] - key) * inv,
        key,
    )


def _cmyk_to_cmy_pixel(cmyk: Tuple[float, float, float, float]) -> Tuple[float, float, float]:
    key = cmyk[3]
    return (
        cmyk[0] * (1.0 - key) + key,
        cmyk[1] * (1.0 - key) + key,
        cmyk[2] * (1.0 - key) + key,
    )


def _rgb_to_oklab_pixel(rgb: Tuple[float, float, float]) -> Tuple[float, float, float]:
    l_value = 0.4122214708 * rgb[0] + 0.5363325363 * rgb[1] + 0.0514459929 * rgb[2]
    m_value = 0.2119034982 * rgb[0] + 0.6806995451 * rgb[1] + 0.1073969566 * rgb[2]
    s_value = 0.0883024619 * rgb[0] + 0.2817188376 * rgb[1] + 0.6299787005 * rgb[2]
    l_root = _cbrt(l_value)
    m_root = _cbrt(m_value)
    s_root = _cbrt(s_value)
    return (
        0.2104542553 * l_root + 0.7936177850 * m_root - 0.0040720468 * s_root,
        1.9779984951 * l_root - 2.4285922050 * m_root + 0.4505937099 * s_root,
        0.0259040371 * l_root + 0.7827717662 * m_root - 0.8086757660 * s_root,
    )


def _oklab_to_rgb_pixel(oklab: Tuple[float, float, float]) -> Tuple[float, float, float]:
    l_root = oklab[0] + 0.3963377774 * oklab[1] + 0.2158037573 * oklab[2]
    m_root = oklab[0] - 0.1055613458 * oklab[1] - 0.0638541728 * oklab[2]
    s_root = oklab[0] - 0.0894841775 * oklab[1] - 1.2914855480 * oklab[2]
    l_value = l_root * l_root * l_root
    m_value = m_root * m_root * m_root
    s_value = s_root * s_root * s_root
    return (
        4.0767416621 * l_value - 3.3077115913 * m_value + 0.2309699292 * s_value,
        -1.2684380046 * l_value + 2.6097574011 * m_value - 0.3413193965 * s_value,
        -0.0041960863 * l_value - 0.7034186147 * m_value + 1.7076147010 * s_value,
    )


def _oklab_to_oklch_pixel(oklab: Tuple[float, float, float]) -> Tuple[float, float, float]:
    lightness, a_value, b_value = oklab
    chroma = math.sqrt(a_value * a_value + b_value * b_value)
    hue = math.degrees(math.atan2(b_value, a_value))
    if hue < 0.0:
        hue += 360.0
    return (lightness, chroma, hue)


def _oklch_to_oklab_pixel(oklch: Tuple[float, float, float]) -> Tuple[float, float, float]:
    lightness, chroma, hue = oklch
    hue_rad = math.radians(hue)
    return (
        lightness,
        chroma * math.cos(hue_rad),
        chroma * math.sin(hue_rad),
    )


def _pixel_to_linear_rgb(record: ColorSpaceRecord, values: np.ndarray) -> Tuple[float, float, float]:
    key = record.identifier
    if key == "gray":
        return (float(values[0]), float(values[0]), float(values[0]))
    if key == "rgb":
        return (float(values[0]), float(values[1]), float(values[2]))
    if key == "srgb":
        return _srgb_to_linear_pixel((float(values[0]), float(values[1]), float(values[2])))
    if key == "bgr":
        return (float(values[2]), float(values[1]), float(values[0]))
    if key == "rgba":
        return (float(values[0]), float(values[1]), float(values[2]))
    if key == "bgra":
        return (float(values[2]), float(values[1]), float(values[0]))
    if key == "hsv":
        return _hsv_to_rgb_pixel((float(values[0]), float(values[1]), float(values[2])))
    if key == "hsl":
        return _hsl_to_rgb_pixel((float(values[0]), float(values[1]), float(values[2])))
    if key == "xyz":
        xyz = (float(values[0]), float(values[1]), float(values[2]))
        return _mat3_mul(_XYZ_TO_SRGB, _adapt_xyz_to_working_illuminant(record, xyz))
    if key == "lab":
        xyz = _lab_to_xyz_pixel((float(values[0]), float(values[1]), float(values[2])))
        return _mat3_mul(_XYZ_TO_SRGB, _adapt_xyz_to_working_illuminant(record, xyz))
    if key == "luv":
        xyz = _luv_to_xyz_pixel((float(values[0]), float(values[1]), float(values[2])))
        return _mat3_mul(_XYZ_TO_SRGB, _adapt_xyz_to_working_illuminant(record, xyz))
    if key == "ycbcr601":
        return _ycbcr601_to_rgb_pixel((float(values[0]), float(values[1]), float(values[2])))
    if key == "ycbcr709":
        return _ycbcr709_to_rgb_pixel((float(values[0]), float(values[1]), float(values[2])))
    if key == "ycbcr2020":
        return _ycbcr2020_to_rgb_pixel((float(values[0]), float(values[1]), float(values[2])))
    if key == "yuv":
        return _ycbcr601_to_rgb_pixel((float(values[0]), float(values[1]), float(values[2])))
    if key == "cmy":
        return _cmy_to_rgb_pixel((float(values[0]), float(values[1]), float(values[2])))
    if key == "cmyk":
        cmy = _cmyk_to_cmy_pixel((float(values[0]), float(values[1]), float(values[2]), float(values[3])))
        return _cmy_to_rgb_pixel(cmy)
    if key == "lch":
        lab = _lch_to_lab_pixel((float(values[0]), float(values[1]), float(values[2])))
        xyz = _lab_to_xyz_pixel(lab)
        return _mat3_mul(_XYZ_TO_SRGB, _adapt_xyz_to_working_illuminant(record, xyz))
    if key == "oklab":
        return _oklab_to_rgb_pixel((float(values[0]), float(values[1]), float(values[2])))
    if key == "oklch":
        oklab = _oklch_to_oklab_pixel((float(values[0]), float(values[1]), float(values[2])))
        return _oklab_to_rgb_pixel(oklab)
    if key == "rec2020":
        xyz = _mat3_mul(_REC2020_TO_XYZ, (float(values[0]), float(values[1]), float(values[2])))
        return _mat3_mul(_XYZ_TO_SRGB, _adapt_xyz_to_working_illuminant(record, xyz))
    if key == "displayp3":
        xyz = _mat3_mul(_P3_TO_XYZ, (float(values[0]), float(values[1]), float(values[2])))
        return _mat3_mul(_XYZ_TO_SRGB, _adapt_xyz_to_working_illuminant(record, xyz))
    if key == "adobergb":
        xyz = _mat3_mul(_ADOBE_TO_XYZ, (float(values[0]), float(values[1]), float(values[2])))
        return _mat3_mul(_XYZ_TO_SRGB, _adapt_xyz_to_working_illuminant(record, xyz))
    if key == "prophoto":
        xyz = _mat3_mul(_PROPHOTO_TO_XYZ, (float(values[0]), float(values[1]), float(values[2])))
        return _mat3_mul(_XYZ_TO_SRGB, _adapt_xyz_to_working_illuminant(record, xyz))
    raise ValueError(f"unsupported frozen colorspace conversion source: {key}")


def _linear_rgb_to_pixel(dst_record: ColorSpaceRecord, rgb: Tuple[float, float, float]) -> np.ndarray:
    key = dst_record.identifier
    if key == "gray":
        return np.asarray((0.2126 * rgb[0] + 0.7152 * rgb[1] + 0.0722 * rgb[2],), dtype=np.float64)
    if key == "rgb":
        return np.asarray(rgb, dtype=np.float64)
    if key == "srgb":
        return np.asarray(_linear_to_srgb_pixel(rgb), dtype=np.float64)
    if key == "bgr":
        return np.asarray((rgb[2], rgb[1], rgb[0]), dtype=np.float64)
    if key == "rgba":
        return np.asarray((rgb[0], rgb[1], rgb[2], 1.0), dtype=np.float64)
    if key == "bgra":
        return np.asarray((rgb[2], rgb[1], rgb[0], 1.0), dtype=np.float64)
    if key == "hsv":
        return np.asarray(_rgb_to_hsv_pixel(rgb), dtype=np.float64)
    if key == "hsl":
        return np.asarray(_rgb_to_hsl_pixel(rgb), dtype=np.float64)
    if key == "xyz":
        xyz = _adapt_xyz_from_working_illuminant(dst_record, _mat3_mul(_SRGB_TO_XYZ, rgb))
        return np.asarray(xyz, dtype=np.float64)
    if key == "lab":
        xyz = _adapt_xyz_from_working_illuminant(dst_record, _mat3_mul(_SRGB_TO_XYZ, rgb))
        return np.asarray(_xyz_to_lab_pixel(xyz), dtype=np.float64)
    if key == "luv":
        xyz = _adapt_xyz_from_working_illuminant(dst_record, _mat3_mul(_SRGB_TO_XYZ, rgb))
        return np.asarray(_xyz_to_luv_pixel(xyz), dtype=np.float64)
    if key == "ycbcr601":
        return np.asarray(_rgb_to_ycbcr601_pixel(rgb), dtype=np.float64)
    if key == "ycbcr709":
        return np.asarray(_rgb_to_ycbcr709_pixel(rgb), dtype=np.float64)
    if key == "ycbcr2020":
        return np.asarray(_rgb_to_ycbcr2020_pixel(rgb), dtype=np.float64)
    if key == "yuv":
        return np.asarray(_rgb_to_ycbcr601_pixel(rgb), dtype=np.float64)
    if key == "cmy":
        return np.asarray(_rgb_to_cmy_pixel(rgb), dtype=np.float64)
    if key == "cmyk":
        cmy = _rgb_to_cmy_pixel(rgb)
        return np.asarray(_cmy_to_cmyk_pixel(cmy), dtype=np.float64)
    if key == "lch":
        xyz = _adapt_xyz_from_working_illuminant(dst_record, _mat3_mul(_SRGB_TO_XYZ, rgb))
        lab = _xyz_to_lab_pixel(xyz)
        return np.asarray(_lab_to_lch_pixel(lab), dtype=np.float64)
    if key == "oklab":
        return np.asarray(_rgb_to_oklab_pixel(rgb), dtype=np.float64)
    if key == "oklch":
        oklab = _rgb_to_oklab_pixel(rgb)
        return np.asarray(_oklab_to_oklch_pixel(oklab), dtype=np.float64)
    if key == "rec2020":
        xyz = _adapt_xyz_from_working_illuminant(dst_record, _mat3_mul(_SRGB_TO_XYZ, rgb))
        return np.asarray(_mat3_mul(_XYZ_TO_REC2020, xyz), dtype=np.float64)
    if key == "displayp3":
        xyz = _adapt_xyz_from_working_illuminant(dst_record, _mat3_mul(_SRGB_TO_XYZ, rgb))
        return np.asarray(_mat3_mul(_XYZ_TO_P3, xyz), dtype=np.float64)
    if key == "adobergb":
        xyz = _adapt_xyz_from_working_illuminant(dst_record, _mat3_mul(_SRGB_TO_XYZ, rgb))
        return np.asarray(_mat3_mul(_XYZ_TO_ADOBE, xyz), dtype=np.float64)
    if key == "prophoto":
        xyz = _adapt_xyz_from_working_illuminant(dst_record, _mat3_mul(_SRGB_TO_XYZ, rgb))
        return np.asarray(_mat3_mul(_XYZ_TO_PROPHOTO, xyz), dtype=np.float64)
    raise ValueError(f"unsupported frozen colorspace conversion destination: {key}")


def convert_pixel_object(
    pixel: PixelObject,
    destination_colorspace: str,
) -> Tuple[PixelObject, ColorConversionTrace]:
    dst_record = describe_color_space(destination_colorspace)
    src_key = pixel.colorspace.identifier
    dst_key = dst_record.identifier

    if not _supported_python_conversion(src_key) or not _supported_python_conversion(dst_key):
        raise ValueError(f"frozen python conversion path does not support {src_key} -> {dst_key}")

    native_result = _native_convert_pixel_object(pixel, dst_record)
    if native_result is not None:
        return native_result

    start_time = time.perf_counter()
    src_values = np.asarray(pixel.values, dtype=np.float64)
    if src_key == dst_key:
        converted = src_values.copy()
        path = (src_key,)
    else:
        rgb = _pixel_to_linear_rgb(pixel.colorspace, src_values)
        converted = _linear_rgb_to_pixel(dst_record, rgb)
        if dst_record.has_alpha and pixel.colorspace.has_alpha:
            converted[-1] = src_values[pixel.colorspace.channels - 1]
        path = (src_key, dst_key) if src_key == "rgb" or dst_key == "rgb" else (src_key, "rgb", dst_key)

    result = make_pixel_object(np.asarray(converted, dtype=np.float64), dst_key, source_dtype=pixel.source_dtype)
    result = _preserve_identity_pixel_diagnostics(pixel, result)
    gamut_clipped = any(diag.code == "HALA_IMAGE_PIXEL_CLIPPED" for diag in result.diagnostics)
    total_elapsed_us = (time.perf_counter() - start_time) * 1_000_000.0
    final_step_max_error = _max_abs_diff(np.asarray(converted, dtype=np.float64), np.asarray(result.values, dtype=np.float64))
    steps = _trace_steps_from_path(path, final_step_max_error, total_elapsed_us)
    trace = ColorConversionTrace(
        source_colorspace=src_key,
        destination_colorspace=dst_key,
        path=path,
        pixels_processed=1,
        gamut_clipped=gamut_clipped,
        diagnostics=_conversion_trace_diagnostics(
            pixel.colorspace,
            dst_record,
            path=path,
            backend="python",
            step_count=len(steps),
            final_step_max_error=final_step_max_error,
            total_elapsed_us=total_elapsed_us,
            message="pixel conversion trace recorded through the frozen image workflow",
        ),
        steps=steps,
        total_elapsed_us=total_elapsed_us,
        final_step_max_error=final_step_max_error,
        backend="python",
    )
    return result, trace


def _precision_note(max_rt_err: float, mean_rt_err: float) -> str:
    if max_rt_err < 1e-12:
        return "formal_external_contract;functional_complete;numeric_stable;performance_path=scalar;stage=foundation_frozen"
    if max_rt_err <= 5e-3 and mean_rt_err <= 5e-4:
        return "formal_external_contract;bounded_loss;numeric_stable;performance_path=scalar;stage=foundation_frozen"
    if max_rt_err <= 5e-2 and mean_rt_err <= 5e-3:
        return "internal_validation_only;numeric_watch;performance_path=scalar;stage=foundation_frozen"
    return "internal_validation_only;numeric_risk;performance_path=scalar;stage=foundation_frozen"


def compute_precision_card(
    source_colorspace: str,
    destination_colorspace: str,
    sample_count: int = 64,
) -> PrecisionCard:
    src_record = describe_color_space(source_colorspace)
    dst_record = describe_color_space(destination_colorspace)
    actual_samples = max(3, int(sample_count))

    if not _supported_python_conversion(src_record.identifier) or not _supported_python_conversion(dst_record.identifier):
        raise ValueError(
            f"frozen python precision card does not support {src_record.identifier} -> {dst_record.identifier}"
        )

    native_card = _native_compute_precision_card(src_record, dst_record, actual_samples)
    if native_card is not None:
        return native_card

    max_roundtrip_error = 0.0
    max_channel_error = 0.0
    total_roundtrip_error = 0.0

    src_min = np.asarray(src_record.channel_min, dtype=np.float64)
    src_max = np.asarray(src_record.channel_max, dtype=np.float64)

    for sample_index in range(actual_samples):
        if sample_index == 0:
            values = src_min
        elif sample_index == 1:
            values = src_max
        elif sample_index == 2:
            values = 0.5 * (src_min + src_max)
        else:
            seed = (sample_index * 2654435761) & 0xFFFFFFFF
            values = []
            for channel in range(src_record.channels):
                seed = (seed ^ ((channel + 1) * 2246822519)) & 0xFFFFFFFF
                t = float(seed & 0x00FFFFFF) / float(0x00FFFFFF)
                values.append(src_min[channel] + (src_max[channel] - src_min[channel]) * t)
            values = np.asarray(values, dtype=np.float64)

        pixel = make_pixel_object(values, src_record.identifier)
        forward, _ = convert_pixel_object(pixel, dst_record.identifier)
        backward, _ = convert_pixel_object(forward, src_record.identifier)

        src_vec = np.asarray(pixel.values, dtype=np.float64)
        back_vec = np.asarray(backward.values, dtype=np.float64)
        err = np.abs(src_vec - back_vec)
        sample_max_error = float(np.max(err))
        max_roundtrip_error = max(max_roundtrip_error, sample_max_error)
        max_channel_error = max(max_channel_error, sample_max_error)
        total_roundtrip_error += sample_max_error

    mean_roundtrip_error = total_roundtrip_error / float(actual_samples)
    note = _precision_note(max_roundtrip_error, mean_roundtrip_error)
    note_fields = _precision_note_fields(note)
    severity = DiagnosticSeverity.INFO if "formal_external_contract" in note else DiagnosticSeverity.WARNING

    return PrecisionCard(
        source_colorspace=src_record.identifier,
        destination_colorspace=dst_record.identifier,
        max_roundtrip_error=max_roundtrip_error,
        mean_roundtrip_error=mean_roundtrip_error,
        max_channel_error=max_channel_error,
        sample_count=actual_samples,
        is_lossless=max_roundtrip_error < 1e-12,
        note=note,
        diagnostics=(
            _diagnostic(
                "HALA_IMAGE_PRECISION_CARD_READY",
                severity,
                "precision card computed through the frozen pixel/colorspace workflow",
                source=src_record.identifier,
                destination=dst_record.identifier,
                samples=actual_samples,
                backend="python",
                contract_level=note_fields["contract_level"],
                interpretation_status=note_fields["interpretation_status"],
                performance_path=note_fields["performance_path"],
                stage=note_fields["stage"],
            ),
        ),
        contract_level=note_fields["contract_level"],
        interpretation_status=note_fields["interpretation_status"],
        performance_path=note_fields["performance_path"],
        stage=note_fields["stage"],
    )


def convert_image_colorspace(
    image: np.ndarray,
    source_colorspace: str,
    destination_colorspace: str,
    *,
    return_trace: bool = False,
) -> Union[np.ndarray, Tuple[np.ndarray, ColorConversionTrace]]:
    src_record = describe_color_space(source_colorspace)
    dst_record = describe_color_space(destination_colorspace)

    if not _supported_python_conversion(src_record.identifier) or not _supported_python_conversion(dst_record.identifier):
        raise ValueError(
            f"formal image conversion does not support {src_record.identifier} -> {dst_record.identifier}"
        )

    prepared = _coerce_image_to_formal_array(image, src_record)
    native_result = _native_convert_image_colorspace(prepared, src_record, dst_record)
    if native_result is not None:
        converted, trace = native_result
        return (converted, trace) if return_trace else converted

    height = int(prepared.shape[0])
    width = int(prepared.shape[1])
    path = _conversion_path(src_record.identifier, dst_record.identifier)
    total_elapsed_us = 0.0
    final_step_max_error = 0.0
    gamut_clipped = False

    start_time = time.perf_counter()
    if src_record.identifier == dst_record.identifier:
        converted = np.array(prepared, copy=True, dtype=np.float64)
    else:
        src_pixels = _image_pixels_view(prepared, src_record.channels)
        src_min = np.asarray(src_record.channel_min, dtype=np.float64)
        src_max = np.asarray(src_record.channel_max, dtype=np.float64)
        dst_min = np.asarray(dst_record.channel_min, dtype=np.float64)
        dst_max = np.asarray(dst_record.channel_max, dtype=np.float64)
        clipped_src = np.clip(src_pixels, src_min, src_max)
        converted_pixels = np.empty((clipped_src.shape[0], dst_record.channels), dtype=np.float64)

        for index, pixel_values in enumerate(clipped_src):
            rgb = _pixel_to_linear_rgb(src_record, pixel_values)
            raw = _linear_rgb_to_pixel(dst_record, rgb)
            if dst_record.has_alpha and src_record.has_alpha:
                raw = np.asarray(raw, dtype=np.float64)
                raw[-1] = pixel_values[src_record.channels - 1]
            clipped = np.clip(raw, dst_min, dst_max)
            clip_error = float(np.max(np.abs(raw - clipped))) if clipped.size else 0.0
            if clip_error > final_step_max_error:
                final_step_max_error = clip_error
            if clip_error > 0.0:
                gamut_clipped = True
            converted_pixels[index] = clipped

        converted = _image_from_pixels(converted_pixels, height, width, dst_record.channels)

    total_elapsed_us = (time.perf_counter() - start_time) * 1_000_000.0
    steps = _trace_steps_from_path(path, final_step_max_error, total_elapsed_us)
    trace = ColorConversionTrace(
        source_colorspace=src_record.identifier,
        destination_colorspace=dst_record.identifier,
        path=path,
        pixels_processed=height * width,
        gamut_clipped=gamut_clipped,
        diagnostics=_conversion_trace_diagnostics(
            src_record,
            dst_record,
            path=path,
            backend="python",
            step_count=len(steps),
            final_step_max_error=final_step_max_error,
            total_elapsed_us=total_elapsed_us,
            message="image conversion trace recorded through the formal image colorspace workflow",
        ),
        steps=steps,
        total_elapsed_us=total_elapsed_us,
        final_step_max_error=final_step_max_error,
        backend="python",
    )
    return (converted, trace) if return_trace else converted


def image_to_gray(
    image: np.ndarray,
    source_colorspace: str = "srgb",
    *,
    return_trace: bool = False,
) -> Union[np.ndarray, Tuple[np.ndarray, ColorConversionTrace]]:
    return convert_image_colorspace(
        image,
        source_colorspace,
        "gray",
        return_trace=return_trace,
    )


def split_image_channels(image: np.ndarray) -> Tuple[np.ndarray, ...]:
    array = np.asarray(image)
    if array.ndim == 2:
        return (np.array(array, copy=True),)
    if array.ndim != 3:
        raise ValueError("split_image_channels expects a 2D grayscale image or a 3D channel-last image")

    native_result = _native_split_image_channels(array)
    if native_result is not None:
        return native_result

    return tuple(np.array(array[..., index], copy=True) for index in range(array.shape[2]))


def merge_image_channels(channels: Sequence[np.ndarray]) -> np.ndarray:
    if not channels:
        raise ValueError("merge_image_channels requires at least one channel")

    prepared = [np.asarray(channel) for channel in channels]
    for index, channel in enumerate(prepared):
        if channel.ndim != 2:
            raise ValueError(f"channel {index} is not a 2D array")
    height, width = prepared[0].shape
    for index, channel in enumerate(prepared[1:], start=1):
        if channel.shape != (height, width):
            raise ValueError(
                f"channel {index} shape {channel.shape} does not match the reference shape {(height, width)}"
            )

    if len(prepared) == 1:
        return np.array(prepared[0], copy=True)

    native_result = _native_merge_image_channels(prepared)
    if native_result is not None:
        return native_result

    return np.stack(prepared, axis=-1)


def _delta_e_method_code(method: str) -> int:
    key = _normalize_colorspace_name(method)
    if key in {"cie76", "de76", "76"}:
        return _HALA_DELTA_E_CIE76
    if key in {"cie94", "de94", "94"}:
        return _HALA_DELTA_E_CIE94
    if key in {"ciede2000", "de2000", "deltae2000", "2000"}:
        return _HALA_DELTA_E_CIEDE2000
    raise ValueError(f"unsupported delta E method: {method}")


def _delta_e_cie94_triplet(left: np.ndarray, right: np.ndarray) -> float:
    l1, a1, b1 = float(left[0]), float(left[1]), float(left[2])
    l2, a2, b2 = float(right[0]), float(right[1]), float(right[2])
    delta_l = l1 - l2
    delta_a = a1 - a2
    delta_b = b1 - b2
    c1 = math.sqrt(a1 * a1 + b1 * b1)
    c2 = math.sqrt(a2 * a2 + b2 * b2)
    delta_c = c1 - c2
    delta_h_sq = max(0.0, delta_a * delta_a + delta_b * delta_b - delta_c * delta_c)
    delta_h = math.sqrt(delta_h_sq)
    scale_l = 1.0
    scale_c = 1.0 + 0.045 * c1
    scale_h = 1.0 + 0.015 * c1
    term_l = delta_l / scale_l
    term_c = delta_c / scale_c
    term_h = delta_h / scale_h
    return math.sqrt(term_l * term_l + term_c * term_c + term_h * term_h)


def _delta_e_ciede2000_triplet(left: np.ndarray, right: np.ndarray) -> float:
    l1, a1, b1 = float(left[0]), float(left[1]), float(left[2])
    l2, a2, b2 = float(right[0]), float(right[1]), float(right[2])

    c1_ab = math.sqrt(a1 * a1 + b1 * b1)
    c2_ab = math.sqrt(a2 * a2 + b2 * b2)
    c_bar_ab = 0.5 * (c1_ab + c2_ab)
    c_bar_ab_7 = c_bar_ab ** 7.0
    twenty_five_7 = 25.0 ** 7.0
    g = 0.5 * (1.0 - math.sqrt(c_bar_ab_7 / (c_bar_ab_7 + twenty_five_7)))

    a1_prime = a1 * (1.0 + g)
    a2_prime = a2 * (1.0 + g)
    c1_prime = math.sqrt(a1_prime * a1_prime + b1 * b1)
    c2_prime = math.sqrt(a2_prime * a2_prime + b2 * b2)

    h1_prime = math.degrees(math.atan2(b1, a1_prime))
    if h1_prime < 0.0:
        h1_prime += 360.0
    h2_prime = math.degrees(math.atan2(b2, a2_prime))
    if h2_prime < 0.0:
        h2_prime += 360.0

    delta_l_prime = l2 - l1
    delta_c_prime = c2_prime - c1_prime

    if c1_prime * c2_prime == 0.0:
        delta_h_prime_angle = 0.0
    elif abs(h2_prime - h1_prime) <= 180.0:
        delta_h_prime_angle = h2_prime - h1_prime
    elif h2_prime - h1_prime > 180.0:
        delta_h_prime_angle = h2_prime - h1_prime - 360.0
    else:
        delta_h_prime_angle = h2_prime - h1_prime + 360.0

    delta_h_prime = 2.0 * math.sqrt(c1_prime * c2_prime) * math.sin(math.radians(delta_h_prime_angle / 2.0))
    l_bar_prime = 0.5 * (l1 + l2)
    c_bar_prime = 0.5 * (c1_prime + c2_prime)

    if c1_prime * c2_prime == 0.0:
        h_bar_prime = h1_prime + h2_prime
    elif abs(h1_prime - h2_prime) <= 180.0:
        h_bar_prime = 0.5 * (h1_prime + h2_prime)
    elif h1_prime + h2_prime < 360.0:
        h_bar_prime = 0.5 * (h1_prime + h2_prime + 360.0)
    else:
        h_bar_prime = 0.5 * (h1_prime + h2_prime - 360.0)

    t_value = (
        1.0
        - 0.17 * math.cos(math.radians(h_bar_prime - 30.0))
        + 0.24 * math.cos(math.radians(2.0 * h_bar_prime))
        + 0.32 * math.cos(math.radians(3.0 * h_bar_prime + 6.0))
        - 0.20 * math.cos(math.radians(4.0 * h_bar_prime - 63.0))
    )
    l_bar_minus_50_sq = (l_bar_prime - 50.0) ** 2.0
    scale_l = 1.0 + 0.015 * l_bar_minus_50_sq / math.sqrt(20.0 + l_bar_minus_50_sq)
    scale_c = 1.0 + 0.045 * c_bar_prime
    scale_h = 1.0 + 0.015 * c_bar_prime * t_value
    delta_theta = 30.0 * math.exp(-((h_bar_prime - 275.0) / 25.0) ** 2.0)
    c_bar_prime_7 = c_bar_prime ** 7.0
    rotation_c = 2.0 * math.sqrt(c_bar_prime_7 / (c_bar_prime_7 + twenty_five_7))
    rotation_t = -math.sin(math.radians(2.0 * delta_theta)) * rotation_c

    term_l = delta_l_prime / scale_l
    term_c = delta_c_prime / scale_c
    term_h = delta_h_prime / scale_h
    return math.sqrt(
        term_l * term_l
        + term_c * term_c
        + term_h * term_h
        + rotation_t * term_c * term_h
    )


def delta_e_map(
    image_a: np.ndarray,
    image_b: np.ndarray,
    *,
    colorspace: str = "lab",
    method: str = "ciede2000",
) -> np.ndarray:
    method_code = _delta_e_method_code(method)
    source_record = describe_color_space(colorspace)

    prepared_a = _coerce_image_to_formal_array(image_a, source_record)
    prepared_b = _coerce_image_to_formal_array(image_b, source_record)
    if prepared_a.shape != prepared_b.shape:
        raise ValueError(f"image_a shape {prepared_a.shape} does not match image_b shape {prepared_b.shape}")

    if source_record.identifier != "lab":
        lab_a = convert_image_colorspace(prepared_a, source_record.identifier, "lab")
        lab_b = convert_image_colorspace(prepared_b, source_record.identifier, "lab")
    else:
        lab_a = prepared_a
        lab_b = prepared_b

    lab_a = _coerce_image_to_formal_array(lab_a, describe_color_space("lab"))
    lab_b = _coerce_image_to_formal_array(lab_b, describe_color_space("lab"))
    if lab_a.ndim != 3 or lab_a.shape[2] < 3:
        raise ValueError("delta_e_map expects Lab-like images with three channels")

    native_result = _native_delta_e_map(lab_a[..., :3], lab_b[..., :3], method_code)
    if native_result is not None:
        return native_result

    if method_code == _HALA_DELTA_E_CIE76:
        return np.sqrt(np.sum((lab_a[..., :3] - lab_b[..., :3]) ** 2.0, axis=-1))

    flat_a = lab_a[..., :3].reshape(-1, 3)
    flat_b = lab_b[..., :3].reshape(-1, 3)
    distances = np.empty(flat_a.shape[0], dtype=np.float64)
    for index, (left, right) in enumerate(zip(flat_a, flat_b)):
        if method_code == _HALA_DELTA_E_CIE94:
            distances[index] = _delta_e_cie94_triplet(left, right)
        else:
            distances[index] = _delta_e_ciede2000_triplet(left, right)
    return distances.reshape(lab_a.shape[0], lab_a.shape[1])
