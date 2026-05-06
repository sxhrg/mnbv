"""
HaLa 图像处理 - 几何变换

提供图像缩放、旋转、裁剪、仿射变换、透视变换等功能。
所有实现仅依赖 numpy，从零实现插值与坐标映射。
"""

import ctypes as _ctypes

import numpy as np
from typing import Any, Union, Tuple, Optional

from hala.image._surface import get_c_library


_HALA_MAX_NDIM = 32
_HALA_F64 = 1

_HALA_INTERP_NEAREST = 0
_HALA_INTERP_BILINEAR = 1
_HALA_INTERP_BICUBIC = 2

_HALA_BORDER_ZERO = 0
_HALA_BORDER_CLAMP = 1
_HALA_BORDER_REFLECT = 2
_HALA_BORDER_WRAP = 3
_HALA_BORDER_CONSTANT = 4

_HALA_NATIVE_TRANSFORM_API_CONFIGURED = False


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


def _configure_native_transform_api(lib: Any) -> Any:
    global _HALA_NATIVE_TRANSFORM_API_CONFIGURED
    if _HALA_NATIVE_TRANSFORM_API_CONFIGURED:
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

    if hasattr(lib, "hala_image_resize"):
        lib.hala_image_resize.argtypes = [
            _HalaArrayPtr,
            _ctypes.c_int64,
            _ctypes.c_int64,
            _ctypes.c_int32,
        ]
        lib.hala_image_resize.restype = _HalaArrayPtr

    if hasattr(lib, "hala_image_resize_scale"):
        lib.hala_image_resize_scale.argtypes = [
            _HalaArrayPtr,
            _ctypes.c_double,
            _ctypes.c_double,
            _ctypes.c_int32,
        ]
        lib.hala_image_resize_scale.restype = _HalaArrayPtr

    if hasattr(lib, "hala_image_flip_h"):
        lib.hala_image_flip_h.argtypes = [_HalaArrayPtr]
        lib.hala_image_flip_h.restype = _HalaArrayPtr

    if hasattr(lib, "hala_image_flip_v"):
        lib.hala_image_flip_v.argtypes = [_HalaArrayPtr]
        lib.hala_image_flip_v.restype = _HalaArrayPtr

    if hasattr(lib, "hala_image_crop"):
        lib.hala_image_crop.argtypes = [
            _HalaArrayPtr,
            _ctypes.c_int64,
            _ctypes.c_int64,
            _ctypes.c_int64,
            _ctypes.c_int64,
        ]
        lib.hala_image_crop.restype = _HalaArrayPtr

    if hasattr(lib, "hala_image_pad"):
        lib.hala_image_pad.argtypes = [
            _HalaArrayPtr,
            _ctypes.c_int64,
            _ctypes.c_int64,
            _ctypes.c_int64,
            _ctypes.c_int64,
            _ctypes.c_int32,
            _ctypes.c_double,
        ]
        lib.hala_image_pad.restype = _HalaArrayPtr

    _HALA_NATIVE_TRANSFORM_API_CONFIGURED = True
    return lib


def _get_native_transform_lib():
    lib = get_c_library()
    if lib is None:
        return None
    try:
        return _configure_native_transform_api(lib)
    except Exception:
        return None


def _native_array_handle(lib: Any, array: np.ndarray) -> Tuple[_HalaArrayPtr, np.ndarray]:
    native = np.ascontiguousarray(np.asarray(array, dtype=np.float64))
    shape = (_ctypes.c_int64 * native.ndim)(*(int(dim) for dim in native.shape))
    handle = lib.hala_array_from_data(
        native.ctypes.data_as(_ctypes.c_void_p),
        _ctypes.c_int32(native.ndim),
        shape,
        _ctypes.c_int32(_HALA_F64),
    )
    if not handle:
        raise RuntimeError("failed to create hala_array_t handle")
    return handle, native


