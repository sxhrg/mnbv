"""
HaLa C 算法库桥接层

通过 ctypes 加载编译好的 C 共享库，提供 Python 可调用的函数。
所有 Python 模块的算法实现都应通过此模块调用 C 代码。
"""

import ctypes
import numpy as np
from functools import lru_cache

# ── 类型别名 ──
c_double_p = ctypes.POINTER(ctypes.c_double)
c_int_p = ctypes.POINTER(ctypes.c_int)
c_uint8_p = ctypes.POINTER(ctypes.c_uint8)


@lru_cache(maxsize=1)
def _load_lib_legacy():
    """Backward-compatible alias for the unified ctypes loader."""
    return _load_lib()


@lru_cache(maxsize=1)
def _load_lib():
    """复用统一 ctypes loader，避免搜索路径和异常语义分叉。"""
    try:
        from hala.backends._clib import get_lib

        return get_lib()
    except Exception:
        return None


def _get_lib():
    """获取库句柄，如果不可用返回 None"""
    return _load_lib()


def _as_double_ptr(arr):
    """将 numpy 数组转为 c_double 指针"""
    arr = np.ascontiguousarray(arr, dtype=np.float64)
    return arr.ctypes.data_as(c_double_p), arr


def _as_uint8_ptr(arr):
    """将 numpy 数组转为 c_uint8 指针"""
    arr = np.ascontiguousarray(arr, dtype=np.uint8)
    return arr.ctypes.data_as(c_uint8_p), arr


def _as_int_ptr(arr):
    """将 numpy 数组转为 c_int 指针"""
    arr = np.ascontiguousarray(arr, dtype=np.int32)
    return arr.ctypes.data_as(c_int_p), arr


# ════════════════════════════════════════════════════════════════
#  Image Filters
# ════════════════════════════════════════════════════════════════

def c_gaussian_blur(image, sigma=1.0):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    src_p, src = _as_double_ptr(image.ravel())
    dst = np.empty(w * h, dtype=np.float64)
    dst_p = dst.ctypes.data_as(c_double_p)
    lib.hala_image_filter_gaussian(src_p, dst_p, w, h, ctypes.c_double(sigma))
    return dst.reshape(h, w)


def c_median_filter(image, ksize=3):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    src_p, src = _as_double_ptr(image.ravel())
    dst = np.empty(w * h, dtype=np.float64)
    dst_p = dst.ctypes.data_as(c_double_p)
    lib.hala_image_filter_median(src_p, dst_p, w, h, ksize)
    return dst.reshape(h, w)


def c_bilateral_filter(image, sigma_s=10.0, sigma_r=0.1):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    src_p, src = _as_double_ptr(image.ravel())
    dst = np.empty(w * h, dtype=np.float64)
    dst_p = dst.ctypes.data_as(c_double_p)
    lib.hala_image_filter_bilateral(src_p, dst_p, w, h,
                                     ctypes.c_double(sigma_s), ctypes.c_double(sigma_r))
    return dst.reshape(h, w)


def c_sobel(image):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    n = w * h
    src_p, src = _as_double_ptr(image.ravel())
    gx = np.empty(n, dtype=np.float64)
    gy = np.empty(n, dtype=np.float64)
    mag = np.empty(n, dtype=np.float64)
    lib.hala_image_filter_sobel(src_p,
                                 gx.ctypes.data_as(c_double_p),
                                 gy.ctypes.data_as(c_double_p),
                                 mag.ctypes.data_as(c_double_p), w, h)
    return gx.reshape(h, w), gy.reshape(h, w), mag.reshape(h, w)


def c_canny(image, low=0.1, high=0.3):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    src_p, src = _as_double_ptr(image.ravel())
    dst = np.empty(w * h, dtype=np.uint8)
    dst_p = dst.ctypes.data_as(c_uint8_p)
    lib.hala_image_filter_canny(src_p, dst_p, w, h,
                                 ctypes.c_double(low), ctypes.c_double(high))
    return dst.reshape(h, w)


def c_histogram_eq(image):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    src_p, src = _as_double_ptr(image.ravel())
    dst = np.empty(w * h, dtype=np.float64)
    dst_p = dst.ctypes.data_as(c_double_p)
    lib.hala_image_filter_histogram_eq(src_p, dst_p, w, h)
    return dst.reshape(h, w)


def c_clahe(image, tile_w=8, tile_h=8, clip_limit=2.0):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    src_p, src = _as_double_ptr(image.ravel())
    dst = np.empty(w * h, dtype=np.float64)
    dst_p = dst.ctypes.data_as(c_double_p)
    lib.hala_image_filter_clahe(src_p, dst_p, w, h, tile_w, tile_h,
                                 ctypes.c_double(clip_limit))
    return dst.reshape(h, w)


