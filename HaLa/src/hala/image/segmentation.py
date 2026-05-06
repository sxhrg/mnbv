"""
HaLa 图像处理 - 图像分割

提供阈值分割、区域分割、轮廓检测、连通区域标记等功能。
所有实现仅依赖 numpy，从零实现 Otsu、watershed、SLIC 等算法。
"""

from __future__ import annotations

import ctypes as _ctypes
import heapq
from typing import Any, List, Optional, Tuple, Union

import numpy as np

from hala.image._surface import get_c_library


_HALA_MAX_NDIM = 32
_HALA_F32 = 0
_HALA_F64 = 1
_HALA_I32 = 4
_HALA_U8 = 6

_HALA_THRESH_ADAPTIVE_MEAN = 7
_HALA_THRESH_ADAPTIVE_GAUSS = 8

_HALA_NATIVE_SEGMENTATION_API_CONFIGURED = False

_HALA_NUMPY_DTYPE_FROM_CODE = {
    _HALA_F32: np.dtype(np.float32),
    _HALA_F64: np.dtype(np.float64),
    _HALA_I32: np.dtype(np.int32),
    _HALA_U8: np.dtype(np.uint8),
}


class _HalaArray(_ctypes.Structure):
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


_HalaArrayPtr = _ctypes.POINTER(_HalaArray)


def _configure_native_segmentation_api(lib: Any) -> Any:
    global _HALA_NATIVE_SEGMENTATION_API_CONFIGURED
    if _HALA_NATIVE_SEGMENTATION_API_CONFIGURED:
        return lib

    required = ("hala_array_from_data", "hala_array_decref")
    if any(not hasattr(lib, name) for name in required):
        return None

    lib.hala_array_from_data.argtypes = [
        _ctypes.c_void_p,
        _ctypes.c_int32,
        _ctypes.POINTER(_ctypes.c_int64),
        _ctypes.c_int32,
    ]
    lib.hala_array_from_data.restype = _HalaArrayPtr

    lib.hala_array_decref.argtypes = [_HalaArrayPtr]
    lib.hala_array_decref.restype = None

    if hasattr(lib, "hala_threshold_otsu"):
        lib.hala_threshold_otsu.argtypes = [_HalaArrayPtr]
        lib.hala_threshold_otsu.restype = _ctypes.c_double

    if hasattr(lib, "hala_threshold_adaptive"):
        lib.hala_threshold_adaptive.argtypes = [
            _HalaArrayPtr,
            _ctypes.c_double,
            _ctypes.c_int32,
            _ctypes.c_int32,
            _ctypes.c_double,
        ]
        lib.hala_threshold_adaptive.restype = _HalaArrayPtr

    if hasattr(lib, "hala_connected_components"):
        lib.hala_connected_components.argtypes = [
            _HalaArrayPtr,
            _ctypes.c_int32,
            _ctypes.POINTER(_ctypes.c_int32),
        ]
        lib.hala_connected_components.restype = _HalaArrayPtr

    if hasattr(lib, "hala_watershed"):
        lib.hala_watershed.argtypes = [_HalaArrayPtr, _HalaArrayPtr]
        lib.hala_watershed.restype = _HalaArrayPtr

    if hasattr(lib, "hala_slic_superpixels"):
        lib.hala_slic_superpixels.argtypes = [
            _HalaArrayPtr,
            _ctypes.c_int32,
            _ctypes.c_double,
            _ctypes.c_int32,
        ]
        lib.hala_slic_superpixels.restype = _HalaArrayPtr

    _HALA_NATIVE_SEGMENTATION_API_CONFIGURED = True
    return lib


def _get_native_segmentation_lib():
    lib = get_c_library()
    if lib is None:
        return None
    try:
        return _configure_native_segmentation_api(lib)
    except Exception:
        return None