def _native_array_to_numpy(handle: _HalaArrayPtr) -> np.ndarray:
    if not handle:
        raise ValueError("null hala_array_t handle")

    view = handle.contents
    size = int(view.size)
    raw = _ctypes.string_at(view.data, size * np.dtype(np.float64).itemsize)
    dense = np.frombuffer(raw, dtype=np.float64, count=size).copy()
    shape = tuple(int(view.shape[index]) for index in range(int(view.ndim)))
    return dense.reshape(shape) if shape else dense.reshape(())


def _call_native_single_array_op(
    name: str,
    image: np.ndarray,
    *extra_args: object,
) -> Optional[np.ndarray]:
    lib = _get_native_transform_lib()
    if lib is None or not hasattr(lib, name):
        return None

    handle = None
    out_handle = None
    try:
        handle, _ = _native_array_handle(lib, image)
        out_handle = getattr(lib, name)(handle, *extra_args)
        if not out_handle:
            return None
        return _native_array_to_numpy(out_handle)
    except Exception:
        return None
    finally:
        if out_handle:
            lib.hala_array_decref(out_handle)
        if handle:
            lib.hala_array_decref(handle)


def _native_interp_from_order(order: int) -> int:
    if int(order) <= 0:
        return _HALA_INTERP_NEAREST
    if int(order) >= 3:
        return _HALA_INTERP_BICUBIC
    return _HALA_INTERP_BILINEAR


def _cast_like_exact_input(values: np.ndarray, reference: np.ndarray) -> np.ndarray:
    return np.asarray(values).astype(np.asarray(reference).dtype, copy=False)


def _finalize_resampled(values: np.ndarray, reference: np.ndarray, preserve_range: bool) -> np.ndarray:
    if preserve_range:
        return np.asarray(values).astype(np.asarray(reference).dtype, copy=False)
    if np.asarray(reference).dtype == np.uint8:
        return np.asarray(values, dtype=np.float64) / 255.0
    return np.asarray(values, dtype=np.float64)


def _normalize_pad_pair(pair) -> Optional[Tuple[int, int]]:
    if not isinstance(pair, (tuple, list)) or len(pair) != 2:
        return None
    try:
        return int(pair[0]), int(pair[1])
    except (TypeError, ValueError):
        return None


def _normalize_pad_spec(image: np.ndarray, pad_width) -> Optional[Tuple[int, int, int, int]]:
    if isinstance(pad_width, (int, np.integer)):
        pad = int(pad_width)
        return pad, pad, pad, pad

    if not isinstance(pad_width, (tuple, list)):
        return None

    if image.ndim == 2:
        if len(pad_width) != 2:
            return None
        rows = _normalize_pad_pair(pad_width[0])
        cols = _normalize_pad_pair(pad_width[1])
        if rows is None or cols is None:
            return None
        return rows[0], rows[1], cols[0], cols[1]

    if image.ndim == 3:
        if len(pad_width) not in (2, 3):
            return None
        rows = _normalize_pad_pair(pad_width[0])
        cols = _normalize_pad_pair(pad_width[1])
        if rows is None or cols is None:
            return None
        if len(pad_width) == 3:
            channels = _normalize_pad_pair(pad_width[2])
            if channels is None or channels != (0, 0):
                return None
        return rows[0], rows[1], cols[0], cols[1]

    return None


def _native_border_mode(mode: str) -> Optional[int]:
    return {
        "constant": _HALA_BORDER_CONSTANT,
        "edge": _HALA_BORDER_CLAMP,
        "reflect": _HALA_BORDER_REFLECT,
        "wrap": _HALA_BORDER_WRAP,
    }.get(str(mode).lower())


def _resize_source_grid(in_h: int, in_w: int, out_h: int, out_w: int) -> Tuple[np.ndarray, np.ndarray]:
    out_rows = np.arange(out_h, dtype=np.float64)
    out_cols = np.arange(out_w, dtype=np.float64)

    row_scale = in_h / out_h
    col_scale = in_w / out_w

    src_rows = (out_rows + 0.5) * row_scale - 0.5
    src_cols = (out_cols + 0.5) * col_scale - 0.5

    return np.meshgrid(src_rows, src_cols, indexing='ij')