def c_tv_denoise(image, lam=0.1, iters=100):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    src_p, src = _as_double_ptr(image.ravel())
    dst = np.empty(w * h, dtype=np.float64)
    dst_p = dst.ctypes.data_as(c_double_p)
    lib.hala_image_filter_tv_denoise(src_p, dst_p, w, h,
                                      ctypes.c_double(lam), iters)
    return dst.reshape(h, w)


def c_nlmeans(image, patch=7, search=21, sigma=0.1):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    src_p, src = _as_double_ptr(image.ravel())
    dst = np.empty(w * h, dtype=np.float64)
    dst_p = dst.ctypes.data_as(c_double_p)
    lib.hala_image_filter_nlmeans(src_p, dst_p, w, h, patch, search,
                                   ctypes.c_double(sigma))
    return dst.reshape(h, w)


# ════════════════════════════════════════════════════════════════
#  Image Segmentation
# ════════════════════════════════════════════════════════════════

def c_otsu(image):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    src_p, src = _as_double_ptr(image.ravel())
    return lib.hala_image_seg_otsu(src_p, w, h)


def c_kmeans_seg(image, k=3, max_iter=100):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    src_p, src = _as_double_ptr(image.ravel())
    labels = np.empty(w * h, dtype=np.int32)
    labels_p = labels.ctypes.data_as(c_int_p)
    lib.hala_image_seg_kmeans(src_p, labels_p, w, h, k, max_iter)
    return labels.reshape(h, w)


def c_connected_components(binary, connectivity=8):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = binary.shape[:2]
    src_p, src = _as_uint8_ptr(binary.ravel())
    labels = np.empty(w * h, dtype=np.int32)
    labels_p = labels.ctypes.data_as(c_int_p)
    lib.hala_image_seg_connected_components(src_p, labels_p, w, h, connectivity)
    return labels.reshape(h, w)


# ════════════════════════════════════════════════════════════════
#  Image Transforms
# ════════════════════════════════════════════════════════════════

def c_resize_bilinear(image, new_w, new_h):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    src_p, src = _as_double_ptr(image.ravel())
    dst = np.empty(new_w * new_h, dtype=np.float64)
    dst_p = dst.ctypes.data_as(c_double_p)
    lib.hala_image_transform_resize_bilinear(src_p, dst_p, w, h, new_w, new_h)
    return dst.reshape(new_h, new_w)


def c_rgb2gray(rgb):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = rgb.shape[:2]
    src_p, src = _as_double_ptr(rgb.ravel())
    dst = np.empty(w * h, dtype=np.float64)
    dst_p = dst.ctypes.data_as(c_double_p)
    lib.hala_image_transform_rgb2gray(src_p, dst_p, w, h)
    return dst.reshape(h, w)


def c_distance_transform(binary):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = binary.shape[:2]
    src_p, src = _as_uint8_ptr(binary.ravel())
    dst = np.empty(w * h, dtype=np.float64)
    dst_p = dst.ctypes.data_as(c_double_p)
    lib.hala_image_transform_distance(src_p, dst_p, w, h)
    return dst.reshape(h, w)


# ════════════════════════════════════════════════════════════════
#  Image Morphology
# ════════════════════════════════════════════════════════════════

def c_erode(image, se):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    sh, sw = se.shape[:2]
    src_p, src = _as_uint8_ptr(image.ravel())
    se_p, se_arr = _as_uint8_ptr(se.ravel())
    dst = np.empty(w * h, dtype=np.uint8)
    dst_p = dst.ctypes.data_as(c_uint8_p)
    lib.hala_image_morph_erode(src_p, dst_p, w, h, se_p, sw, sh)
    return dst.reshape(h, w)


def c_dilate(image, se):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    sh, sw = se.shape[:2]
    src_p, src = _as_uint8_ptr(image.ravel())
    se_p, se_arr = _as_uint8_ptr(se.ravel())
    dst = np.empty(w * h, dtype=np.uint8)
    dst_p = dst.ctypes.data_as(c_uint8_p)
    lib.hala_image_morph_dilate(src_p, dst_p, w, h, se_p, sw, sh)
    return dst.reshape(h, w)


def c_skeleton(image):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    src_p, src = _as_uint8_ptr(image.ravel())
    dst = np.empty(w * h, dtype=np.uint8)
    dst_p = dst.ctypes.data_as(c_uint8_p)
    lib.hala_image_morph_skeleton(src_p, dst_p, w, h)
    return dst.reshape(h, w)


