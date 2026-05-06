"""HaLa 图像处理 - 区域属性分析

提供连通组件标记、区域属性计算、轮廓查找、Hu 不变矩、
形状匹配等功能的纯 NumPy 实现。
"""
import ctypes as _ctypes
import numpy as np
from typing import Any, Dict, List, Optional, Tuple
from dataclasses import dataclass, field
from collections import deque

from hala.image._surface import get_c_library


# ============================================================
# 区域属性数据类
# ============================================================

@dataclass
class RegionProperties:
    """单个连通区域的属性集合。

    属性:
        label: 区域标签值
        area: 区域面积（像素数）
        centroid: 质心坐标 (row, col)
        bbox: 边界框 (min_row, min_col, max_row, max_col)
        perimeter: 周长
        eccentricity: 离心率，范围 [0, 1)，0 为圆形
        orientation: 主轴方向角（弧度）
        major_axis_length: 长轴长度
        minor_axis_length: 短轴长度
        solidity: 实心度 = 面积 / 凸包面积
        extent: 充实度 = 面积 / 边界框面积
        circularity: 圆形度 = 4*pi*面积 / 周长^2
        moments: 图像矩字典
        hu_moments: Hu 不变矩，形状 (7,)
    """
    label: int = 0
    area: int = 0
    centroid: Tuple[float, float] = (0.0, 0.0)
    bbox: Tuple[int, int, int, int] = (0, 0, 0, 0)
    perimeter: float = 0.0
    eccentricity: float = 0.0
    orientation: float = 0.0
    major_axis_length: float = 0.0
    minor_axis_length: float = 0.0
    solidity: float = 0.0
    extent: float = 0.0
    circularity: float = 0.0
    mean_intensity: Optional[float] = None
    min_intensity: Optional[float] = None
    max_intensity: Optional[float] = None
    moments: Dict = field(default_factory=dict)
    hu_moments: np.ndarray = field(default_factory=lambda: np.zeros(7))


_HALA_MAX_NDIM = 32
_HALA_F32 = 0
_HALA_F64 = 1
_HALA_I32 = 4
_HALA_U8 = 6

_HALA_NATIVE_REGION_API_CONFIGURED = False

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


class _HalaRegionProps(_ctypes.Structure):
    _fields_ = [
        ("label", _ctypes.c_int32),
        ("area", _ctypes.c_int64),
        ("centroid_x", _ctypes.c_double),
        ("centroid_y", _ctypes.c_double),
        ("bbox_x", _ctypes.c_int64),
        ("bbox_y", _ctypes.c_int64),
        ("bbox_w", _ctypes.c_int64),
        ("bbox_h", _ctypes.c_int64),
        ("perimeter", _ctypes.c_double),
        ("circularity", _ctypes.c_double),
        ("mean_intensity", _ctypes.c_double),
        ("min_intensity", _ctypes.c_double),
        ("max_intensity", _ctypes.c_double),
    ]


class _HalaContour(_ctypes.Structure):
    _fields_ = [
        ("points", _ctypes.POINTER(_ctypes.c_double)),
        ("count", _ctypes.c_int32),
        ("is_closed", _ctypes.c_bool),
        ("area", _ctypes.c_double),
        ("perimeter", _ctypes.c_double),
        ("parent", _ctypes.c_int32),
    ]


class _HalaContourSet(_ctypes.Structure):
    _fields_ = [
        ("contours", _ctypes.POINTER(_HalaContour)),
        ("count", _ctypes.c_int32),
        ("capacity", _ctypes.c_int32),
    ]


_HalaArrayPtr = _ctypes.POINTER(_HalaArray)
_HalaRegionPropsPtr = _ctypes.POINTER(_HalaRegionProps)
_HalaContourPtr = _ctypes.POINTER(_HalaContour)
_HalaContourSetPtr = _ctypes.POINTER(_HalaContourSet)