def _apply_resample_valid_mask(
    values: np.ndarray,
    src_r: np.ndarray,
    src_c: np.ndarray,
    in_h: int,
    in_w: int,
    order: int,
) -> np.ndarray:
    if int(order) <= 0:
        rr = np.round(src_r).astype(np.intp)
        cc = np.round(src_c).astype(np.intp)
        valid = (rr >= 0) & (rr < in_h) & (cc >= 0) & (cc < in_w)
    elif int(order) >= 3:
        valid = (src_r >= -1.0) & (src_r < in_h) & (src_c >= -1.0) & (src_c < in_w)
    else:
        r0 = np.floor(src_r).astype(np.intp)
        c0 = np.floor(src_c).astype(np.intp)
        r1 = r0 + 1
        c1 = c0 + 1
        valid = (r0 >= 0) & (r1 < in_h) & (c0 >= 0) & (c1 < in_w)

    if np.asarray(values).ndim == 3:
        valid = valid[..., np.newaxis]
    return np.where(valid, values, 0.0)


# ============ 插值辅助 ============

def _clip_coords(coords, shape):
    """将坐标裁剪到图像范围内"""
    for i in range(len(shape)):
        coords[i] = np.clip(coords[i], 0, shape[i] - 1)
    return coords


def _bilinear_interpolate(image, row_coords, col_coords, cval=0.0):
    """
    双线性插值

    参数
    ----
    image : ndarray (H, W) 或 (H, W, C)
    row_coords, col_coords : ndarray，浮点坐标
    cval : float，越界填充值

    返回
    ----
    values : ndarray
    """
    H, W = image.shape[:2]
    has_channels = image.ndim == 3

    r = row_coords.astype(np.float64)
    c = col_coords.astype(np.float64)

    r0 = np.floor(r).astype(np.intp)
    c0 = np.floor(c).astype(np.intp)
    r1 = r0 + 1
    c1 = c0 + 1

    # 权重
    dr = r - r0
    dc = c - c0

    # 边界掩码
    valid = (r0 >= 0) & (r1 < H) & (c0 >= 0) & (c1 < W)

    # 裁剪到安全范围用于索引
    r0s = np.clip(r0, 0, H - 1)
    r1s = np.clip(r1, 0, H - 1)
    c0s = np.clip(c0, 0, W - 1)
    c1s = np.clip(c1, 0, W - 1)

    if has_channels:
        C = image.shape[2]
        dr = dr[..., np.newaxis]
        dc = dc[..., np.newaxis]
        valid_e = valid[..., np.newaxis]

        Ia = image[r0s, c0s]
        Ib = image[r1s, c0s]
        Ic = image[r0s, c1s]
        Id = image[r1s, c1s]

        val = (Ia * (1 - dr) * (1 - dc) +
               Ib * dr * (1 - dc) +
               Ic * (1 - dr) * dc +
               Id * dr * dc)

        result = np.where(valid_e, val, cval)
    else:
        Ia = image[r0s, c0s]
        Ib = image[r1s, c0s]
        Ic = image[r0s, c1s]
        Id = image[r1s, c1s]

        val = (Ia * (1 - dr) * (1 - dc) +
               Ib * dr * (1 - dc) +
               Ic * (1 - dr) * dc +
               Id * dr * dc)

        result = np.where(valid, val, cval)

    return result


def _nearest_interpolate(image, row_coords, col_coords, cval=0.0):
    """最近邻插值"""
    H, W = image.shape[:2]
    has_channels = image.ndim == 3

    r = np.round(row_coords).astype(np.intp)
    c = np.round(col_coords).astype(np.intp)

    valid = (r >= 0) & (r < H) & (c >= 0) & (c < W)
    rs = np.clip(r, 0, H - 1)
    cs = np.clip(c, 0, W - 1)

    val = image[rs, cs]

    if has_channels:
        result = np.where(valid[..., np.newaxis], val, cval)
    else:
        result = np.where(valid, val, cval)

    return result


