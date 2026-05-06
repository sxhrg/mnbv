"""Public Topic 08 registration, blending, and stitching surface."""

from __future__ import annotations

import ctypes as _ctypes
from typing import Any, Optional, Sequence, Tuple

import numpy as np

from hala.image._surface import get_c_library
from hala.image.feature import (
    RegistrationResult,
    _as_gray_float,
    _estimate_homography_dlt,
    _project_points_homography,
    _registration_from_matrix,
    blend_alpha as _py_blend_alpha,
    blend_feather as _py_blend_feather,
    blend_linear as _py_blend_linear,
    blend_multiband as _py_blend_multiband,
    match_template as _py_match_template,
    match_template_ssd as _py_match_template_ssd,
    ransac_homography as _py_ransac_homography,
    register_features as _py_register_features,
    register_phase_correlation as _py_register_phase_correlation,
    stitch_pair as _py_stitch_pair,
)


_HALA_MAX_NDIM = 32
_HALA_F64 = 1

_HALA_NATIVE_REGISTRATION_API_CONFIGURED = False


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


class _HalaRegistrationResult(_ctypes.Structure):
    _fields_ = [
        ("tx", _ctypes.c_double),
        ("ty", _ctypes.c_double),
        ("rotation", _ctypes.c_double),
        ("scale", _ctypes.c_double),
        ("matrix", (_ctypes.c_double * 3) * 3),
        ("error", _ctypes.c_double),
        ("inlier_count", _ctypes.c_int32),
        ("total_matches", _ctypes.c_int32),
    ]


_HalaArrayPtr = _ctypes.POINTER(_HalaArray)
_HalaDoublePtr = _ctypes.POINTER(_ctypes.c_double)


def _configure_native_registration_api(lib: Any) -> Any:
    global _HALA_NATIVE_REGISTRATION_API_CONFIGURED
    if _HALA_NATIVE_REGISTRATION_API_CONFIGURED:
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

    if hasattr(lib, "hala_template_match_ncc"):
        lib.hala_template_match_ncc.argtypes = [_HalaArrayPtr, _HalaArrayPtr]
        lib.hala_template_match_ncc.restype = _HalaArrayPtr

    if hasattr(lib, "hala_template_match_ssd"):
        lib.hala_template_match_ssd.argtypes = [_HalaArrayPtr, _HalaArrayPtr]
        lib.hala_template_match_ssd.restype = _HalaArrayPtr

    if hasattr(lib, "hala_register_phase_correlation"):
        lib.hala_register_phase_correlation.argtypes = [_HalaArrayPtr, _HalaArrayPtr]
        lib.hala_register_phase_correlation.restype = _HalaRegistrationResult

    if hasattr(lib, "hala_register_features"):
        lib.hala_register_features.argtypes = [
            _HalaArrayPtr,
            _HalaArrayPtr,
            _ctypes.c_int32,
            _ctypes.c_double,
            _ctypes.c_int32,
        ]
        lib.hala_register_features.restype = _HalaRegistrationResult

    if hasattr(lib, "hala_ransac_homography"):
        lib.hala_ransac_homography.argtypes = [
            _HalaDoublePtr,
            _HalaDoublePtr,
            _ctypes.c_int32,
            _ctypes.c_double,
            _ctypes.c_int32,
        ]
        lib.hala_ransac_homography.restype = _HalaRegistrationResult

    if hasattr(lib, "hala_blend_alpha"):
        lib.hala_blend_alpha.argtypes = [_HalaArrayPtr, _HalaArrayPtr, _HalaArrayPtr]
        lib.hala_blend_alpha.restype = _HalaArrayPtr

    if hasattr(lib, "hala_blend_linear"):
        lib.hala_blend_linear.argtypes = [
            _HalaArrayPtr,
            _HalaArrayPtr,
            _HalaArrayPtr,
            _HalaArrayPtr,
        ]
        lib.hala_blend_linear.restype = _HalaArrayPtr

    if hasattr(lib, "hala_blend_multiband"):
        lib.hala_blend_multiband.argtypes = [
            _HalaArrayPtr,
            _HalaArrayPtr,
            _HalaArrayPtr,
            _ctypes.c_int32,
        ]
        lib.hala_blend_multiband.restype = _HalaArrayPtr

    if hasattr(lib, "hala_blend_feather"):
        lib.hala_blend_feather.argtypes = [
            _HalaArrayPtr,
            _HalaArrayPtr,
            _ctypes.c_int32,
        ]
        lib.hala_blend_feather.restype = _HalaArrayPtr

    if hasattr(lib, "hala_stitch_pair"):
        lib.hala_stitch_pair.argtypes = [
            _HalaArrayPtr,
            _HalaArrayPtr,
            _ctypes.c_int32,
            _ctypes.c_double,
        ]
        lib.hala_stitch_pair.restype = _HalaArrayPtr

    _HALA_NATIVE_REGISTRATION_API_CONFIGURED = True
    return lib