def _native_array_handle(
    lib: Any,
    array: np.ndarray,
    *,
    dtype_code: Optional[int] = None,
) -> Tuple[_HalaArrayPtr, np.ndarray]:
    if dtype_code is None:
        native = np.ascontiguousarray(array)
        if native.dtype == np.float32:
            dtype_code = _HALA_F32
        elif native.dtype == np.float64:
            dtype_code = _HALA_F64
        elif native.dtype == np.int32:
            dtype_code = _HALA_I32
        elif native.dtype == np.uint8:
            dtype_code = _HALA_U8
        else:
            native = np.ascontiguousarray(native, dtype=np.float64)
            dtype_code = _HALA_F64
    else:
        np_dtype = _HALA_NUMPY_DTYPE_FROM_CODE.get(int(dtype_code))
        if np_dtype is None:
            raise TypeError(f"unsupported HaLa dtype code: {dtype_code}")
        native = np.ascontiguousarray(array, dtype=np_dtype)

    shape = (_ctypes.c_int64 * native.ndim)(*(int(dim) for dim in native.shape))
    handle = lib.hala_array_from_data(
        native.ctypes.data_as(_ctypes.c_void_p),
        _ctypes.c_int32(native.ndim),
        shape,
        _ctypes.c_int32(dtype_code),
    )
    if not handle:
        raise RuntimeError("failed to create hala_array_t handle")
    return handle, native


def _native_array_to_numpy(handle: _HalaArrayPtr) -> np.ndarray:
    if not handle:
        raise ValueError("null hala_array_t handle")

    array_view = handle.contents
    np_dtype = _HALA_NUMPY_DTYPE_FROM_CODE.get(int(array_view.dtype))
    if np_dtype is None:
        raise TypeError(f"unsupported HaLa image dtype code: {array_view.dtype}")

    size = int(array_view.size)
    raw = _ctypes.string_at(array_view.data, size * np_dtype.itemsize)
    dense = np.frombuffer(raw, dtype=np_dtype, count=size).copy()
    shape = tuple(int(array_view.shape[index]) for index in range(int(array_view.ndim)))
    return dense.reshape(shape) if shape else dense.reshape(())


def _native_otsu_threshold(image: np.ndarray) -> Optional[float]:
    lib = _get_native_segmentation_lib()
    if lib is None or not hasattr(lib, "hala_threshold_otsu"):
        return None

    source = np.asarray(image)
    if source.ndim < 2 or source.size == 0 or not np.all(np.isfinite(source)):
        return None

    source_min = float(np.min(source))
    source_max = float(np.max(source))
    if source_min < 0.0 or source_max > 255.0:
        return None

    # The native Otsu path bins into [0, 255]. Keep normalized float inputs on
    # the NumPy path so callers retain the current dynamic-range behavior.
    if source.dtype.kind == "f" and 0.0 <= source_min and source_max <= 1.0:
        return None

    handle = None
    try:
        handle, _ = _native_array_handle(lib, source, dtype_code=_HALA_F64)
        threshold = float(lib.hala_threshold_otsu(handle))
        return threshold if np.isfinite(threshold) else None
    except Exception:
        return None
    finally:
        if handle:
            lib.hala_array_decref(handle)


def _native_threshold_adaptive(
    image: np.ndarray,
    *,
    block_size: int,
    method: str,
    offset: float,
) -> Optional[np.ndarray]:
    lib = _get_native_segmentation_lib()
    if lib is None or not hasattr(lib, "hala_threshold_adaptive"):
        return None

    method_map = {
        "mean": _HALA_THRESH_ADAPTIVE_MEAN,
        "gaussian": _HALA_THRESH_ADAPTIVE_GAUSS,
    }
    native_method = method_map.get(str(method).lower())
    img = np.asarray(image)
    if native_method is None or img.ndim != 2:
        return None

    src_handle = None
    out_handle = None
    try:
        src_handle, _ = _native_array_handle(lib, img, dtype_code=_HALA_F64)
        out_handle = lib.hala_threshold_adaptive(
            src_handle,
            _ctypes.c_double(1.0),
            _ctypes.c_int32(native_method),
            _ctypes.c_int32(int(block_size)),
            _ctypes.c_double(float(offset)),
        )
        if not out_handle:
            return None
        return np.asarray(_native_array_to_numpy(out_handle) != 0, dtype=bool)
    except Exception:
        return None
    finally:
        if out_handle:
            lib.hala_array_decref(out_handle)
        if src_handle:
            lib.hala_array_decref(src_handle)