# ════════════════════════════════════════════════════════════════
#  Image Features
# ════════════════════════════════════════════════════════════════

def c_harris(image, k=0.04, thresh=0.01, max_pts=1000):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    src_p, src = _as_double_ptr(image.ravel())

    class CKeypoint(ctypes.Structure):
        _fields_ = [("x", ctypes.c_int), ("y", ctypes.c_int),
                     ("response", ctypes.c_float), ("scale", ctypes.c_float),
                     ("orientation", ctypes.c_float)]

    kps = (CKeypoint * max_pts)()
    n = lib.hala_image_feature_harris(src_p, w, h, kps, max_pts,
                                       ctypes.c_double(k), ctypes.c_double(thresh))
    return [(kps[i].x, kps[i].y, kps[i].response) for i in range(n)]


def c_hu_moments(image):
    lib = _get_lib()
    if lib is None:
        return None
    h, w = image.shape[:2]
    src_p, src = _as_double_ptr(image.ravel())
    hu = np.empty(7, dtype=np.float64)
    hu_p = hu.ctypes.data_as(c_double_p)
    lib.hala_image_feature_hu_moments(src_p, w, h, hu_p)
    return hu


# ════════════════════════════════════════════════════════════════
#  Statistics
# ════════════════════════════════════════════════════════════════

def c_normal_pdf(x, mu=0.0, sigma=1.0):
    lib = _get_lib()
    if lib is None:
        return None
    lib.hala_stats_normal_pdf.restype = ctypes.c_double
    return lib.hala_stats_normal_pdf(ctypes.c_double(x), ctypes.c_double(mu), ctypes.c_double(sigma))


def c_normal_cdf(x, mu=0.0, sigma=1.0):
    lib = _get_lib()
    if lib is None:
        return None
    lib.hala_stats_normal_cdf.restype = ctypes.c_double
    return lib.hala_stats_normal_cdf(ctypes.c_double(x), ctypes.c_double(mu), ctypes.c_double(sigma))


def c_linear_regression(x, y):
    lib = _get_lib()
    if lib is None:
        return None
    n = len(x)
    x_p, x_arr = _as_double_ptr(np.asarray(x))
    y_p, y_arr = _as_double_ptr(np.asarray(y))
    slope = ctypes.c_double()
    intercept = ctypes.c_double()
    r_sq = ctypes.c_double()
    lib.hala_stats_linear_regression(x_p, y_p, n,
                                      ctypes.byref(slope), ctypes.byref(intercept), ctypes.byref(r_sq))
    return slope.value, intercept.value, r_sq.value


# ════════════════════════════════════════════════════════════════
#  Machine Learning
# ════════════════════════════════════════════════════════════════

def c_kmeans(X, k=3, max_iter=100):
    lib = _get_lib()
    if lib is None:
        return None
    X = np.ascontiguousarray(X, dtype=np.float64)
    n, d = X.shape
    x_p = X.ctypes.data_as(c_double_p)
    labels = np.empty(n, dtype=np.int32)
    centers = np.empty(k * d, dtype=np.float64)
    lib.hala_ml_kmeans(x_p, labels.ctypes.data_as(c_int_p),
                        centers.ctypes.data_as(c_double_p), n, d, k, max_iter)
    return labels, centers.reshape(k, d)


def c_pca(X, k=2):
    lib = _get_lib()
    if lib is None:
        return None
    X = np.ascontiguousarray(X, dtype=np.float64)
    n, d = X.shape
    x_p = X.ctypes.data_as(c_double_p)
    components = np.empty(k * d, dtype=np.float64)
    explained = np.empty(k, dtype=np.float64)
    lib.hala_ml_pca(x_p, components.ctypes.data_as(c_double_p),
                     explained.ctypes.data_as(c_double_p), n, d, k)
    return components.reshape(k, d), explained


def c_dbscan(X, eps=0.5, min_pts=5):
    lib = _get_lib()
    if lib is None:
        return None
    X = np.ascontiguousarray(X, dtype=np.float64)
    n, d = X.shape
    x_p = X.ctypes.data_as(c_double_p)
    labels = np.empty(n, dtype=np.int32)
    lib.hala_ml_dbscan(x_p, labels.ctypes.data_as(c_int_p), n, d,
                        ctypes.c_double(eps), min_pts)
    return labels


# ════════════════════════════════════════════════════════════════
#  Signal Processing
# ════════════════════════════════════════════════════════════════