def _configure_native_region_api(lib: Any) -> Any:
    global _HALA_NATIVE_REGION_API_CONFIGURED
    if _HALA_NATIVE_REGION_API_CONFIGURED:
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

    if hasattr(lib, "hala_connected_components"):
        lib.hala_connected_components.argtypes = [
            _HalaArrayPtr,
            _ctypes.c_int32,
            _ctypes.POINTER(_ctypes.c_int32),
        ]
        lib.hala_connected_components.restype = _HalaArrayPtr

    if hasattr(lib, "hala_region_props"):
        lib.hala_region_props.argtypes = [
            _HalaArrayPtr,
            _HalaArrayPtr,
            _ctypes.c_int32,
            _ctypes.POINTER(_ctypes.c_int32),
        ]
        lib.hala_region_props.restype = _HalaRegionPropsPtr

    if hasattr(lib, "hala_region_props_free"):
        lib.hala_region_props_free.argtypes = [_HalaRegionPropsPtr]
        lib.hala_region_props_free.restype = None

    if hasattr(lib, "hala_filter_by_area"):
        lib.hala_filter_by_area.argtypes = [
            _HalaArrayPtr,
            _ctypes.c_int64,
            _ctypes.c_int64,
        ]
        lib.hala_filter_by_area.restype = _HalaArrayPtr

    if hasattr(lib, "hala_fill_holes"):
        lib.hala_fill_holes.argtypes = [_HalaArrayPtr]
        lib.hala_fill_holes.restype = _HalaArrayPtr

    if hasattr(lib, "hala_find_contours"):
        lib.hala_find_contours.argtypes = [_HalaArrayPtr]
        lib.hala_find_contours.restype = _HalaContourSetPtr

    if hasattr(lib, "hala_contour_set_free"):
        lib.hala_contour_set_free.argtypes = [_HalaContourSetPtr]
        lib.hala_contour_set_free.restype = None

    if hasattr(lib, "hala_contour_area"):
        lib.hala_contour_area.argtypes = [_HalaContourPtr]
        lib.hala_contour_area.restype = _ctypes.c_double

    if hasattr(lib, "hala_contour_perimeter"):
        lib.hala_contour_perimeter.argtypes = [_HalaContourPtr]
        lib.hala_contour_perimeter.restype = _ctypes.c_double

    if hasattr(lib, "hala_convex_hull"):
        lib.hala_convex_hull.argtypes = [_HalaContourPtr]
        lib.hala_convex_hull.restype = _HalaContourPtr

    if hasattr(lib, "hala_contour_free"):
        lib.hala_contour_free.argtypes = [_HalaContourPtr]
        lib.hala_contour_free.restype = None

    _HALA_NATIVE_REGION_API_CONFIGURED = True
    return lib


def _get_native_region_lib():
    lib = get_c_library()
    if lib is None:
        return None
    try:
        return _configure_native_region_api(lib)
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


def _native_connected_components(binary_image: np.ndarray, connectivity: int) -> Optional[np.ndarray]:
    lib = _get_native_region_lib()
    if lib is None or not hasattr(lib, "hala_connected_components"):
        return None

    if np.asarray(binary_image).ndim != 2:
        return None

    handles = []
    out_handle = None
    count = _ctypes.c_int32(0)
    try:
        src_handle, _ = _native_array_handle(
            lib,
            np.asarray(binary_image) != 0,
            dtype_code=_HALA_U8,
        )
        handles.append(src_handle)
        out_handle = lib.hala_connected_components(
            src_handle,
            _ctypes.c_int32(int(connectivity)),
            _ctypes.byref(count),
        )
        if not out_handle:
            return None
        return np.asarray(_native_array_to_numpy(out_handle), dtype=np.int32)
    except Exception:
        return None
    finally:
        if out_handle:
            lib.hala_array_decref(out_handle)
        for handle in reversed(handles):
            lib.hala_array_decref(handle)


def _native_region_summary(
    label_image_arr: np.ndarray,
    intensity_image: Optional[np.ndarray],
) -> Optional[Dict[int, Dict[str, object]]]:
    lib = _get_native_region_lib()
    if lib is None:
        return None
    if not hasattr(lib, "hala_region_props") or not hasattr(lib, "hala_region_props_free"):
        return None

    labels = np.asarray(label_image_arr)
    if labels.ndim != 2 or labels.size == 0:
        return {}

    intensity = None
    if intensity_image is not None:
        intensity = np.asarray(intensity_image)
        if intensity.shape != labels.shape:
            return None

    max_label = int(np.max(labels))
    if max_label <= 0:
        return {}

    handles = []
    props_ptr = None
    count = _ctypes.c_int32(0)
    try:
        label_handle, _ = _native_array_handle(lib, labels, dtype_code=_HALA_I32)
        handles.append(label_handle)

        intensity_handle = _HalaArrayPtr()
        if intensity is not None:
            intensity_handle, _ = _native_array_handle(lib, intensity, dtype_code=_HALA_F64)
            handles.append(intensity_handle)

        props_ptr = lib.hala_region_props(
            label_handle,
            intensity_handle,
            _ctypes.c_int32(max_label),
            _ctypes.byref(count),
        )
        if not props_ptr:
            return None

        summary: Dict[int, Dict[str, object]] = {}
        for index in range(int(count.value)):
            item = props_ptr[index]
            if int(item.area) <= 0:
                continue
            summary[int(item.label)] = {
                "area": int(item.area),
                "centroid": (float(item.centroid_y), float(item.centroid_x)),
                "bbox": (
                    int(item.bbox_y),
                    int(item.bbox_x),
                    int(item.bbox_y + item.bbox_h),
                    int(item.bbox_x + item.bbox_w),
                ),
                "perimeter": float(item.perimeter),
                "circularity": float(item.circularity),
                "mean_intensity": float(item.mean_intensity),
                "min_intensity": float(item.min_intensity),
                "max_intensity": float(item.max_intensity),
            }
        return summary
    except Exception:
        return None
    finally:
        if props_ptr:
            lib.hala_region_props_free(props_ptr)
        for handle in reversed(handles):
            lib.hala_array_decref(handle)