def _native_connected_components(binary_image: np.ndarray, connectivity: int) -> Optional[np.ndarray]:
    lib = _get_native_segmentation_lib()
    if lib is None or not hasattr(lib, "hala_connected_components"):
        return None

    image = np.asarray(binary_image)
    if image.ndim != 2:
        return None

    src_handle = None
    out_handle = None
    label_count = _ctypes.c_int32(0)
    try:
        src_handle, _ = _native_array_handle(lib, image != 0, dtype_code=_HALA_U8)
        out_handle = lib.hala_connected_components(
            src_handle,
            _ctypes.c_int32(int(connectivity)),
            _ctypes.byref(label_count),
        )
        if not out_handle:
            return None
        return np.asarray(_native_array_to_numpy(out_handle), dtype=np.int32)
    except Exception:
        return None
    finally:
        if out_handle:
            lib.hala_array_decref(out_handle)
        if src_handle:
            lib.hala_array_decref(src_handle)


def _native_watershed(image: np.ndarray, markers: np.ndarray) -> Optional[np.ndarray]:
    lib = _get_native_segmentation_lib()
    if lib is None or not hasattr(lib, "hala_watershed"):
        return None

    img = np.asarray(image, dtype=np.float64)
    if img.ndim == 3:
        img = np.sqrt(np.sum(img ** 2, axis=2))
    if img.ndim != 2:
        return None

    marker_array = np.asarray(markers)
    if marker_array.ndim != 2 or marker_array.shape != img.shape:
        return None

    src_handle = None
    marker_handle = None
    out_handle = None
    try:
        src_handle, _ = _native_array_handle(lib, img, dtype_code=_HALA_F64)
        marker_handle, _ = _native_array_handle(lib, marker_array, dtype_code=_HALA_I32)
        out_handle = lib.hala_watershed(src_handle, marker_handle)
        if not out_handle:
            return None
        return np.asarray(_native_array_to_numpy(out_handle), dtype=np.int32)
    except Exception:
        return None
    finally:
        if out_handle:
            lib.hala_array_decref(out_handle)
        if marker_handle:
            lib.hala_array_decref(marker_handle)
        if src_handle:
            lib.hala_array_decref(src_handle)


def _native_slic(
    image: np.ndarray,
    *,
    n_segments: int,
    compactness: float,
    max_iter: int,
) -> Optional[np.ndarray]:
    lib = _get_native_segmentation_lib()
    if lib is None or not hasattr(lib, "hala_slic_superpixels"):
        return None

    img = np.asarray(image, dtype=np.float64)
    if img.ndim != 2 or img.size == 0:
        return None

    native_input = img / 255.0 if float(np.max(img)) > 1.0 else img

    src_handle = None
    out_handle = None
    try:
        src_handle, _ = _native_array_handle(lib, native_input, dtype_code=_HALA_F64)
        out_handle = lib.hala_slic_superpixels(
            src_handle,
            _ctypes.c_int32(int(n_segments)),
            _ctypes.c_double(float(compactness)),
            _ctypes.c_int32(int(max_iter)),
        )
        if not out_handle:
            return None
        labels = np.asarray(_native_array_to_numpy(out_handle), dtype=np.int32)
        if labels.ndim != 2:
            return None
        if labels.size > 0 and int(np.min(labels)) >= 1:
            labels = labels - 1
        return labels
    except Exception:
        return None
    finally:
        if out_handle:
            lib.hala_array_decref(out_handle)
        if src_handle:
            lib.hala_array_decref(src_handle)


# ============ 阈值分割 ============

def threshold_otsu(image: np.ndarray) -> Tuple[float, np.ndarray]:
    """
    Otsu 自动阈值分割

    通过最大化类间方差自动确定最优阈值。

    参数
    ----
    image : ndarray
        输入灰度图像

    返回
    ----
    thresh : float
        最优阈值
    binary : ndarray
        二值图像

    示例
    ----
    >>> thresh, binary = threshold_otsu(gray_img)
    """
    native_threshold = _native_otsu_threshold(image)
    if native_threshold is not None:
        return native_threshold, np.asarray(np.asarray(image) > native_threshold, dtype=bool)

    img = np.asarray(image).ravel().astype(np.float64)

    # 计算直方图
    hist, bin_edges = np.histogram(img, bins=256)
    bin_centers = (bin_edges[:-1] + bin_edges[1:]) / 2.0
    total = hist.sum()

    if total == 0:
        return 0.0, image > 0

    # 累积和
    weight1 = np.cumsum(hist).astype(np.float64)
    weight2 = total - weight1

    # 累积均值
    mean1_cum = np.cumsum(hist * bin_centers)

    # 避免除零
    w1_safe = np.where(weight1 == 0, 1, weight1)
    w2_safe = np.where(weight2 == 0, 1, weight2)

    mean1 = mean1_cum / w1_safe
    mean2 = (mean1_cum[-1] - mean1_cum) / w2_safe

    # 类间方差
    variance = weight1 * weight2 * (mean1 - mean2) ** 2

    # 找最大方差对应的阈值
    idx = np.argmax(variance)
    thresh = bin_centers[idx]

    return float(thresh), np.asarray(image) > thresh


