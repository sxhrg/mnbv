"""
HaLa 计算机视觉模块

提供特征检测、目标检测、光流计算和相机标定功能，对标 MATLAB Computer Vision Toolbox。
"""

from hala.cv.features import (
    harris_corners, shi_tomasi_corners, fast_corners,
    detect_blobs, detect_edges,
    hough_lines, hough_circles,
    orb_detect, brief_descriptor,
    match_features, ransac_homography,
    estimate_fundamental_matrix,
)
from hala.cv.detection import (
    template_match, sliding_window, image_pyramid,
    non_max_suppression, compute_iou, selective_search,
    BoundingBox, ObjectTracker, KalmanTracker,
)
from hala.cv.optflow import (
    lucas_kanade, farneback, horn_schunck,
    flow_to_color,
)
from hala.cv.calibration import (
    calibrate_camera, project_points, undistort,
    find_homography, warp_perspective, warp_affine,
    get_perspective_transform, get_affine_transform,
    estimate_rigid_transform, decompose_homography,
)
from hala.cv.tracking import (
    # 滤波器
    KalmanFilter, ExtendedKalmanFilter, UnscentedKalmanFilter, ParticleFilter,
    # 跟踪器
    MeanShiftTracker, LucasKanadeTracker, CorrelationTracker,
    # 多目标跟踪
    MultiObjectTracker, BoundingBox, Track,
)

__all__ = [
    # 特征检测
    "harris_corners", "shi_tomasi_corners", "fast_corners",
    "detect_blobs", "detect_edges",
    "hough_lines", "hough_circles",
    "orb_detect", "brief_descriptor",
    "match_features", "ransac_homography",
    "estimate_fundamental_matrix",
    # 目标检测
    "template_match", "sliding_window", "image_pyramid",
    "non_max_suppression", "compute_iou", "selective_search",
    "BoundingBox", "ObjectTracker", "KalmanTracker",
    # 光流
    "lucas_kanade", "farneback", "horn_schunck",
    "flow_to_color",
    # 相机标定
    "calibrate_camera", "project_points", "undistort",
    "find_homography", "warp_perspective", "warp_affine",
    "get_perspective_transform", "get_affine_transform",
    "estimate_rigid_transform", "decompose_homography",
    # 跟踪 - 滤波器
    "KalmanFilter", "ExtendedKalmanFilter", "UnscentedKalmanFilter", "ParticleFilter",
    # 跟踪 - 跟踪器
    "MeanShiftTracker", "LucasKanadeTracker", "CorrelationTracker",
    # 跟踪 - 多目标跟踪
    "MultiObjectTracker", "BoundingBox", "Track",
]

# ============================================================================
# C-acceleration wrappers
#
# Thin wrappers that attempt the C fast-path first and fall back to the pure
# Python implementation on any failure (library missing, wrong signature, etc.).
#
# Uses hala_image_feature_* functions from hala_algorithms.h.
# ============================================================================

try:
    import ctypes as _ctypes
    import numpy as _np
    from hala._c_bridge import _get_lib

    def _get_c_lib():
        try:
            return _get_lib()
        except Exception:
            return None

    _c_double_p = _ctypes.POINTER(_ctypes.c_double)
    _c_uint8_p = _ctypes.POINTER(_ctypes.c_uint8)

    class _HalaKeypoint(_ctypes.Structure):
        _fields_ = [
            ("x", _ctypes.c_int), ("y", _ctypes.c_int),
            ("response", _ctypes.c_float), ("scale", _ctypes.c_float),
            ("orientation", _ctypes.c_float),
        ]

    # ── C-accelerated: harris_corners ──────────────────────────────────────
    _py_harris_corners = harris_corners

    def _c_harris_corners(image, k=0.04, threshold=1e-5, **kwargs):
        """Harris corner detection with optional C fast-path."""
        lib = _get_c_lib()
        if lib is not None:
            try:
                img = _np.ascontiguousarray(image, dtype=_np.float64)
                if img.ndim == 2:
                    h, w = img.shape
                    max_pts = min(h * w // 4, 10000)
                    kpts = (_HalaKeypoint * max_pts)()
                    n_found = lib.hala_image_feature_harris(
                        img.ctypes.data_as(_c_double_p),
                        _ctypes.c_int(w), _ctypes.c_int(h),
                        kpts, _ctypes.c_int(max_pts),
                        _ctypes.c_double(k), _ctypes.c_double(threshold),
                    )
                    corners = []
                    for i in range(n_found):
                        corners.append((kpts[i].x, kpts[i].y, float(kpts[i].response)))
                    return corners
            except Exception:
                pass
        return _py_harris_corners(image, k=k, threshold=threshold, **kwargs)

    harris_corners = _c_harris_corners

    # ── C-accelerated: fast_corners ────────────────────────────────────────
    _py_fast_corners = fast_corners

    def _c_fast_corners(image, threshold=20.0, **kwargs):
        """FAST corner detection with optional C fast-path."""
        lib = _get_c_lib()
        if lib is not None:
            try:
                img = _np.ascontiguousarray(image, dtype=_np.float64)
                if img.ndim == 2:
                    h, w = img.shape
                    max_pts = min(h * w // 4, 10000)
                    kpts = (_HalaKeypoint * max_pts)()
                    n_found = lib.hala_image_feature_fast(
                        img.ctypes.data_as(_c_double_p),
                        _ctypes.c_int(w), _ctypes.c_int(h),
                        kpts, _ctypes.c_int(max_pts),
                        _ctypes.c_double(threshold),
                    )
                    corners = []
                    for i in range(n_found):
                        corners.append((kpts[i].x, kpts[i].y))
                    return corners
            except Exception:
                pass
        return _py_fast_corners(image, threshold=threshold, **kwargs)

    fast_corners = _c_fast_corners

    # ── C-accelerated: non_max_suppression ─────────────────────────────────
    _py_non_max_suppression = non_max_suppression

    def _c_non_max_suppression(detections, iou_threshold=0.5, **kwargs):
        """NMS - delegates to Python (no direct C equivalent for bbox NMS)."""
        return _py_non_max_suppression(detections, iou_threshold=iou_threshold,
                                        **kwargs)

    non_max_suppression = _c_non_max_suppression

except Exception:
    pass
