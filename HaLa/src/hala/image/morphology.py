"""
HaLa 图像处理 - 形态学操作

提供腐蚀、膨胀、开运算、闭运算、骨架化等形态学操作。
所有实现仅依赖 numpy，从零实现灰度/二值形态学运算。
"""

import numpy as np
from typing import Union, Tuple, Optional


# ============ 结构元素 ============

def disk(radius: int) -> np.ndarray:
    """
    创建圆盘形结构元素

    参数
    ----
    radius : int
        半径

    返回
    ----
    selem : ndarray
        结构元素 (uint8)
    """
    y, x = np.ogrid[-radius:radius + 1, -radius:radius + 1]
    return (x ** 2 + y ** 2 <= radius ** 2).astype(np.uint8)


def square(width: int) -> np.ndarray:
    """
    创建正方形结构元素

    参数
    ----
    width : int
        边长

    返回
    ----
    selem : ndarray
        结构元素 (uint8)
    """
    return np.ones((width, width), dtype=np.uint8)


def rectangle(height: int, width: int) -> np.ndarray:
    """
    创建矩形结构元素

    参数
    ----
    height : int
        高度
    width : int
        宽度

    返回
    ----
    selem : ndarray
        结构元素 (uint8)
    """
    return np.ones((height, width), dtype=np.uint8)


def diamond(radius: int) -> np.ndarray:
    """
    创建菱形结构元素

    参数
    ----
    radius : int
        半径

    返回
    ----
    selem : ndarray
        结构元素 (uint8)
    """
    L = 2 * radius + 1
    y, x = np.ogrid[:L, :L]
    return (np.abs(x - radius) + np.abs(y - radius) <= radius).astype(np.uint8)


def cross(size: int) -> np.ndarray:
    """
    创建十字形结构元素

    参数
    ----
    size : int
        十字臂长（总尺寸为 2*size+1）

    返回
    ----
    selem : ndarray
        结构元素 (uint8)
    """
    L = 2 * size + 1
    selem = np.zeros((L, L), dtype=np.uint8)
    selem[size, :] = 1
    selem[:, size] = 1
    return selem


# ============ 基本形态学操作 ============

def _pad_for_selem(image, selem):
    """根据结构元素大小填充图像"""
    ph = selem.shape[0] // 2
    pw = selem.shape[1] // 2
    if image.dtype == np.bool_ or (image.max() <= 1 and image.min() >= 0 and np.unique(image).size <= 2):
        # 二值图像：腐蚀用 0 填充，膨胀用 0 填充
        return np.pad(image, ((ph, ph), (pw, pw)), mode='constant', constant_values=0), ph, pw
    else:
        return np.pad(image, ((ph, ph), (pw, pw)), mode='constant', constant_values=0), ph, pw


def erosion(image: np.ndarray, selem: np.ndarray = None, iterations: int = 1) -> np.ndarray:
    """
    腐蚀操作（支持灰度和二值图像）

    对于二值图像：输出像素为 1 当且仅当结构元素覆盖区域内所有像素为 1。
    对于灰度图像：输出像素为结构元素覆盖区域内的最小值。

    参数
    ----
    image : ndarray
        输入图像（二值或灰度）
    selem : ndarray, optional
        结构元素（默认为 3x3 正方形）
    iterations : int
        迭代次数

    返回
    ----
    eroded : ndarray
        腐蚀后的图像

    示例
    ----
    >>> eroded = erosion(binary_img, disk(3))
    """
    if selem is None:
        selem = square(3)

    result = image.copy()
    selem_bool = selem.astype(bool)

    for _ in range(iterations):
        h, w = result.shape[:2]
        sh, sw = selem.shape
        ph, pw = sh // 2, sw // 2

        is_binary = result.dtype == np.bool_ or set(np.unique(result)).issubset({0, 1, True, False})

        if is_binary:
            padded = np.pad(result.astype(np.uint8), ((ph, ph), (pw, pw)),
                            mode='constant', constant_values=0)
            # 滑动窗口
            shape = (h, w, sh, sw)
            strides = padded.strides * 2
            windows = np.lib.stride_tricks.as_strided(padded, shape=shape, strides=strides)
            # 腐蚀：结构元素覆盖区域全为 1
            out = np.all(windows | ~selem_bool[np.newaxis, np.newaxis, :, :], axis=(2, 3))
            result = out.astype(image.dtype)
        else:
            padded = np.pad(result.astype(np.float64), ((ph, ph), (pw, pw)),
                            mode='constant', constant_values=np.inf)
            shape = (h, w, sh, sw)
            strides = padded.strides * 2
            windows = np.lib.stride_tricks.as_strided(padded, shape=shape, strides=strides)
            # 灰度腐蚀：取结构元素覆盖区域的最小值
            masked = np.where(selem_bool[np.newaxis, np.newaxis, :, :],
                              windows, np.inf)
            out = np.min(masked.reshape(h, w, -1), axis=2)
            result = out.astype(image.dtype)

    return result