def threshold_adaptive(image: np.ndarray, block_size: int = 35,
                       method: str = 'gaussian', offset: float = 0) -> np.ndarray:
    """
    自适应阈值分割

    对每个像素根据其局部邻域计算阈值。

    参数
    ----
    image : ndarray
        输入灰度图像
    block_size : int
        局部块大小（必须为奇数）
    method : str
        计算方法: 'mean', 'gaussian', 'median'
    offset : float
        阈值偏移量

    返回
    ----
    binary : ndarray
        二值图像

    示例
    ----
    >>> binary = threshold_adaptive(gray_img, block_size=35)
    """
    native = _native_threshold_adaptive(
        image,
        block_size=block_size,
        method=method,
        offset=offset,
    )
    if native is not None:
        return native

    img = image.astype(np.float64)
    h, w = img.shape

    if block_size % 2 == 0:
        block_size += 1

    half = block_size // 2
    padded = np.pad(img, half, mode='reflect')

    if method == 'gaussian':
        # 高斯加权局部均值
        x = np.arange(-half, half + 1, dtype=np.float64)
        sigma = half / 3.0
        if sigma < 1:
            sigma = 1.0
        gauss_1d = np.exp(-0.5 * (x / sigma) ** 2)
        gauss_1d /= gauss_1d.sum()
        gauss_2d = np.outer(gauss_1d, gauss_1d)

        # 使用滑动窗口计算局部加权均值
        shape = (h, w, block_size, block_size)
        strides = padded.strides * 2
        windows = np.lib.stride_tricks.as_strided(padded, shape=shape, strides=strides)
        local_thresh = np.einsum('ijkl,kl->ij', windows, gauss_2d)

    elif method == 'median':
        shape = (h, w, block_size, block_size)
        strides = padded.strides * 2
        windows = np.lib.stride_tricks.as_strided(padded, shape=shape, strides=strides)
        local_thresh = np.median(windows.reshape(h, w, -1), axis=2)

    else:  # 'mean'
        shape = (h, w, block_size, block_size)
        strides = padded.strides * 2
        windows = np.lib.stride_tricks.as_strided(padded, shape=shape, strides=strides)
        local_thresh = np.mean(windows.reshape(h, w, -1), axis=2)

    return img > (local_thresh - offset)


# ============ 区域分割 ============

def watershed(image: np.ndarray, markers: np.ndarray) -> np.ndarray:
    """
    分水岭分割（使用优先队列从零实现）

    从标记点出发，按照梯度值从低到高扩展区域。

    参数
    ----
    image : ndarray
        输入图像（通常是梯度图像）
    markers : ndarray
        标记图像（整数标签，0 表示未标记）

    返回
    ----
    labels : ndarray
        分割标签

    示例
    ----
    >>> from hala.image import sobel
    >>> gradient = sobel(gray_img)
    >>> labels = watershed(gradient, markers)
    """
    native = _native_watershed(image, markers)
    if native is not None:
        return native

    img = image.astype(np.float64)
    h, w = img.shape[:2]

    # 如果是多通道，取梯度幅值
    if img.ndim == 3:
        img = np.sqrt(np.sum(img ** 2, axis=2))

    labels = markers.copy().astype(np.int32)

    # 优先队列: (priority, row, col)
    pq = []

    # 4-连通邻域
    neighbors = [(-1, 0), (1, 0), (0, -1), (0, 1)]

    # 初始化：将所有标记像素的邻居加入队列
    marked = labels > 0
    for i in range(h):
        for j in range(w):
            if marked[i, j]:
                for di, dj in neighbors:
                    ni, nj = i + di, j + dj
                    if 0 <= ni < h and 0 <= nj < w and labels[ni, nj] == 0:
                        heapq.heappush(pq, (img[ni, nj], ni, nj))

    # 扩展
    visited = marked.copy()
    while pq:
        priority, i, j = heapq.heappop(pq)

        if visited[i, j]:
            continue
        visited[i, j] = True

        # 找到相邻的标签
        neighbor_labels = set()
        for di, dj in neighbors:
            ni, nj = i + di, j + dj
            if 0 <= ni < h and 0 <= nj < w and labels[ni, nj] > 0:
                neighbor_labels.add(labels[ni, nj])

        if len(neighbor_labels) == 1:
            # 只有一个相邻标签，扩展
            labels[i, j] = neighbor_labels.pop()
        elif len(neighbor_labels) > 1:
            # 多个标签相邻 -> 分水岭线
            labels[i, j] = -1
            continue

        # 将未访问的邻居加入队列
        for di, dj in neighbors:
            ni, nj = i + di, j + dj
            if 0 <= ni < h and 0 <= nj < w and not visited[ni, nj]:
                heapq.heappush(pq, (img[ni, nj], ni, nj))

    return labels