def _get_native_registration_lib():
    lib = get_c_library()
    if lib is None:
        return None
    try:
        return _configure_native_registration_api(lib)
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

    array_view = handle.contents
    size = int(array_view.size)
    raw = _ctypes.string_at(array_view.data, size * np.dtype(np.float64).itemsize)
    dense = np.frombuffer(raw, dtype=np.float64, count=size).copy()
    shape = tuple(int(array_view.shape[index]) for index in range(int(array_view.ndim)))
    return dense.reshape(shape) if shape else dense.reshape(())


def _native_result_to_registration(result: _HalaRegistrationResult) -> RegistrationResult:
    matrix = np.array(result.matrix, dtype=np.float64, copy=True)
    return _registration_from_matrix(
        matrix,
        error=float(result.error),
        inlier_count=int(result.inlier_count),
        total_matches=int(result.total_matches),
    )


def _refine_native_homography(
    src_points: np.ndarray,
    dst_points: np.ndarray,
    matrix: np.ndarray,
    threshold: float,
) -> Optional[RegistrationResult]:
    src = np.ascontiguousarray(np.asarray(src_points, dtype=np.float64))
    dst = np.ascontiguousarray(np.asarray(dst_points, dtype=np.float64))
    H = np.asarray(matrix, dtype=np.float64)
    if H.shape != (3, 3) or not np.all(np.isfinite(H)):
        return None

    projected, valid = _project_points_homography(src, H)
    error_sq = np.sum((projected - dst) ** 2, axis=1)
    error_sq[~valid] = np.inf
    inliers = error_sq <= float(max(threshold, 1e-6)) ** 2
    count = int(np.count_nonzero(inliers))
    if count < 4:
        return None

    refined = _estimate_homography_dlt(src[inliers], dst[inliers])
    if refined is None:
        refined = H

    projected, valid = _project_points_homography(src, refined)
    error_sq = np.sum((projected - dst) ** 2, axis=1)
    error_sq[~valid] = np.inf
    inliers = error_sq <= float(max(threshold, 1e-6)) ** 2
    count = int(np.count_nonzero(inliers))
    if count < 4:
        return None

    rmse = float(np.sqrt(np.mean(error_sq[inliers])))
    return _registration_from_matrix(
        refined,
        error=rmse,
        inlier_count=count,
        total_matches=int(src.shape[0]),
    )


def _call_native_array_op(
    name: str,
    arrays: Sequence[np.ndarray],
    *extra_args: object,
) -> Optional[np.ndarray]:
    lib = _get_native_registration_lib()
    if lib is None or not hasattr(lib, name):
        return None

    handles = []
    out_handle = None
    try:
        for array in arrays:
            handle, _ = _native_array_handle(lib, array)
            handles.append(handle)
        out_handle = getattr(lib, name)(*handles, *extra_args)
        if not out_handle:
            return None
        return _native_array_to_numpy(out_handle)
    except Exception:
        return None
    finally:
        if out_handle:
            lib.hala_array_decref(out_handle)
        for handle in reversed(handles):
            lib.hala_array_decref(handle)


def _call_native_registration_op(
    name: str,
    arrays: Sequence[np.ndarray],
    *extra_args: object,
) -> Optional[RegistrationResult]:
    lib = _get_native_registration_lib()
    if lib is None or not hasattr(lib, name):
        return None

    handles = []
    try:
        for array in arrays:
            handle, _ = _native_array_handle(lib, array)
            handles.append(handle)
        result = getattr(lib, name)(*handles, *extra_args)
        return _native_result_to_registration(result)
    except Exception:
        return None
    finally:
        for handle in reversed(handles):
            lib.hala_array_decref(handle)