def c_hilbert(x):
    lib = _get_lib()
    if lib is None:
        return None
    x = np.ascontiguousarray(x, dtype=np.float64)
    n = len(x)
    env = np.empty(n, dtype=np.float64)
    phase = np.empty(n, dtype=np.float64)
    lib.hala_signal_hilbert(x.ctypes.data_as(c_double_p),
                             env.ctypes.data_as(c_double_p),
                             phase.ctypes.data_as(c_double_p), n)
    return env, phase


def c_peak_detect(x, min_height=0.0, min_distance=1):
    lib = _get_lib()
    if lib is None:
        return None
    x = np.ascontiguousarray(x, dtype=np.float64)
    n = len(x)
    peaks = np.empty(n, dtype=np.int32)
    n_peaks = ctypes.c_int(0)
    lib.hala_signal_peak_detect(x.ctypes.data_as(c_double_p), n,
                                 peaks.ctypes.data_as(c_int_p), ctypes.byref(n_peaks),
                                 ctypes.c_double(min_height), min_distance)
    return peaks[:n_peaks.value].copy()


def c_resample(x, n_out):
    lib = _get_lib()
    if lib is None:
        return None
    x = np.ascontiguousarray(x, dtype=np.float64)
    y = np.empty(n_out, dtype=np.float64)
    lib.hala_signal_resample(x.ctypes.data_as(c_double_p), len(x),
                              y.ctypes.data_as(c_double_p), n_out)
    return y


# ════════════════════════════════════════════════════════════════
#  Deep Learning
# ════════════════════════════════════════════════════════════════

def c_gemm(A, B):
    lib = _get_lib()
    if lib is None:
        return None
    A = np.ascontiguousarray(A, dtype=np.float64)
    B = np.ascontiguousarray(B, dtype=np.float64)
    m, k = A.shape
    _, n = B.shape
    C = np.empty((m, n), dtype=np.float64)
    lib.hala_dl_gemm(A.ctypes.data_as(c_double_p), B.ctypes.data_as(c_double_p),
                      C.ctypes.data_as(c_double_p), m, n, k)
    return C


def c_softmax(x):
    lib = _get_lib()
    if lib is None:
        return None
    x = np.ascontiguousarray(x, dtype=np.float64)
    y = np.empty_like(x)
    lib.hala_dl_softmax(x.ctypes.data_as(c_double_p),
                         y.ctypes.data_as(c_double_p), len(x))
    return y


# ════════════════════════════════════════════════════════════════
#  Geometry
# ════════════════════════════════════════════════════════════════

def c_convex_hull(px, py):
    lib = _get_lib()
    if lib is None:
        return None
    px = np.ascontiguousarray(px, dtype=np.float64)
    py = np.ascontiguousarray(py, dtype=np.float64)
    n = len(px)
    indices = np.empty(n, dtype=np.int32)
    count = ctypes.c_int()
    lib.hala_geom_convex_hull(
        px.ctypes.data_as(c_double_p),
        py.ctypes.data_as(c_double_p),
        n,
        indices.ctypes.data_as(c_int_p),
        ctypes.byref(count),
    )
    return indices[:count.value].copy()


def c_point_in_polygon(px, py, poly_x, poly_y):
    lib = _get_lib()
    if lib is None:
        return None
    poly_x = np.ascontiguousarray(poly_x, dtype=np.float64)
    poly_y = np.ascontiguousarray(poly_y, dtype=np.float64)
    return bool(lib.hala_geom_point_in_polygon(
        ctypes.c_double(px), ctypes.c_double(py),
        poly_x.ctypes.data_as(c_double_p), poly_y.ctypes.data_as(c_double_p),
        len(poly_x)))


def c_line_intersection(x1, y1, x2, y2, x3, y3, x4, y4):
    lib = _get_lib()
    if lib is None:
        return None
    out_x = ctypes.c_double()
    out_y = ctypes.c_double()
    ok = lib.hala_geom_line_intersect(
        ctypes.c_double(x1),
        ctypes.c_double(y1),
        ctypes.c_double(x2),
        ctypes.c_double(y2),
        ctypes.c_double(x3),
        ctypes.c_double(y3),
        ctypes.c_double(x4),
        ctypes.c_double(y4),
        ctypes.byref(out_x),
        ctypes.byref(out_y),
    )
    if not ok:
        return None
    return (out_x.value, out_y.value)


# ════════════════════════════════════════════════════════════════
#  Utility: 检查 C 库是否可用
# ════════════════════════════════════════════════════════════════

def is_available():
    """检查 C 算法库是否已加载"""
    return _get_lib() is not None