def _bicubic_weight(x):
    """Mitchell-Netravali 双三次权重 (a=-0.5)"""
    ax = np.abs(x)
    w = np.zeros_like(ax)
    mask1 = ax <= 1
    mask2 = (ax > 1) & (ax < 2)
    w[mask1] = (1.5 * ax[mask1] ** 3 - 2.5 * ax[mask1] ** 2 + 1)
    w[mask2] = (-0.5 * ax[mask2] ** 3 + 2.5 * ax[mask2] ** 2 - 4 * ax[mask2] + 2)
    return w


def _bicubic_interpolate(image, row_coords, col_coords, cval=0.0):
    """双三次插值"""
    H, W = image.shape[:2]
    has_channels = image.ndim == 3

    r = row_coords.astype(np.float64)
    c = col_coords.astype(np.float64)

    r0 = np.floor(r).astype(np.intp)
    c0 = np.floor(c).astype(np.intp)

    out_shape = r.shape
    if has_channels:
        result = np.zeros(out_shape + (image.shape[2],), dtype=np.float64)
    else:
        result = np.zeros(out_shape, dtype=np.float64)

    for di in range(-1, 3):
        for dj in range(-1, 3):
            ri = r0 + di
            ci = c0 + dj
            wr = _bicubic_weight(r - ri)
            wc = _bicubic_weight(c - ci)
            w = wr * wc

            ri_safe = np.clip(ri, 0, H - 1)
            ci_safe = np.clip(ci, 0, W - 1)

            if has_channels:
                result += image[ri_safe, ci_safe] * w[..., np.newaxis]
            else:
                result += image[ri_safe, ci_safe] * w

    # 越界区域填充 cval
    valid = (r >= -1) & (r < H) & (c >= -1) & (c < W)
    if has_channels:
        result = np.where(valid[..., np.newaxis], result, cval)
    else:
        result = np.where(valid, result, cval)

    return result


def _interpolate(image, row_coords, col_coords, order=1, cval=0.0):
    """统一插值接口"""
    img = image.astype(np.float64)
    if order == 0:
        return _nearest_interpolate(img, row_coords, col_coords, cval)
    elif order == 1:
        return _bilinear_interpolate(img, row_coords, col_coords, cval)
    elif order >= 3:
        return _bicubic_interpolate(img, row_coords, col_coords, cval)
    else:
        return _bilinear_interpolate(img, row_coords, col_coords, cval)


# ============ 主要变换函数 ============

def resize(image: np.ndarray, output_shape: Tuple[int, int],
           order: int = 1, mode: str = 'reflect',
           preserve_range: bool = False, anti_aliasing: bool = True) -> np.ndarray:
    """
    调整图像大小

    参数
    ----
    image : ndarray
        输入图像
    output_shape : tuple
        输出尺寸 (height, width)
    order : int
        插值阶数: 0=最近邻, 1=双线性, 3=双三次
    preserve_range : bool
        是否保持原始值范围

    返回
    ----
    resized : ndarray
        调整大小后的图像

    示例
    ----
    >>> img_small = resize(img, (256, 256))
    """
    image_arr = np.asarray(image)
    in_h, in_w = image_arr.shape[:2]
    out_h, out_w = int(output_shape[0]), int(output_shape[1])
    src_r, src_c = _resize_source_grid(in_h, in_w, out_h, out_w)

    if image_arr.ndim in (2, 3) and out_h > 0 and out_w > 0:
        native = _call_native_single_array_op(
            "hala_image_resize",
            image_arr,
            _ctypes.c_int64(out_w),
            _ctypes.c_int64(out_h),
            _ctypes.c_int32(_native_interp_from_order(order)),
        )
        if native is not None:
            native = _apply_resample_valid_mask(native, src_r, src_c, in_h, in_w, order)
            return _finalize_resampled(native, image_arr, preserve_range)

    result = _interpolate(image_arr, src_r, src_c, order=order, cval=0.0)

    if not preserve_range:
        if image_arr.dtype == np.uint8:
            result = result / 255.0
    else:
        result = result.astype(image_arr.dtype)

    return result