def _call_native_template_match(
    name: str,
    image: np.ndarray,
    template: np.ndarray,
    *,
    pad_input: bool,
    mode: str,
    channel_reduce: str,
) -> Optional[np.ndarray]:
    img = np.asarray(image, dtype=np.float64)
    templ = np.asarray(template, dtype=np.float64)

    if img.ndim not in (2, 3) or templ.ndim != img.ndim:
        return None
    if img.ndim == 3 and img.shape[2] != templ.shape[2]:
        return None

    def _prepare_channel(channel_image: np.ndarray, channel_template: np.ndarray) -> np.ndarray:
        native_img = np.asarray(channel_image, dtype=np.float64)
        if pad_input:
            th, tw = channel_template.shape
            ph, pw = th // 2, tw // 2
            native_img = np.pad(
                native_img,
                ((ph, th - 1 - ph), (pw, tw - 1 - pw)),
                mode=mode,
            )
        return native_img

    if img.ndim == 2:
        return _call_native_array_op(name, (_prepare_channel(img, templ), templ))

    channel_maps = []
    for channel in range(img.shape[2]):
        native = _call_native_array_op(
            name,
            (
                _prepare_channel(img[:, :, channel], templ[:, :, channel]),
                templ[:, :, channel],
            ),
        )
        if native is None:
            return None
        channel_maps.append(native)

    stacked = np.stack(channel_maps, axis=0)
    if channel_reduce == "sum":
        return np.sum(stacked, axis=0)
    return np.mean(stacked, axis=0)


def match_template(
    image: np.ndarray,
    template: np.ndarray,
    pad_input: bool = False,
    mode: str = "constant",
) -> np.ndarray:
    native = _call_native_template_match(
        "hala_template_match_ncc",
        image,
        template,
        pad_input=pad_input,
        mode=mode,
        channel_reduce="mean",
    )
    if native is not None:
        return native

    return _py_match_template(image, template, pad_input=pad_input, mode=mode)


def match_template_ssd(
    image: np.ndarray,
    template: np.ndarray,
    pad_input: bool = False,
    mode: str = "constant",
) -> np.ndarray:
    native = _call_native_template_match(
        "hala_template_match_ssd",
        image,
        template,
        pad_input=pad_input,
        mode=mode,
        channel_reduce="sum",
    )
    if native is not None:
        return native

    return _py_match_template_ssd(image, template, pad_input=pad_input, mode=mode)


def ransac_homography(
    src_points: np.ndarray,
    dst_points: np.ndarray,
    threshold: float = 3.0,
    max_iters: int = 512,
    seed: int = 0,
) -> RegistrationResult:
    if int(seed) == 0:
        lib = _get_native_registration_lib()
        src = np.ascontiguousarray(np.asarray(src_points, dtype=np.float64))
        dst = np.ascontiguousarray(np.asarray(dst_points, dtype=np.float64))
        if (
            lib is not None
            and hasattr(lib, "hala_ransac_homography")
            and src.shape == dst.shape
            and src.ndim == 2
            and src.shape[1] == 2
            and src.shape[0] >= 4
        ):
            try:
                result = lib.hala_ransac_homography(
                    src.ctypes.data_as(_HalaDoublePtr),
                    dst.ctypes.data_as(_HalaDoublePtr),
                    _ctypes.c_int32(src.shape[0]),
                    _ctypes.c_double(float(threshold)),
                    _ctypes.c_int32(int(max_iters)),
                )
                native = _refine_native_homography(
                    src,
                    dst,
                    np.array(result.matrix, dtype=np.float64, copy=True),
                    float(threshold),
                )
                if native is not None:
                    return native
            except Exception:
                pass

    return _py_ransac_homography(
        src_points,
        dst_points,
        threshold=threshold,
        max_iters=max_iters,
        seed=seed,
    )


def register_phase_correlation(reference: np.ndarray, moving: np.ndarray) -> RegistrationResult:
    ref_gray = _as_gray_float(reference)
    mov_gray = _as_gray_float(moving)
    native = _call_native_registration_op(
        "hala_register_phase_correlation",
        (ref_gray, mov_gray),
    )
    if native is not None:
        return native
    return _py_register_phase_correlation(reference, moving)