def felzenszwalb(image: np.ndarray, scale: float = 100,
                 sigma: float = 0.5, min_size: int = 50) -> np.ndarray:
    """
    Felzenszwalb 基于图的图像分割

    使用高效的基于图的方法，根据像素间的差异进行分割。

    参数
    ----
    image : ndarray
        输入图像
    scale : float
        分割尺度参数（越大分割越粗）
    sigma : float
        高斯预平滑参数
    min_size : int
        最小区域大小

    返回
    ----
    segments : ndarray
        分割标签

    示例
    ----
    >>> segments = felzenszwalb(img, scale=200)
    """
    from hala.image.filters import gaussian as _gaussian

    img = image.astype(np.float64)

    # 高斯预平滑
    if sigma > 0:
        if img.ndim == 3:
            img = np.stack([_gaussian(img[:, :, c], sigma=sigma)
                            for c in range(img.shape[2])], axis=-1)
        else:
            img = _gaussian(img, sigma=sigma)

    h, w = img.shape[:2]
    n = h * w

    # 构建边列表（4-连通）
    edges = []
    for i in range(h):
        for j in range(w):
            idx = i * w + j
            if j + 1 < w:
                idx2 = i * w + (j + 1)
                if img.ndim == 3:
                    diff = np.sqrt(np.sum((img[i, j] - img[i, j + 1]) ** 2))
                else:
                    diff = abs(img[i, j] - img[i, j + 1])
                edges.append((diff, idx, idx2))
            if i + 1 < h:
                idx2 = (i + 1) * w + j
                if img.ndim == 3:
                    diff = np.sqrt(np.sum((img[i, j] - img[i + 1, j]) ** 2))
                else:
                    diff = abs(img[i, j] - img[i + 1, j])
                edges.append((diff, idx, idx2))

    # 按权重排序
    edges.sort(key=lambda e: e[0])

    # Union-Find
    parent = list(range(n))
    rank = [0] * n
    size = [1] * n
    threshold = [scale / 1.0] * n

    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    def union(a, b):
        if rank[a] < rank[b]:
            parent[a] = b
            size[b] += size[a]
            return b
        elif rank[a] > rank[b]:
            parent[b] = a
            size[a] += size[b]
            return a
        else:
            parent[b] = a
            rank[a] += 1
            size[a] += size[b]
            return a

    # 分割
    for weight, u, v in edges:
        ru, rv = find(u), find(v)
        if ru != rv:
            if weight <= min(threshold[ru], threshold[rv]):
                root = union(ru, rv)
                threshold[root] = weight + scale / size[root]

    # 合并小区域
    for weight, u, v in edges:
        ru, rv = find(u), find(v)
        if ru != rv:
            if size[ru] < min_size or size[rv] < min_size:
                union(ru, rv)

    # 生成标签
    labels_flat = np.zeros(n, dtype=np.int32)
    label_map = {}
    current_label = 0
    for i in range(n):
        root = find(i)
        if root not in label_map:
            label_map[root] = current_label
            current_label += 1
        labels_flat[i] = label_map[root]

    return labels_flat.reshape(h, w)