def rescale(image: np.ndarray, scale: Union[float, Tuple[float, float]],
            order: int = 1, preserve_range: bool = False) -> np.ndarray:
    """
    按比例缩放图像

    参数
    ----
    image : ndarray
        输入图像
    scale : float or tuple
        缩放比例
    order : int
        插值阶数

    返回
    ----
    rescaled : ndarray
        缩放后的图像

    示例
    ----
    >>> img_half = rescale(img, 0.5)
    """
    image_arr = np.asarray(image)

    if isinstance(scale, (int, float, np.integer, np.floating)):
        scale = (scale, scale)

    scale_y = float(scale[0])
    scale_x = float(scale[1])
    if image_arr.ndim in (2, 3) and scale_x > 0.0 and scale_y > 0.0:
        native = _call_native_single_array_op(
            "hala_image_resize_scale",
            image_arr,
            _ctypes.c_double(scale_x),
            _ctypes.c_double(scale_y),
            _ctypes.c_int32(_native_interp_from_order(order)),
        )
        if native is not None:
            src_r, src_c = _resize_source_grid(
                image_arr.shape[0],
                image_arr.shape[1],
                native.shape[0],
                native.shape[1],
            )
            native = _apply_resample_valid_mask(
                native,
                src_r,
                src_c,
                image_arr.shape[0],
                image_arr.shape[1],
                order,
            )
            return _finalize_resampled(native, image_arr, preserve_range)

    new_h = int(round(image_arr.shape[0] * scale_y))
    new_w = int(round(image_arr.shape[1] * scale_x))
    return resize(image_arr, (new_h, new_w), order=order, preserve_range=preserve_range)


def rotate(image: np.ndarray, angle: float, center: Tuple[float, float] = None,
           order: int = 1, mode: str = 'constant', cval: float = 0) -> np.ndarray:
    """
    旋转图像

    参数
    ----
    image : ndarray
        输入图像
    angle : float
        旋转角度（度，逆时针为正）
    center : tuple, optional
        旋转中心 (row, col)，默认为图像中心
    order : int
        插值阶数
    cval : float
        越界填充值

    返回
    ----
    rotated : ndarray
        旋转后的图像

    示例
    ----
    >>> img_rotated = rotate(img, 45)
    """
    H, W = image.shape[:2]

    if center is None:
        cy, cx = (H - 1) / 2.0, (W - 1) / 2.0
    else:
        cy, cx = center

    # 角度转弧度
    theta = np.deg2rad(-angle)  # 负号：逆时针为正
    cos_t = np.cos(theta)
    sin_t = np.sin(theta)

    # 输出坐标网格
    out_rows, out_cols = np.meshgrid(np.arange(H, dtype=np.float64),
                                     np.arange(W, dtype=np.float64),
                                     indexing='ij')

    # 逆映射：输出坐标 -> 输入坐标
    dr = out_rows - cy
    dc = out_cols - cx
    src_r = cos_t * dr - sin_t * dc + cy
    src_c = sin_t * dr + cos_t * dc + cx

    result = _interpolate(image, src_r, src_c, order=order, cval=cval)
    return result


def warp(image: np.ndarray, inverse_map, output_shape: Tuple[int, int] = None,
         order: int = 1, mode: str = 'constant', cval: float = 0) -> np.ndarray:
    """
    使用逆映射进行图像变换

    参数
    ----
    image : ndarray
        输入图像
    inverse_map : callable
        逆映射函数，接受 (coords) 返回 (src_coords)
        coords 形状为 (2, N)，第 0 行为 row，第 1 行为 col
    output_shape : tuple, optional
        输出形状
    order : int
        插值阶数
    cval : float
        越界填充值

    返回
    ----
    warped : ndarray
        变换后的图像
    """
    if output_shape is None:
        output_shape = image.shape[:2]

    out_h, out_w = output_shape
    out_rows, out_cols = np.meshgrid(np.arange(out_h, dtype=np.float64),
                                     np.arange(out_w, dtype=np.float64),
                                     indexing='ij')

    coords = np.stack([out_rows.ravel(), out_cols.ravel()], axis=0)
    src_coords = inverse_map(coords)

    src_r = src_coords[0].reshape(out_h, out_w)
    src_c = src_coords[1].reshape(out_h, out_w)

    result = _interpolate(image, src_r, src_c, order=order, cval=cval)
    return result