def _native_filter_by_area(
    label_image_arr: np.ndarray,
    min_area: int,
    max_area: int,
) -> Optional[np.ndarray]:
    lib = _get_native_region_lib()
    if lib is None or not hasattr(lib, "hala_filter_by_area"):
        return None

    labels = np.asarray(label_image_arr)
    if labels.ndim != 2:
        return None

    src_handle = None
    out_handle = None
    try:
        src_handle, _ = _native_array_handle(lib, labels, dtype_code=_HALA_I32)
        out_handle = lib.hala_filter_by_area(
            src_handle,
            _ctypes.c_int64(int(min_area)),
            _ctypes.c_int64(int(max_area)),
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


def _native_fill_holes(binary_image: np.ndarray) -> Optional[np.ndarray]:
    lib = _get_native_region_lib()
    if lib is None or not hasattr(lib, "hala_fill_holes"):
        return None

    image = np.asarray(binary_image)
    if image.ndim != 2:
        return None

    src_handle = None
    out_handle = None
    try:
        src_handle, _ = _native_array_handle(lib, image != 0, dtype_code=_HALA_U8)
        out_handle = lib.hala_fill_holes(src_handle)
        if not out_handle:
            return None
        return np.asarray(_native_array_to_numpy(out_handle), dtype=np.float64)
    except Exception:
        return None
    finally:
        if out_handle:
            lib.hala_array_decref(out_handle)
        if src_handle:
            lib.hala_array_decref(src_handle)


def _native_contour_points(points_ptr, count: int) -> np.ndarray:
    if not points_ptr or count <= 0:
        return np.zeros((0, 2), dtype=np.float64)

    raw = _ctypes.string_at(points_ptr, int(count) * 2 * _ctypes.sizeof(_ctypes.c_double))
    xy = np.frombuffer(raw, dtype=np.float64, count=int(count) * 2).copy().reshape(int(count), 2)
    return xy[:, [1, 0]]


def _native_contour_handle(contour: np.ndarray) -> Tuple[_HalaContour, np.ndarray]:
    coords = np.asarray(contour, dtype=np.float64)
    if coords.ndim != 2 or coords.shape[1] != 2:
        raise ValueError(f"contour must have shape (N, 2), got {coords.shape}")

    native_points = np.ascontiguousarray(np.column_stack((coords[:, 1], coords[:, 0])), dtype=np.float64)
    native_contour = _HalaContour()
    native_contour.points = native_points.ctypes.data_as(_ctypes.POINTER(_ctypes.c_double))
    native_contour.count = int(native_points.shape[0])
    native_contour.is_closed = bool(native_points.shape[0] >= 3)
    native_contour.area = 0.0
    native_contour.perimeter = 0.0
    native_contour.parent = -1
    return native_contour, native_points


def _native_find_contours(binary_image: np.ndarray) -> Optional[List[np.ndarray]]:
    lib = _get_native_region_lib()
    if lib is None or not hasattr(lib, "hala_find_contours") or not hasattr(lib, "hala_contour_set_free"):
        return None

    image = np.asarray(binary_image)
    if image.ndim != 2:
        return None

    src_handle = None
    contour_set = None
    try:
        src_handle, _ = _native_array_handle(lib, image != 0, dtype_code=_HALA_U8)
        contour_set = lib.hala_find_contours(src_handle)
        if not contour_set:
            return []
        items = contour_set.contents
        contours = []
        for index in range(int(items.count)):
            native = items.contours[index]
            contour = _native_contour_points(native.points, int(native.count))
            if contour.size:
                contours.append(contour)
        return contours
    except Exception:
        return None
    finally:
        if contour_set:
            lib.hala_contour_set_free(contour_set)
        if src_handle:
            lib.hala_array_decref(src_handle)


def _native_contour_area(contour: np.ndarray) -> Optional[float]:
    lib = _get_native_region_lib()
    if lib is None or not hasattr(lib, "hala_contour_area"):
        return None

    try:
        native_contour, _ = _native_contour_handle(contour)
        return float(lib.hala_contour_area(_ctypes.byref(native_contour)))
    except Exception:
        return None


def _native_contour_perimeter(contour: np.ndarray) -> Optional[float]:
    lib = _get_native_region_lib()
    if lib is None or not hasattr(lib, "hala_contour_perimeter"):
        return None

    try:
        native_contour, _ = _native_contour_handle(contour)
        return float(lib.hala_contour_perimeter(_ctypes.byref(native_contour)))
    except Exception:
        return None


def _native_convex_hull_area(points: np.ndarray) -> Optional[float]:
    lib = _get_native_region_lib()
    if lib is None or not hasattr(lib, "hala_convex_hull") or not hasattr(lib, "hala_contour_free"):
        return None

    hull_ptr = None
    try:
        native_contour, _ = _native_contour_handle(points)
        hull_ptr = lib.hala_convex_hull(_ctypes.byref(native_contour))
        if not hull_ptr:
            return None
        hull = hull_ptr.contents
        area = float(hull.area)
        if not np.isfinite(area) and hasattr(lib, "hala_contour_area"):
            area = float(lib.hala_contour_area(hull_ptr))
        return area
    except Exception:
        return None
    finally:
        if hull_ptr:
            lib.hala_contour_free(hull_ptr)


# ============================================================
# 连通组件标记
# ============================================================

def label_image(binary_image: np.ndarray) -> np.ndarray:
    """连通组件标记（BFS 广度优先搜索）。

    使用 4-连通 BFS 算法对二值图像中的连通区域进行标记，
    每个连通区域分配一个唯一的正整数标签。

    参数:
        binary_image: 二值图像，非零像素为前景

    返回:
        标记图像，背景为 0，各连通区域为 1, 2, 3, ...
    """
    native = _native_connected_components(binary_image, connectivity=4)
    if native is not None:
        return native

    h, w = binary_image.shape
    labels = np.zeros((h, w), dtype=np.int32)
    current_label = 0

    # 4-连通邻域偏移
    neighbors = [(-1, 0), (1, 0), (0, -1), (0, 1)]

    for i in range(h):
        for j in range(w):
            # 找到未标记的前景像素
            if binary_image[i, j] != 0 and labels[i, j] == 0:
                current_label += 1
                # BFS 标记整个连通区域
                queue = deque()
                queue.append((i, j))
                labels[i, j] = current_label

                while queue:
                    r, c = queue.popleft()
                    for dr, dc in neighbors:
                        nr, nc = r + dr, c + dc
                        if (0 <= nr < h and 0 <= nc < w
                                and binary_image[nr, nc] != 0
                                and labels[nr, nc] == 0):
                            labels[nr, nc] = current_label
                            queue.append((nr, nc))

    return labels


# ============================================================
# 图像矩计算
# ============================================================

def _compute_moments(region_mask: np.ndarray) -> Dict:
    """计算二值区域的图像矩。

    计算空间矩 (m_pq)、中心矩 (mu_pq) 和归一化中心矩 (nu_pq)。

    参数:
        region_mask: 二值区域掩码

    返回:
        包含各阶矩的字典
    """
    rows, cols = np.where(region_mask > 0)
    if len(rows) == 0:
        return {}

    rows = rows.astype(np.float64)
    cols = cols.astype(np.float64)

    # 零阶矩（面积）
    m00 = float(len(rows))

    # 一阶矩
    m10 = np.sum(rows)
    m01 = np.sum(cols)

    # 质心
    cx = m10 / m00  # 行方向质心
    cy = m01 / m00  # 列方向质心

    # 二阶空间矩
    m20 = np.sum(rows ** 2)
    m02 = np.sum(cols ** 2)
    m11 = np.sum(rows * cols)

    # 三阶空间矩
    m30 = np.sum(rows ** 3)
    m03 = np.sum(cols ** 3)
    m21 = np.sum(rows ** 2 * cols)
    m12 = np.sum(rows * cols ** 2)

    # 中心矩
    mu00 = m00
    mu10 = 0.0
    mu01 = 0.0
    mu20 = m20 - cx * m10
    mu02 = m02 - cy * m01
    mu11 = m11 - cy * m10
    mu30 = m30 - 3 * cx * m20 + 2 * cx ** 2 * m10
    mu03 = m03 - 3 * cy * m02 + 2 * cy ** 2 * m01
    mu21 = m21 - 2 * cx * m11 - cy * m20 + 2 * cx ** 2 * m01
    mu12 = m12 - 2 * cy * m11 - cx * m02 + 2 * cy ** 2 * m10

    # 归一化中心矩 nu_pq = mu_pq / mu00^((p+q)/2 + 1)
    moments = {
        'm00': m00, 'm10': m10, 'm01': m01,
        'm20': m20, 'm02': m02, 'm11': m11,
        'm30': m30, 'm03': m03, 'm21': m21, 'm12': m12,
        'mu00': mu00, 'mu10': mu10, 'mu01': mu01,
        'mu20': mu20, 'mu02': mu02, 'mu11': mu11,
        'mu30': mu30, 'mu03': mu03, 'mu21': mu21, 'mu12': mu12,
        'centroid_row': cx, 'centroid_col': cy,
    }

    # 归一化中心矩
    if mu00 > 0:
        for p, q in [(2, 0), (0, 2), (1, 1), (3, 0), (0, 3), (2, 1), (1, 2)]:
            gamma = (p + q) / 2.0 + 1.0
            key_mu = f'mu{p}{q}'
            key_nu = f'nu{p}{q}'
            moments[key_nu] = moments[key_mu] / (mu00 ** gamma)

    return moments


def _compute_hu_moments(moments: Dict) -> np.ndarray:
    """计算 Hu 不变矩。

    Hu 不变矩对平移、旋转和缩放具有不变性，
    常用于形状识别和匹配。

    参数:
        moments: 由 _compute_moments 返回的矩字典

    返回:
        7 个 Hu 不变矩，形状 (7,)
    """
    hu = np.zeros(7)

    # 获取归一化中心矩
    nu20 = moments.get('nu20', 0.0)
    nu02 = moments.get('nu02', 0.0)
    nu11 = moments.get('nu11', 0.0)
    nu30 = moments.get('nu30', 0.0)
    nu03 = moments.get('nu03', 0.0)
    nu21 = moments.get('nu21', 0.0)
    nu12 = moments.get('nu12', 0.0)

    # Hu 不变矩公式
    # h1 = nu20 + nu02
    hu[0] = nu20 + nu02

    # h2 = (nu20 - nu02)^2 + 4*nu11^2
    hu[1] = (nu20 - nu02) ** 2 + 4.0 * nu11 ** 2

    # h3 = (nu30 - 3*nu12)^2 + (3*nu21 - nu03)^2
    hu[2] = (nu30 - 3.0 * nu12) ** 2 + (3.0 * nu21 - nu03) ** 2

    # h4 = (nu30 + nu12)^2 + (nu21 + nu03)^2
    hu[3] = (nu30 + nu12) ** 2 + (nu21 + nu03) ** 2

    # h5
    hu[4] = ((nu30 - 3.0 * nu12) * (nu30 + nu12)
             * ((nu30 + nu12) ** 2 - 3.0 * (nu21 + nu03) ** 2)
             + (3.0 * nu21 - nu03) * (nu21 + nu03)
             * (3.0 * (nu30 + nu12) ** 2 - (nu21 + nu03) ** 2))

    # h6
    hu[5] = ((nu20 - nu02)
             * ((nu30 + nu12) ** 2 - (nu21 + nu03) ** 2)
             + 4.0 * nu11 * (nu30 + nu12) * (nu21 + nu03))

    # h7（具有反射不变性的符号）
    hu[6] = ((3.0 * nu21 - nu03) * (nu30 + nu12)
             * ((nu30 + nu12) ** 2 - 3.0 * (nu21 + nu03) ** 2)
             - (nu30 - 3.0 * nu12) * (nu21 + nu03)
             * (3.0 * (nu30 + nu12) ** 2 - (nu21 + nu03) ** 2))

    return hu


# ============================================================
# 周长和离心率
# ============================================================

def _compute_perimeter(region_mask: np.ndarray) -> float:
    """计算区域的周长。

    通过检测边界像素（至少有一个 4-连通邻居为背景）来计算周长。
    对角线邻居贡献 sqrt(2) 的距离。

    参数:
        region_mask: 二值区域掩码

    返回:
        周长值
    """
    h, w = region_mask.shape
    perimeter = 0.0

    # 填充边界以简化边界检查
    padded = np.pad(region_mask, 1, mode='constant', constant_values=0)

    for i in range(1, h + 1):
        for j in range(1, w + 1):
            if padded[i, j] > 0:
                # 检查 4-连通邻居是否有背景像素
                is_boundary = (padded[i - 1, j] == 0 or padded[i + 1, j] == 0
                               or padded[i, j - 1] == 0 or padded[i, j + 1] == 0)
                if is_boundary:
                    perimeter += 1.0

    return perimeter


def _compute_eccentricity(moments: Dict) -> float:
    """计算区域的离心率。

    基于中心矩计算等效椭圆的离心率。
    离心率为 0 表示圆形，接近 1 表示细长形状。

    参数:
        moments: 矩字典

    返回:
        离心率值，范围 [0, 1)
    """
    mu20 = moments.get('mu20', 0.0)
    mu02 = moments.get('mu02', 0.0)
    mu11 = moments.get('mu11', 0.0)
    mu00 = moments.get('mu00', 1.0)

    # 协方差矩阵的特征值
    a = mu20 / mu00
    b = mu11 / mu00
    c = mu02 / mu00

    # 特征值
    delta = np.sqrt(max((a - c) ** 2 + 4.0 * b ** 2, 0.0))
    lambda1 = (a + c + delta) / 2.0
    lambda2 = (a + c - delta) / 2.0

    # 确保 lambda1 >= lambda2 > 0
    lambda1 = max(lambda1, 1e-10)
    lambda2 = max(lambda2, 0.0)

    if lambda1 <= 0:
        return 0.0

    eccentricity = np.sqrt(1.0 - lambda2 / lambda1)
    return min(eccentricity, 1.0)


# ============================================================
# 轮廓查找
# ============================================================

def find_contours(binary_image: np.ndarray) -> List[np.ndarray]:
    """轮廓查找（边界跟踪算法）。

    使用 Moore 邻域跟踪算法查找二值图像中所有连通区域的外轮廓。

    参数:
        binary_image: 二值图像，非零为前景

    返回:
        轮廓列表，每个轮廓是 (N, 2) 的数组，列为 (row, col)
    """
    image = np.asarray(binary_image)

    native = _native_find_contours(image)
    if native is not None:
        return native

    h, w = image.shape
    visited = np.zeros((h, w), dtype=bool)
    contours = []

    # Moore 邻域（8-连通），按顺时针排列
    # 从正上方开始: 上、右上、右、右下、下、左下、左、左上
    directions = [(-1, 0), (-1, 1), (0, 1), (1, 1),
                  (1, 0), (1, -1), (0, -1), (-1, -1)]

    for i in range(h):
        for j in range(w):
            if image[i, j] != 0 and not visited[i, j]:
                # 检查是否为边界像素（左侧为背景或边界）
                if j == 0 or image[i, j - 1] == 0:
                    contour = _trace_contour(image, i, j, directions)
                    if len(contour) > 0:
                        contours.append(np.array(contour, dtype=np.float64))
                        for r, c in contour:
                            visited[r, c] = True

    return contours


def _trace_contour(binary_image: np.ndarray, start_r: int, start_c: int,
                   directions: list) -> List[Tuple[int, int]]:
    """跟踪单个轮廓。

    从起始点开始，使用 Moore 邻域跟踪算法沿边界行走。

    参数:
        binary_image: 二值图像
        start_r, start_c: 起始像素坐标
        directions: 8-连通方向列表

    返回:
        轮廓点列表 [(row, col), ...]
    """
    h, w = binary_image.shape
    contour = [(start_r, start_c)]

    # 初始搜索方向：从左侧开始（方向索引 6）
    dir_idx = 6
    cr, cc = start_r, start_c

    max_steps = h * w  # 防止无限循环
    for _ in range(max_steps):
        # 从上一个背景像素的方向开始搜索
        found = False
        # 从 (dir_idx + 1) % 8 开始顺时针搜索
        start_dir = (dir_idx + 5) % 8  # 回退到前一个背景方向

        for k in range(8):
            d = (start_dir + k) % 8
            nr = cr + directions[d][0]
            nc = cc + directions[d][1]

            if 0 <= nr < h and 0 <= nc < w and binary_image[nr, nc] != 0:
                # 找到下一个边界像素
                if nr == start_r and nc == start_c and len(contour) > 2:
                    # 回到起点，轮廓闭合
                    return contour

                contour.append((nr, nc))
                cr, cc = nr, nc
                dir_idx = d
                found = True
                break

        if not found:
            # 孤立像素
            break

    return contour


# ============================================================
# 轮廓几何计算
# ============================================================

def contour_area(contour: np.ndarray) -> float:
    """使用 Shoelace 公式计算轮廓围成的面积。

    参数:
        contour: 轮廓点数组，形状 (N, 2)，列为 (row, col)

    返回:
        面积值（取绝对值）
    """
    points = np.asarray(contour)
    native = _native_contour_area(points)
    if native is not None:
        return native

    n = len(points)
    if n < 3:
        return 0.0

    # Shoelace 公式: A = 0.5 * |sum(x_i * y_{i+1} - x_{i+1} * y_i)|
    rows = points[:, 0].astype(np.float64)
    cols = points[:, 1].astype(np.float64)

    area = 0.0
    for i in range(n):
        j = (i + 1) % n
        area += rows[i] * cols[j]
        area -= rows[j] * cols[i]

    return abs(area) / 2.0


def contour_perimeter(contour: np.ndarray) -> float:
    """计算轮廓的周长。

    累加相邻轮廓点之间的欧氏距离。

    参数:
        contour: 轮廓点数组，形状 (N, 2)

    返回:
        周长值
    """
    points = np.asarray(contour)
    native = _native_contour_perimeter(points)
    if native is not None:
        return native

    n = len(points)
    if n < 2:
        return 0.0

    perimeter = 0.0
    for i in range(n):
        j = (i + 1) % n
        dr = points[j, 0] - points[i, 0]
        dc = points[j, 1] - points[i, 1]
        perimeter += np.sqrt(dr ** 2 + dc ** 2)

    return perimeter


def filter_by_area(
    label_image_arr: np.ndarray,
    min_area: int = 0,
    max_area: Optional[int] = None,
) -> np.ndarray:
    """按面积过滤标记区域并保留符合范围的标签。

    参数:
        label_image_arr: 标记图像，背景为 0
        min_area: 最小保留面积（含）
        max_area: 最大保留面积（含）；为空时表示不限制上界

    返回:
        过滤后的标记图像，不满足面积约束的区域被清零
    """
    labels = np.asarray(label_image_arr)
    if labels.ndim != 2:
        raise ValueError("label_image_arr must be a 2D label image")

    min_area_value = int(min_area)
    if min_area_value < 0:
        raise ValueError("min_area must be non-negative")

    positive = labels > 0
    if not np.any(positive):
        return np.zeros(labels.shape, dtype=np.int32)

    upper_bound = int(np.count_nonzero(positive)) if max_area is None else int(max_area)
    if upper_bound < min_area_value:
        raise ValueError("max_area must be greater than or equal to min_area")

    native = _native_filter_by_area(labels, min_area_value, upper_bound)
    if native is not None:
        return native

    flat_labels = np.asarray(labels, dtype=np.int64).ravel()
    positive_mask = flat_labels > 0
    max_label = int(flat_labels[positive_mask].max())
    areas = np.bincount(flat_labels[positive_mask], minlength=max_label + 1)
    keep = np.zeros(max_label + 1, dtype=bool)
    keep[1:] = (areas[1:] >= min_area_value) & (areas[1:] <= upper_bound)

    filtered_flat = np.zeros(flat_labels.shape, dtype=np.int32)
    keep_mask = np.zeros(flat_labels.shape, dtype=bool)
    keep_mask[positive_mask] = keep[flat_labels[positive_mask]]
    filtered_flat[keep_mask] = flat_labels[keep_mask].astype(np.int32, copy=False)
    return filtered_flat.reshape(labels.shape)


def convex_hull_area(points: np.ndarray) -> float:
    """计算点集凸包的面积。

    使用 Graham 扫描算法求凸包，再用 Shoelace 公式计算面积。

    参数:
        points: 点集，形状 (N, 2)

    返回:
        凸包面积
    """
    point_array = np.asarray(points)
    native = _native_convex_hull_area(point_array)
    if native is not None:
        return native

    n = len(point_array)
    if n < 3:
        return 0.0

    pts = point_array.astype(np.float64)

    # Graham 扫描算法
    # 1. 找到最低点（y 最小，x 最小）
    start_idx = 0
    for i in range(1, n):
        if (pts[i, 0] < pts[start_idx, 0] or
                (pts[i, 0] == pts[start_idx, 0] and pts[i, 1] < pts[start_idx, 1])):
            start_idx = i

    # 将起始点放到第一个位置
    pts[[0, start_idx]] = pts[[start_idx, 0]]
    pivot = pts[0].copy()

    # 2. 按极角排序
    def polar_angle(p):
        return np.arctan2(p[1] - pivot[1], p[0] - pivot[0])

    angles = np.array([polar_angle(pts[i]) for i in range(1, n)])
    sorted_indices = np.argsort(angles)
    sorted_pts = np.vstack([pivot, pts[1:][sorted_indices]])

    # 3. Graham 扫描
    def cross(o, a, b):
        """叉积: (a - o) x (b - o)"""
        return ((a[0] - o[0]) * (b[1] - o[1])
                - (a[1] - o[1]) * (b[0] - o[0]))

    hull = []
    for p in sorted_pts:
        while len(hull) >= 2 and cross(hull[-2], hull[-1], p) <= 0:
            hull.pop()
        hull.append(p)

    # 4. 用 Shoelace 公式计算凸包面积
    hull = np.array(hull)
    return contour_area(hull)


# ============================================================
# 形状匹配
# ============================================================

def match_shapes(hu1: np.ndarray, hu2: np.ndarray,
                 method: int = 1) -> float:
    """基于 Hu 不变矩的形状匹配。

    比较两组 Hu 不变矩的相似度，值越小表示形状越相似。

    参数:
        hu1: 第一个形状的 Hu 矩，形状 (7,)
        hu2: 第二个形状的 Hu 矩，形状 (7,)
        method: 匹配方法
                1 - sum(|1/A_i - 1/B_i|)
                2 - sum(|A_i - B_i|)
                3 - max(|A_i - B_i| / |A_i|)

    返回:
        匹配距离值，越小越相似
    """
    # 对 Hu 矩取对数以处理数量级差异
    eps = 1e-300
    sign1 = np.sign(hu1)
    sign2 = np.sign(hu2)
    log_hu1 = sign1 * np.log10(np.abs(hu1) + eps)
    log_hu2 = sign2 * np.log10(np.abs(hu2) + eps)

    if method == 1:
        # 方法1: 倒数差的绝对值之和
        result = 0.0
        for i in range(7):
            a = log_hu1[i]
            b = log_hu2[i]
            if abs(a) > eps and abs(b) > eps:
                result += abs(1.0 / a - 1.0 / b)
        return result

    elif method == 2:
        # 方法2: 差的绝对值之和
        return float(np.sum(np.abs(log_hu1 - log_hu2)))

    elif method == 3:
        # 方法3: 相对差的最大值
        result = 0.0
        for i in range(7):
            a = log_hu1[i]
            b = log_hu2[i]
            if abs(a) > eps:
                result = max(result, abs(a - b) / abs(a))
        return result

    else:
        raise ValueError(f"未知匹配方法: {method}，请使用 1, 2 或 3")


# ============================================================
# 区域属性计算主函数
# ============================================================

def regionprops(label_image_arr: np.ndarray,
                intensity_image: Optional[np.ndarray] = None) -> List[RegionProperties]:
    """计算标记图像中每个区域的属性。

    对标记图像中的每个连通区域计算面积、质心、边界框、
    周长、离心率、方向、Hu 矩等几何和统计属性。

    参数:
        label_image_arr: 标记图像，背景为 0，各区域为正整数
        intensity_image: 可选的灰度强度图像，用于计算强度相关属性

    返回:
        RegionProperties 对象列表，每个区域一个

    示例:
        >>> labels = label_image(binary)
        >>> props = regionprops(labels)
        >>> for p in props:
        ...     print(f"区域 {p.label}: 面积={p.area}, 质心={p.centroid}")
    """
    unique_labels = np.unique(label_image_arr)
    # 排除背景标签 0
    unique_labels = unique_labels[unique_labels > 0]

    properties_list = []

    for lbl in unique_labels:
        # 提取当前区域的掩码
        mask = (label_image_arr == lbl).astype(np.uint8)
        rows, cols = np.where(mask > 0)

        if len(rows) == 0:
            continue

        # 基本属性
        area = len(rows)
        min_row, max_row = int(rows.min()), int(rows.max())
        min_col, max_col = int(cols.min()), int(cols.max())
        bbox = (min_row, min_col, max_row + 1, max_col + 1)

        # 计算矩
        moments = _compute_moments(mask)
        centroid = (moments.get('centroid_row', 0.0),
                    moments.get('centroid_col', 0.0))

        # 计算 Hu 不变矩
        hu = _compute_hu_moments(moments)

        # 计算周长
        perimeter = _compute_perimeter(mask)

        # 计算离心率
        eccentricity = _compute_eccentricity(moments)

        # 计算方向角（主轴方向）
        mu20 = moments.get('mu20', 0.0)
        mu02 = moments.get('mu02', 0.0)
        mu11 = moments.get('mu11', 0.0)
        orientation = 0.5 * np.arctan2(2.0 * mu11, mu20 - mu02)

        # 计算主轴和短轴长度
        mu00 = moments.get('mu00', 1.0)
        a = mu20 / mu00
        b = mu11 / mu00
        c = mu02 / mu00
        delta = np.sqrt(max((a - c) ** 2 + 4.0 * b ** 2, 0.0))
        lambda1 = max((a + c + delta) / 2.0, 0.0)
        lambda2 = max((a + c - delta) / 2.0, 0.0)
        major_axis_length = 4.0 * np.sqrt(max(lambda1, 0.0))
        minor_axis_length = 4.0 * np.sqrt(max(lambda2, 0.0))

        # 计算充实度 (extent)
        bbox_area = (max_row - min_row + 1) * (max_col - min_col + 1)
        extent = area / bbox_area if bbox_area > 0 else 0.0

        # 计算实心度 (solidity)
        region_points = np.column_stack((rows, cols))
        hull_area_val = convex_hull_area(region_points)
        solidity = area / hull_area_val if hull_area_val > 0 else 0.0

        # 计算圆形度 (circularity)
        if perimeter > 0:
            circularity = 4.0 * np.pi * area / (perimeter ** 2)
        else:
            circularity = 0.0

        # 构建属性对象
        props = RegionProperties(
            label=int(lbl),
            area=area,
            centroid=centroid,
            bbox=bbox,
            perimeter=perimeter,
            eccentricity=eccentricity,
            orientation=orientation,
            major_axis_length=major_axis_length,
            minor_axis_length=minor_axis_length,
            solidity=solidity,
            extent=extent,
            circularity=circularity,
            moments=moments,
            hu_moments=hu,
        )
        properties_list.append(props)

    return properties_list


_python_regionprops = regionprops


def regionprops(label_image_arr: np.ndarray,
                intensity_image: Optional[np.ndarray] = None) -> List[RegionProperties]:
    label_values = np.asarray(label_image_arr)
    native_summary = _native_region_summary(label_values, intensity_image)
    if native_summary is None:
        return _python_regionprops(label_values, intensity_image=intensity_image)

    unique_labels = np.unique(label_values)
    unique_labels = unique_labels[unique_labels > 0]

    properties_list: List[RegionProperties] = []
    for lbl in unique_labels:
        native_props = native_summary.get(int(lbl))
        mask = (label_values == lbl).astype(np.uint8)
        rows, cols = np.where(mask > 0)

        if len(rows) == 0:
            continue

        if native_props is not None:
            area = int(native_props["area"])
            bbox = native_props["bbox"]
            perimeter = float(native_props["perimeter"])
            circularity = float(native_props["circularity"])
            centroid = native_props["centroid"]
        else:
            area = len(rows)
            min_row, max_row = int(rows.min()), int(rows.max())
            min_col, max_col = int(cols.min()), int(cols.max())
            bbox = (min_row, min_col, max_row + 1, max_col + 1)
            perimeter = _compute_perimeter(mask)
            circularity = 4.0 * np.pi * area / (perimeter ** 2) if perimeter > 0 else 0.0
            moments_seed = _compute_moments(mask)
            centroid = (
                moments_seed.get("centroid_row", 0.0),
                moments_seed.get("centroid_col", 0.0),
            )

        moments = _compute_moments(mask)
        hu = _compute_hu_moments(moments)
        eccentricity = _compute_eccentricity(moments)

        mu20 = moments.get("mu20", 0.0)
        mu02 = moments.get("mu02", 0.0)
        mu11 = moments.get("mu11", 0.0)
        orientation = 0.5 * np.arctan2(2.0 * mu11, mu20 - mu02)

        mu00 = moments.get("mu00", 1.0)
        a = mu20 / mu00
        b = mu11 / mu00
        c = mu02 / mu00
        delta = np.sqrt(max((a - c) ** 2 + 4.0 * b ** 2, 0.0))
        lambda1 = max((a + c + delta) / 2.0, 0.0)
        lambda2 = max((a + c - delta) / 2.0, 0.0)
        major_axis_length = 4.0 * np.sqrt(max(lambda1, 0.0))
        minor_axis_length = 4.0 * np.sqrt(max(lambda2, 0.0))

        min_row, min_col, max_row, max_col = bbox
        bbox_area = (max_row - min_row) * (max_col - min_col)
        extent = area / bbox_area if bbox_area > 0 else 0.0

        region_points = np.column_stack((rows, cols))
        hull_area_val = convex_hull_area(region_points)
        solidity = area / hull_area_val if hull_area_val > 0 else 0.0

        properties_list.append(
            RegionProperties(
                label=int(lbl),
                area=area,
                centroid=centroid,
                bbox=bbox,
                perimeter=perimeter,
                eccentricity=eccentricity,
                orientation=orientation,
                major_axis_length=major_axis_length,
                minor_axis_length=minor_axis_length,
                solidity=solidity,
                extent=extent,
                circularity=circularity,
                moments=moments,
                hu_moments=hu,
            )
        )

    return properties_list