def slic(image: np.ndarray, n_segments: int = 100,
         compactness: float = 10.0, max_iter: int = 10) -> np.ndarray:
    """
    SLIC 超像素分割（Simple Linear Iterative Clustering）

    在 CIELAB + XY 空间中使用 k-means 聚类。

    参数
    ----
    image : ndarray
        输入图像 (H, W, 3) RGB
    n_segments : int
        目标超像素数量
    compactness : float
        紧凑度参数（越大形状越规则）
    max_iter : int
        最大迭代次数

    返回
    ----
    segments : ndarray
        超像素标签

    示例
    ----
    >>> superpixels = slic(img, n_segments=200)
    """
    native = _native_slic(
        image,
        n_segments=n_segments,
        compactness=compactness,
        max_iter=max_iter,
    )
    if native is not None:
        return native

    from hala.image.color import rgb2lab

    img = image.astype(np.float64)
    if img.max() > 1.0:
        img = img / 255.0

    h, w = img.shape[:2]

    # 转换到 CIELAB
    if img.ndim == 3 and img.shape[2] >= 3:
        lab = rgb2lab(img)
    else:
        lab = np.zeros((h, w, 3), dtype=np.float64)
        lab[:, :, 0] = img if img.ndim == 2 else img[:, :, 0]

    # 初始化聚类中心（均匀网格）
    S = int(np.sqrt(h * w / n_segments))
    if S < 1:
        S = 1

    centers = []
    for i in range(S // 2, h, S):
        for j in range(S // 2, w, S):
            centers.append([lab[i, j, 0], lab[i, j, 1], lab[i, j, 2],
                            float(i), float(j)])
    centers = np.array(centers, dtype=np.float64)
    k = len(centers)

    if k == 0:
        return np.zeros((h, w), dtype=np.int32)

    yy, xx = np.mgrid[:h, :w]

    labels = -np.ones((h, w), dtype=np.int32)
    distances = np.full((h, w), np.inf, dtype=np.float64)

    for iteration in range(max_iter):
        for ci in range(k):
            cl, ca, cb, cy, cx = centers[ci]
            y_min = max(0, int(cy - S))
            y_max = min(h, int(cy + S))
            x_min = max(0, int(cx - S))
            x_max = min(w, int(cx + S))

            region_lab = lab[y_min:y_max, x_min:x_max]
            region_y = yy[y_min:y_max, x_min:x_max]
            region_x = xx[y_min:y_max, x_min:x_max]

            dc = np.sqrt((region_lab[:, :, 0] - cl) ** 2 +
                         (region_lab[:, :, 1] - ca) ** 2 +
                         (region_lab[:, :, 2] - cb) ** 2)
            ds = np.sqrt((region_y - cy) ** 2 + (region_x - cx) ** 2)
            D = dc + (compactness / S) * ds

            mask = D < distances[y_min:y_max, x_min:x_max]
            distances[y_min:y_max, x_min:x_max][mask] = D[mask]
            labels[y_min:y_max, x_min:x_max][mask] = ci

        # 更新中心
        new_centers = np.zeros_like(centers)
        for ci in range(k):
            mask = labels == ci
            count = np.sum(mask)
            if count > 0:
                new_centers[ci, 0] = np.mean(lab[:, :, 0][mask])
                new_centers[ci, 1] = np.mean(lab[:, :, 1][mask])
                new_centers[ci, 2] = np.mean(lab[:, :, 2][mask])
                new_centers[ci, 3] = np.mean(yy[mask])
                new_centers[ci, 4] = np.mean(xx[mask])
            else:
                new_centers[ci] = centers[ci]

        shift = np.sqrt(np.sum((new_centers - centers) ** 2, axis=1)).max()
        centers = new_centers
        distances[:] = np.inf

        if shift < 1.0:
            break

    # 处理未分配的像素
    unassigned = labels < 0
    if np.any(unassigned):
        for i in range(h):
            for j in range(w):
                if labels[i, j] < 0:
                    min_d = np.inf
                    for ci in range(k):
                        d = np.sqrt((lab[i, j, 0] - centers[ci, 0]) ** 2 +
                                    (lab[i, j, 1] - centers[ci, 1]) ** 2 +
                                    (lab[i, j, 2] - centers[ci, 2]) ** 2 +
                                    (compactness / S) ** 2 * (
                                        (i - centers[ci, 3]) ** 2 +
                                        (j - centers[ci, 4]) ** 2))
                        if d < min_d:
                            min_d = d
                            labels[i, j] = ci

    return labels


# ============ 轮廓检测 ============

def find_contours(image: np.ndarray, level: float = 0.5) -> List[np.ndarray]:
    """
    查找等值线/轮廓（Marching Squares 算法）

    参数
    ----
    image : ndarray
        输入图像（灰度或二值）
    level : float
        等值线级别

    返回
    ----
    contours : list
        轮廓列表，每个轮廓是 (N, 2) 数组，列为 (row, col)

    示例
    ----
    >>> contours = find_contours(binary_img, level=0.5)
    >>> for contour in contours:
    ...     plt.plot(contour[:, 1], contour[:, 0])
    """
    img = image.astype(np.float64)
    h, w = img.shape

    binary = (img >= level).astype(np.uint8)

    segments = []

    for i in range(h - 1):
        for j in range(w - 1):
            tl = binary[i, j]
            tr = binary[i, j + 1]
            bl = binary[i + 1, j]
            br = binary[i + 1, j + 1]

            case = tl * 8 + tr * 4 + br * 2 + bl

            if case == 0 or case == 15:
                continue

            def _interp_top(ii=i, jj=j):
                d = img[ii, jj + 1] - img[ii, jj]
                t = (level - img[ii, jj]) / d if abs(d) > 1e-10 else 0.5
                return (float(ii), jj + t)

            def _interp_bottom(ii=i, jj=j):
                d = img[ii + 1, jj + 1] - img[ii + 1, jj]
                t = (level - img[ii + 1, jj]) / d if abs(d) > 1e-10 else 0.5
                return (float(ii + 1), jj + t)

            def _interp_left(ii=i, jj=j):
                d = img[ii + 1, jj] - img[ii, jj]
                t = (level - img[ii, jj]) / d if abs(d) > 1e-10 else 0.5
                return (ii + t, float(jj))

            def _interp_right(ii=i, jj=j):
                d = img[ii + 1, jj + 1] - img[ii, jj + 1]
                t = (level - img[ii, jj + 1]) / d if abs(d) > 1e-10 else 0.5
                return (ii + t, float(jj + 1))

            if case in (1, 14):
                segments.append((_interp_left(), _interp_bottom()))
            elif case in (2, 13):
                segments.append((_interp_bottom(), _interp_right()))
            elif case in (3, 12):
                segments.append((_interp_left(), _interp_right()))
            elif case in (4, 11):
                segments.append((_interp_top(), _interp_right()))
            elif case == 5:
                segments.append((_interp_top(), _interp_left()))
                segments.append((_interp_bottom(), _interp_right()))
            elif case in (6, 9):
                segments.append((_interp_top(), _interp_bottom()))
            elif case in (7, 8):
                segments.append((_interp_top(), _interp_left()))
            elif case == 10:
                segments.append((_interp_top(), _interp_right()))
                segments.append((_interp_left(), _interp_bottom()))

    if not segments:
        return []

    # 将线段连接成轮廓
    contours = []
    used = [False] * len(segments)

    def point_key(p):
        return (round(p[0], 6), round(p[1], 6))

    for start_idx in range(len(segments)):
        if used[start_idx]:
            continue
        used[start_idx] = True
        chain = [segments[start_idx][0], segments[start_idx][1]]

        changed = True
        while changed:
            changed = False
            end = point_key(chain[-1])
            for idx in range(len(segments)):
                if used[idx]:
                    continue
                s0 = point_key(segments[idx][0])
                s1 = point_key(segments[idx][1])
                if s0 == end:
                    chain.append(segments[idx][1])
                    used[idx] = True
                    changed = True
                    break
                elif s1 == end:
                    chain.append(segments[idx][0])
                    used[idx] = True
                    changed = True
                    break

        contours.append(np.array(chain, dtype=np.float64))

    return contours


# ============ 连通区域 ============

def label(binary_image: np.ndarray, connectivity: int = None) -> Tuple[np.ndarray, int]:
    """
    连通区域标记（Union-Find 算法）

    参数
    ----
    binary_image : ndarray
        输入二值图像
    connectivity : int, optional
        连通性: 1 (4-连通) 或 2 (8-连通)，默认为 2

    返回
    ----
    labels : ndarray
        标签图像
    num_labels : int
        区域数量

    示例
    ----
    >>> labels, num = label(binary_img)
    >>> print(f"找到 {num} 个连通区域")
    """
    if connectivity is None:
        connectivity = 2

    img = (binary_image > 0).astype(np.uint8)
    conn = 4 if connectivity == 1 else 8
    native = _native_connected_components(img, conn)
    if native is not None:
        native = np.asarray(native, dtype=np.int32)
        num_labels = int(native.max()) if native.size > 0 else 0
        return native, num_labels

    h, w = img.shape

    parent = {}

    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    def union(a, b):
        ra, rb = find(a), find(b)
        if ra != rb:
            parent[ra] = rb

    labels = np.zeros((h, w), dtype=np.int32)
    current_label = 0

    if connectivity == 1:
        offsets = [(-1, 0), (0, -1)]
    else:
        offsets = [(-1, -1), (-1, 0), (-1, 1), (0, -1)]

    for i in range(h):
        for j in range(w):
            if img[i, j] == 0:
                continue

            neighbor_labels = []
            for di, dj in offsets:
                ni, nj = i + di, j + dj
                if 0 <= ni < h and 0 <= nj < w and labels[ni, nj] > 0:
                    neighbor_labels.append(labels[ni, nj])

            if not neighbor_labels:
                current_label += 1
                labels[i, j] = current_label
                parent[current_label] = current_label
            else:
                min_label = min(neighbor_labels)
                labels[i, j] = min_label
                for nl in neighbor_labels:
                    if nl != min_label:
                        union(nl, min_label)

    # 第二遍：统一标签
    label_remap = {}
    new_label = 0
    for i in range(h):
        for j in range(w):
            if labels[i, j] > 0:
                root = find(labels[i, j])
                if root not in label_remap:
                    new_label += 1
                    label_remap[root] = new_label
                labels[i, j] = label_remap[root]

    return labels, new_label


class _RegionProps:
    """区域属性容器"""
    def __init__(self, label_val, coords, intensity_image=None):
        self.label = label_val
        self._coords = coords  # (N, 2) array of (row, col)

        self.area = len(coords)
        self.centroid = (np.mean(coords[:, 0]), np.mean(coords[:, 1]))
        self.bbox = (int(coords[:, 0].min()), int(coords[:, 1].min()),
                     int(coords[:, 0].max()) + 1, int(coords[:, 1].max()) + 1)
        self.perimeter = self._compute_perimeter(coords)
        self.eccentricity = self._compute_eccentricity(coords)

    def _compute_perimeter(self, coords):
        """计算周长：统计与背景相邻的边数"""
        coord_set = set(map(tuple, coords))
        perim = 0
        for r, c in coords:
            for dr, dc in [(-1, 0), (1, 0), (0, -1), (0, 1)]:
                if (r + dr, c + dc) not in coord_set:
                    perim += 1
        return float(perim)

    def _compute_eccentricity(self, coords):
        """计算离心率"""
        if len(coords) < 2:
            return 0.0
        centered = coords.astype(np.float64) - np.mean(coords, axis=0)
        cov = np.cov(centered.T)
        if cov.ndim < 2:
            return 0.0
        eigvals = np.linalg.eigvalsh(cov)
        eigvals = np.sort(eigvals)[::-1]
        if eigvals[0] <= 0:
            return 0.0
        ratio = eigvals[1] / eigvals[0] if eigvals[0] > 0 else 0
        ecc = np.sqrt(1 - ratio)
        return float(np.clip(ecc, 0, 1))


def regionprops(label_image: np.ndarray, intensity_image: np.ndarray = None) -> List:
    """
    计算区域属性

    参数
    ----
    label_image : ndarray
        标签图像
    intensity_image : ndarray, optional
        强度图像

    返回
    ----
    props : list
        区域属性列表，每个元素包含:
        - label: 标签值
        - area: 面积
        - centroid: 质心 (row, col)
        - bbox: 边界框 (min_row, min_col, max_row, max_col)
        - perimeter: 周长
        - eccentricity: 离心率

    示例
    ----
    >>> labels, _ = label(binary_img)
    >>> props = regionprops(labels)
    >>> for prop in props:
    ...     print(f"区域 {prop.label}: 面积={prop.area}")
    """
    try:
        from importlib import import_module

        regionprops_module = import_module("hala.image.regionprops")
        return regionprops_module.regionprops(label_image, intensity_image=intensity_image)
    except Exception:
        unique_labels = np.unique(label_image)
        unique_labels = unique_labels[unique_labels > 0]

        props = []
        for lbl in unique_labels:
            coords = np.argwhere(label_image == lbl)
            prop = _RegionProps(int(lbl), coords, intensity_image)
            props.append(prop)

        return props