def warp_affine(image: np.ndarray, matrix: np.ndarray,
                output_shape: Tuple[int, int] = None,
                order: int = 1, mode: str = 'constant', cval: float = 0) -> np.ndarray:
    """
    仿射变换

    使用 3x3 仿射矩阵的逆变换将输出坐标映射回输入坐标。

    参数
    ----
    image : ndarray
        输入图像
    matrix : ndarray
        3x3 仿射变换矩阵（正向变换）
    output_shape : tuple, optional
        输出形状
    order : int
        插值阶数
    cval : float
        越界填充值

    返回
    ----
    warped : ndarray
        变换后的图像

    示例
    ----
    >>> matrix = np.array([[1, 0, 10], [0, 1, 20], [0, 0, 1]], dtype=float)
    >>> img_shifted = warp_affine(img, matrix)
    """
    if output_shape is None:
        output_shape = image.shape[:2]

    # 计算逆矩阵
    M_inv = np.linalg.inv(matrix.astype(np.float64))

    out_h, out_w = output_shape
    out_rows, out_cols = np.meshgrid(np.arange(out_h, dtype=np.float64),
                                     np.arange(out_w, dtype=np.float64),
                                     indexing='ij')

    # 齐次坐标 [row, col, 1]
    ones = np.ones_like(out_rows)
    # 注意：矩阵约定 [x, y, 1] 其中 x=col, y=row
    # 这里使用 [row, col, 1] 约定
    src_r = M_inv[0, 0] * out_rows + M_inv[0, 1] * out_cols + M_inv[0, 2]
    src_c = M_inv[1, 0] * out_rows + M_inv[1, 1] * out_cols + M_inv[1, 2]

    result = _interpolate(image, src_r, src_c, order=order, cval=cval)
    return result


def warp_perspective(image: np.ndarray, matrix: np.ndarray,
                     output_shape: Tuple[int, int] = None,
                     order: int = 1, mode: str = 'constant', cval: float = 0) -> np.ndarray:
    """
    透视变换

    参数
    ----
    image : ndarray
        输入图像
    matrix : ndarray
        3x3 透视变换矩阵（正向变换）
    output_shape : tuple, optional
        输出形状
    order : int
        插值阶数
    cval : float
        越界填充值

    返回
    ----
    warped : ndarray
        变换后的图像
    """
    image_arr = np.asarray(image)
    matrix_arr = np.asarray(matrix, dtype=np.float64)
    if output_shape is None:
        output_shape = image_arr.shape[:2]

    out_h, out_w = int(output_shape[0]), int(output_shape[1])

    M_inv = np.linalg.inv(matrix_arr)
    out_rows, out_cols = np.meshgrid(np.arange(out_h, dtype=np.float64),
                                     np.arange(out_w, dtype=np.float64),
                                     indexing='ij')

    # 齐次坐标
    w = M_inv[2, 0] * out_rows + M_inv[2, 1] * out_cols + M_inv[2, 2]
    # 避免除零
    w = np.where(np.abs(w) < 1e-10, 1e-10, w)

    src_r = (M_inv[0, 0] * out_rows + M_inv[0, 1] * out_cols + M_inv[0, 2]) / w
    src_c = (M_inv[1, 0] * out_rows + M_inv[1, 1] * out_cols + M_inv[1, 2]) / w

    result = _interpolate(image_arr, src_r, src_c, order=order, cval=cval)
    return result


def crop(image: np.ndarray, top: int, left: int, height: int, width: int) -> np.ndarray:
    """
    裁剪图像

    参数
    ----
    image : ndarray
        输入图像
    top : int
        起始行
    left : int
        起始列
    height : int
        裁剪高度
    width : int
        裁剪宽度

    返回
    ----
    cropped : ndarray
        裁剪后的图像

    示例
    ----
    >>> cropped = crop(img, 100, 100, 200, 200)
    """
    image_arr = np.asarray(image)
    if (
        image_arr.ndim in (2, 3)
        and int(top) >= 0
        and int(left) >= 0
        and int(height) > 0
        and int(width) > 0
        and int(top) < image_arr.shape[0]
        and int(left) < image_arr.shape[1]
    ):
        native = _call_native_single_array_op(
            "hala_image_crop",
            image_arr,
            _ctypes.c_int64(int(left)),
            _ctypes.c_int64(int(top)),
            _ctypes.c_int64(int(width)),
            _ctypes.c_int64(int(height)),
        )
        if native is not None:
            return _cast_like_exact_input(native, image_arr)

    return image_arr[top:top + height, left:left + width].copy()