def dilation(image: np.ndarray, selem: np.ndarray = None, iterations: int = 1) -> np.ndarray:
    """
    膨胀操作（支持灰度和二值图像）

    对于二值图像：输出像素为 1 当结构元素覆盖区域内存在任何像素为 1。
    对于灰度图像：输出像素为结构元素覆盖区域内的最大值。

    参数
    ----
    image : ndarray
        输入图像
    selem : ndarray, optional
        结构元素
    iterations : int
        迭代次数

    返回
    ----
    dilated : ndarray
        膨胀后的图像

    示例
    ----
    >>> dilated = dilation(binary_img, disk(3))
    """
    if selem is None:
        selem = square(3)

    result = image.copy()
    selem_bool = selem.astype(bool)

    for _ in range(iterations):
        h, w = result.shape[:2]
        sh, sw = selem.shape
        ph, pw = sh // 2, sw // 2

        is_binary = result.dtype == np.bool_ or set(np.unique(result)).issubset({0, 1, True, False})

        if is_binary:
            padded = np.pad(result.astype(np.uint8), ((ph, ph), (pw, pw)),
                            mode='constant', constant_values=0)
            shape = (h, w, sh, sw)
            strides = padded.strides * 2
            windows = np.lib.stride_tricks.as_strided(padded, shape=shape, strides=strides)
            # 膨胀：结构元素覆盖区域存在 1
            out = np.any(windows & selem_bool[np.newaxis, np.newaxis, :, :], axis=(2, 3))
            result = out.astype(image.dtype)
        else:
            padded = np.pad(result.astype(np.float64), ((ph, ph), (pw, pw)),
                            mode='constant', constant_values=-np.inf)
            shape = (h, w, sh, sw)
            strides = padded.strides * 2
            windows = np.lib.stride_tricks.as_strided(padded, shape=shape, strides=strides)
            # 灰度膨胀：取结构元素覆盖区域的最大值
            masked = np.where(selem_bool[np.newaxis, np.newaxis, :, :],
                              windows, -np.inf)
            out = np.max(masked.reshape(h, w, -1), axis=2)
            result = out.astype(image.dtype)

    return result


def opening(image: np.ndarray, selem: np.ndarray = None) -> np.ndarray:
    """
    开运算（先腐蚀后膨胀）

    用于去除小的亮点/噪声。

    参数
    ----
    image : ndarray
        输入图像
    selem : ndarray, optional
        结构元素

    返回
    ----
    opened : ndarray
        开运算后的图像

    示例
    ----
    >>> cleaned = opening(binary_img, disk(2))
    """
    if selem is None:
        selem = square(3)
    return dilation(erosion(image, selem), selem)


def closing(image: np.ndarray, selem: np.ndarray = None) -> np.ndarray:
    """
    闭运算（先膨胀后腐蚀）

    用于填充小的暗点/孔洞。

    参数
    ----
    image : ndarray
        输入图像
    selem : ndarray, optional
        结构元素

    返回
    ----
    closed : ndarray
        闭运算后的图像

    示例
    ----
    >>> filled = closing(binary_img, disk(2))
    """
    if selem is None:
        selem = square(3)
    return erosion(dilation(image, selem), selem)


def gradient(image: np.ndarray, selem: np.ndarray = None) -> np.ndarray:
    """
    形态学梯度（膨胀 - 腐蚀）

    用于边缘检测。

    参数
    ----
    image : ndarray
        输入图像
    selem : ndarray, optional
        结构元素

    返回
    ----
    grad : ndarray
        梯度图像
    """
    if selem is None:
        selem = square(3)
    d = dilation(image, selem).astype(np.float64)
    e = erosion(image, selem).astype(np.float64)
    return d - e


def tophat(image: np.ndarray, selem: np.ndarray = None) -> np.ndarray:
    """
    顶帽变换（原图 - 开运算）

    用于提取亮的细节。

    参数
    ----
    image : ndarray
        输入图像
    selem : ndarray, optional
        结构元素

    返回
    ----
    result : ndarray
        顶帽变换结果
    """
    if selem is None:
        selem = square(3)
    return image.astype(np.float64) - opening(image, selem).astype(np.float64)


def blackhat(image: np.ndarray, selem: np.ndarray = None) -> np.ndarray:
    """
    黑帽变换（闭运算 - 原图）

    用于提取暗的细节。

    参数
    ----
    image : ndarray
        输入图像
    selem : ndarray, optional
        结构元素

    返回
    ----
    result : ndarray
        黑帽变换结果
    """
    if selem is None:
        selem = square(3)
    return closing(image, selem).astype(np.float64) - image.astype(np.float64)


# ============ 高级形态学操作 ============