def register_features(
    reference: np.ndarray,
    moving: np.ndarray,
    max_features: int = 500,
    ransac_threshold: float = 3.0,
    ransac_iters: int = 512,
) -> RegistrationResult:
    ref_gray = _as_gray_float(reference)
    mov_gray = _as_gray_float(moving)
    native = _call_native_registration_op(
        "hala_register_features",
        (ref_gray, mov_gray),
        _ctypes.c_int32(int(max_features)),
        _ctypes.c_double(float(ransac_threshold)),
        _ctypes.c_int32(int(ransac_iters)),
    )
    if native is not None and native.inlier_count >= 4 and np.isfinite(native.error):
        return native
    return _py_register_features(
        reference,
        moving,
        max_features=max_features,
        ransac_threshold=ransac_threshold,
        ransac_iters=ransac_iters,
    )


def blend_alpha(img_a: np.ndarray, img_b: np.ndarray, mask: np.ndarray) -> np.ndarray:
    a = np.asarray(img_a, dtype=np.float64)
    b = np.asarray(img_b, dtype=np.float64)
    if a.shape != b.shape:
        raise ValueError("img_a and img_b must have the same shape")

    native = _call_native_array_op("hala_blend_alpha", (a, b, np.asarray(mask, dtype=np.float64)))
    if native is not None:
        return native
    return _py_blend_alpha(img_a, img_b, mask)


def blend_linear(
    img_a: np.ndarray,
    img_b: np.ndarray,
    weight_a: np.ndarray,
    weight_b: np.ndarray,
) -> np.ndarray:
    a = np.asarray(img_a, dtype=np.float64)
    b = np.asarray(img_b, dtype=np.float64)
    if a.shape != b.shape:
        raise ValueError("img_a and img_b must have the same shape")

    native = _call_native_array_op(
        "hala_blend_linear",
        (
            a,
            b,
            np.asarray(weight_a, dtype=np.float64),
            np.asarray(weight_b, dtype=np.float64),
        ),
    )
    if native is not None:
        return native
    return _py_blend_linear(img_a, img_b, weight_a, weight_b)


def blend_multiband(
    img_a: np.ndarray,
    img_b: np.ndarray,
    mask: np.ndarray,
    num_levels: int = 5,
) -> np.ndarray:
    a = np.asarray(img_a, dtype=np.float64)
    b = np.asarray(img_b, dtype=np.float64)
    if a.shape != b.shape:
        raise ValueError("img_a and img_b must have the same shape")

    native = _call_native_array_op(
        "hala_blend_multiband",
        (a, b, np.asarray(mask, dtype=np.float64)),
        _ctypes.c_int32(int(num_levels)),
    )
    if native is not None:
        return native
    return _py_blend_multiband(img_a, img_b, mask, num_levels=num_levels)


def blend_feather(img_a: np.ndarray, img_b: np.ndarray, feather_width: int = 31) -> np.ndarray:
    a = np.asarray(img_a, dtype=np.float64)
    b = np.asarray(img_b, dtype=np.float64)
    if a.shape != b.shape:
        raise ValueError("img_a and img_b must have the same shape")

    native = _call_native_array_op(
        "hala_blend_feather",
        (a, b),
        _ctypes.c_int32(int(feather_width)),
    )
    if native is not None:
        return native
    return _py_blend_feather(img_a, img_b, feather_width=feather_width)


def stitch_pair(
    left: np.ndarray,
    right: np.ndarray,
    max_features: int = 500,
    ransac_threshold: float = 3.0,
) -> np.ndarray:
    native = _call_native_array_op(
        "hala_stitch_pair",
        (
            np.asarray(left, dtype=np.float64),
            np.asarray(right, dtype=np.float64),
        ),
        _ctypes.c_int32(int(max_features)),
        _ctypes.c_double(float(ransac_threshold)),
    )
    if native is not None:
        return native
    return _py_stitch_pair(
        left,
        right,
        max_features=max_features,
        ransac_threshold=ransac_threshold,
    )


__all__ = [
    "RegistrationResult",
    "match_template",
    "match_template_ssd",
    "ransac_homography",
    "register_phase_correlation",
    "register_features",
    "blend_alpha",
    "blend_linear",
    "blend_multiband",
    "blend_feather",
    "stitch_pair",
]