def pad(image: np.ndarray, pad_width, mode: str = 'constant',
        constant_values: float = 0) -> np.ndarray:
    """
    填充图像

    参数
    ----
    image : ndarray
        输入图像
    pad_width : int or tuple
        填充宽度。int 表示四周等宽填充；
        tuple 如 ((top, bottom), (left, right)) 分别指定。
    mode : str
        填充模式: 'constant', 'edge', 'reflect', 'symmetric', 'wrap'
    constant_values : float
        常数填充值（仅 mode='constant' 时有效）

    返回
    ----
    padded : ndarray
        填充后的图像

    示例
    ----
    >>> padded = pad(img, 10)
    >>> padded = pad(img, ((10, 20), (30, 40)))
    """
    image_arr = np.asarray(image)
    pad_spec = _normalize_pad_spec(image_arr, pad_width)
    border_mode = _native_border_mode(mode)
    if (
        image_arr.ndim in (2, 3)
        and pad_spec is not None
        and border_mode is not None
        and min(pad_spec) >= 0
    ):
        native = _call_native_single_array_op(
            "hala_image_pad",
            image_arr,
            _ctypes.c_int64(pad_spec[0]),
            _ctypes.c_int64(pad_spec[1]),
            _ctypes.c_int64(pad_spec[2]),
            _ctypes.c_int64(pad_spec[3]),
            _ctypes.c_int32(border_mode),
            _ctypes.c_double(float(constant_values) if str(mode).lower() == 'constant' else 0.0),
        )
        if native is not None:
            return _cast_like_exact_input(native, image_arr)

    if isinstance(pad_width, int):
        if image_arr.ndim == 2:
            pw = ((pad_width, pad_width), (pad_width, pad_width))
        else:
            pw = ((pad_width, pad_width), (pad_width, pad_width), (0, 0))
    else:
        pw = pad_width
        if image_arr.ndim == 3 and len(pw) == 2:
            pw = (pw[0], pw[1], (0, 0))

    if mode == 'constant':
        return np.pad(image_arr, pw, mode=mode, constant_values=constant_values)
    else:
        return np.pad(image_arr, pw, mode=mode)


def flip(image: np.ndarray, axis: int = 0) -> np.ndarray:
    """
    翻转图像

    参数
    ----
    image : ndarray
        输入图像
    axis : int
        翻转轴: 0=垂直翻转, 1=水平翻转

    返回
    ----
    flipped : ndarray
        翻转后的图像

    示例
    ----
    >>> flipped_v = flip(img, axis=0)
    >>> flipped_h = flip(img, axis=1)
    """
    image_arr = np.asarray(image)
    axis_value = axis
    if isinstance(axis_value, (int, np.integer)):
        axis_value = int(axis_value)
        if axis_value < 0:
            axis_value += image_arr.ndim
        if image_arr.ndim in (2, 3) and axis_value in (0, 1):
            native_name = "hala_image_flip_v" if axis_value == 0 else "hala_image_flip_h"
            native = _call_native_single_array_op(native_name, image_arr)
            if native is not None:
                return _cast_like_exact_input(native, image_arr)

    return np.flip(image_arr, axis=axis).copy()


def mirror(image: np.ndarray) -> np.ndarray:
    """
    水平镜像（左右翻转）

    参数
    ----
    image : ndarray
        输入图像

    返回
    ----
    mirrored : ndarray
        镜像后的图像
    """
    image_arr = np.asarray(image)
    native = _call_native_single_array_op("hala_image_flip_h", image_arr)
    if native is not None:
        return _cast_like_exact_input(native, image_arr)
    return flip(image_arr, axis=1)