def skeletonize(image: np.ndarray) -> np.ndarray:
    """
    骨架化（Zhang-Suen 细化算法）

    将二值图像细化为单像素宽的骨架。

    参数
    ----
    image : ndarray
        输入二值图像

    返回
    ----
    skeleton : ndarray
        骨架图像 (bool)

    示例
    ----
    >>> skeleton = skeletonize(binary_img)
    """
    img = (image > 0).astype(np.uint8).copy()
    h, w = img.shape

    def _neighbors(y, x, im):
        """返回 P2..P9 (8 邻域，顺时针从上方开始)"""
        return [im[y - 1, x], im[y - 1, x + 1], im[y, x + 1], im[y + 1, x + 1],
                im[y + 1, x], im[y + 1, x - 1], im[y, x - 1], im[y - 1, x - 1]]

    def _transitions(neighbors):
        """计算 0->1 转换次数"""
        n = neighbors + [neighbors[0]]
        return sum((n[i] == 0 and n[i + 1] == 1) for i in range(8))

    changed = True
    while changed:
        changed = False

        # 子迭代 1
        to_remove = []
        for i in range(1, h - 1):
            for j in range(1, w - 1):
                if img[i, j] == 0:
                    continue
                nb = _neighbors(i, j, img)
                B = sum(nb)
                A = _transitions(nb)
                p2, p4, p6, p8 = nb[0], nb[2], nb[4], nb[6]

                if (2 <= B <= 6 and A == 1 and
                        p2 * p4 * p6 == 0 and
                        p4 * p6 * p8 == 0):
                    to_remove.append((i, j))

        for i, j in to_remove:
            img[i, j] = 0
            changed = True

        # 子迭代 2
        to_remove = []
        for i in range(1, h - 1):
            for j in range(1, w - 1):
                if img[i, j] == 0:
                    continue
                nb = _neighbors(i, j, img)
                B = sum(nb)
                A = _transitions(nb)
                p2, p4, p6, p8 = nb[0], nb[2], nb[4], nb[6]

                if (2 <= B <= 6 and A == 1 and
                        p2 * p4 * p8 == 0 and
                        p2 * p6 * p8 == 0):
                    to_remove.append((i, j))

        for i, j in to_remove:
            img[i, j] = 0
            changed = True

    return img.astype(bool)


def thin(image: np.ndarray, max_iter: int = None) -> np.ndarray:
    """
    形态学细化

    与骨架化类似，但使用不同的保留条件，产生更保守的细化结果。

    参数
    ----
    image : ndarray
        输入二值图像
    max_iter : int, optional
        最大迭代次数（None 表示直到收敛）

    返回
    ----
    thinned : ndarray
        细化后的图像 (bool)
    """
    # 使用 Zhang-Suen 算法的变体
    img = (image > 0).astype(np.uint8).copy()
    h, w = img.shape

    iteration = 0
    changed = True

    while changed:
        if max_iter is not None and iteration >= max_iter:
            break
        changed = False

        # 子迭代 1
        to_remove = []
        for i in range(1, h - 1):
            for j in range(1, w - 1):
                if img[i, j] == 0:
                    continue
                # P2..P9 顺时针
                p2 = img[i - 1, j]
                p3 = img[i - 1, j + 1]
                p4 = img[i, j + 1]
                p5 = img[i + 1, j + 1]
                p6 = img[i + 1, j]
                p7 = img[i + 1, j - 1]
                p8 = img[i, j - 1]
                p9 = img[i - 1, j - 1]

                nb = [p2, p3, p4, p5, p6, p7, p8, p9]
                B = sum(nb)
                # 0->1 transitions
                n = nb + [nb[0]]
                A = sum(n[k] == 0 and n[k + 1] == 1 for k in range(8))

                if (2 <= B <= 6 and A == 1 and
                        p2 * p4 * p6 == 0 and
                        p4 * p6 * p8 == 0):
                    to_remove.append((i, j))

        for i, j in to_remove:
            img[i, j] = 0
            changed = True

        # 子迭代 2
        to_remove = []
        for i in range(1, h - 1):
            for j in range(1, w - 1):
                if img[i, j] == 0:
                    continue
                p2 = img[i - 1, j]
                p3 = img[i - 1, j + 1]
                p4 = img[i, j + 1]
                p5 = img[i + 1, j + 1]
                p6 = img[i + 1, j]
                p7 = img[i + 1, j - 1]
                p8 = img[i, j - 1]
                p9 = img[i - 1, j - 1]

                nb = [p2, p3, p4, p5, p6, p7, p8, p9]
                B = sum(nb)
                n = nb + [nb[0]]
                A = sum(n[k] == 0 and n[k + 1] == 1 for k in range(8))

                if (2 <= B <= 6 and A == 1 and
                        p2 * p4 * p8 == 0 and
                        p2 * p6 * p8 == 0):
                    to_remove.append((i, j))

        for i, j in to_remove:
            img[i, j] = 0
            changed = True

        iteration += 1

    return img.astype(bool)
