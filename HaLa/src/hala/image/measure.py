"""Image measurement helpers with optional native acceleration."""

from __future__ import annotations

import ctypes as _ctypes
from typing import Any, Optional, Tuple

import numpy as np

from hala.image._surface import get_c_library


_HALA_MAX_NDIM = 32
_HALA_F64 = 1
_HALA_NATIVE_MEASURE_API_CONFIGURED = False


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


def _configure_native_measure_api(lib: Any) -> Any:
    global _HALA_NATIVE_MEASURE_API_CONFIGURED
    if _HALA_NATIVE_MEASURE_API_CONFIGURED:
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

    if hasattr(lib, "hala_measure_moments"):
        lib.hala_measure_moments.argtypes = [_HalaArrayPtr, _ctypes.c_int32]
        lib.hala_measure_moments.restype = _HalaArrayPtr

    if hasattr(lib, "hala_measure_centroid"):
        lib.hala_measure_centroid.argtypes = [
            _HalaArrayPtr,
            _ctypes.POINTER(_ctypes.c_double),
            _ctypes.POINTER(_ctypes.c_double),
        ]
        lib.hala_measure_centroid.restype = _ctypes.c_int32

    if hasattr(lib, "hala_measure_inertia_tensor"):
        lib.hala_measure_inertia_tensor.argtypes = [_HalaArrayPtr]
        lib.hala_measure_inertia_tensor.restype = _HalaArrayPtr

    if hasattr(lib, "hala_measure_binary_area"):
        lib.hala_measure_binary_area.argtypes = [_HalaArrayPtr]
        lib.hala_measure_binary_area.restype = _ctypes.c_int64

    if hasattr(lib, "hala_measure_binary_perimeter"):
        lib.hala_measure_binary_perimeter.argtypes = [_HalaArrayPtr]
        lib.hala_measure_binary_perimeter.restype = _ctypes.c_double

    if hasattr(lib, "hala_measure_binary_circularity"):
        lib.hala_measure_binary_circularity.argtypes = [_HalaArrayPtr]
        lib.hala_measure_binary_circularity.restype = _ctypes.c_double

    if hasattr(lib, "hala_measure_mse"):
        lib.hala_measure_mse.argtypes = [_HalaArrayPtr, _HalaArrayPtr]
        lib.hala_measure_mse.restype = _ctypes.c_double

    if hasattr(lib, "hala_measure_psnr"):
        lib.hala_measure_psnr.argtypes = [_HalaArrayPtr, _HalaArrayPtr, _ctypes.c_double]
        lib.hala_measure_psnr.restype = _ctypes.c_double

    if hasattr(lib, "hala_measure_ssim"):
        lib.hala_measure_ssim.argtypes = [
            _HalaArrayPtr,
            _HalaArrayPtr,
            _ctypes.c_double,
            _ctypes.c_int32,
        ]
        lib.hala_measure_ssim.restype = _ctypes.c_double

    _HALA_NATIVE_MEASURE_API_CONFIGURED = True
    return lib


def _get_native_measure_lib() -> Any:
    lib = get_c_library()
    if lib is None:
        return None
    try:
        return _configure_native_measure_api(lib)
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
    flat = np.frombuffer(raw, dtype=np.float64).copy()
    shape = tuple(int(array_view.shape[index]) for index in range(int(array_view.ndim)))
    return flat.reshape(shape)


def _call_native_array_op(
    name: str,
    arrays: Tuple[np.ndarray, ...],
    *extra_args: object,
) -> Optional[np.ndarray]:
    lib = _get_native_measure_lib()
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


def _call_native_scalar_op(
    name: str,
    arrays: Tuple[np.ndarray, ...],
    *extra_args: object,
) -> Optional[float]:
    lib = _get_native_measure_lib()
    if lib is None or not hasattr(lib, name):
        return None

    handles = []
    try:
        for array in arrays:
            handle, _ = _native_array_handle(lib, array)
            handles.append(handle)
        return float(getattr(lib, name)(*handles, *extra_args))
    except Exception:
        return None
    finally:
        for handle in reversed(handles):
            lib.hala_array_decref(handle)


def _call_native_int64_op(
    name: str,
    arrays: Tuple[np.ndarray, ...],
    *extra_args: object,
) -> Optional[int]:
    lib = _get_native_measure_lib()
    if lib is None or not hasattr(lib, name):
        return None

    handles = []
    try:
        for array in arrays:
            handle, _ = _native_array_handle(lib, array)
            handles.append(handle)
        return int(getattr(lib, name)(*handles, *extra_args))
    except Exception:
        return None
    finally:
        for handle in reversed(handles):
            lib.hala_array_decref(handle)


def _call_native_centroid(image: np.ndarray) -> Optional[Tuple[float, float]]:
    lib = _get_native_measure_lib()
    if lib is None or not hasattr(lib, "hala_measure_centroid"):
        return None

    handle = None
    try:
        handle, _ = _native_array_handle(lib, image)
        cy = _ctypes.c_double(0.0)
        cx = _ctypes.c_double(0.0)
        status = int(lib.hala_measure_centroid(handle, _ctypes.byref(cy), _ctypes.byref(cx)))
        if status == 0:
            return None
        return float(cy.value), float(cx.value)
    except Exception:
        return None
    finally:
        if handle:
            lib.hala_array_decref(handle)


def _as_float_image(image: np.ndarray) -> np.ndarray:
    img = np.asarray(image, dtype=np.float64)
    if img.ndim < 2:
        raise ValueError("image must have at least 2 dimensions")
    return img


def _as_binary_image(image: np.ndarray) -> np.ndarray:
    img = np.asarray(image, dtype=np.float64)
    if img.ndim != 2:
        raise ValueError("binary_image must be a 2D array")
    return img


def _ensure_same_shape(image1: np.ndarray, image2: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
    img1 = np.asarray(image1, dtype=np.float64)
    img2 = np.asarray(image2, dtype=np.float64)
    if img1.shape != img2.shape:
        raise ValueError("image1 and image2 must have the same shape")
    return img1, img2


def _infer_data_range(image: np.ndarray) -> float:
    img = np.asarray(image, dtype=np.float64)
    if img.size == 0:
        return 1.0
    if float(np.max(img)) <= 1.0 and float(np.min(img)) >= 0.0:
        return 1.0
    data_range = float(np.max(img) - np.min(img))
    return data_range if data_range > 0.0 else 1.0


def _validate_window_size(window_size: int) -> int:
    size = int(window_size)
    if size <= 0 or (size % 2) == 0:
        raise ValueError("window_size must be a positive odd integer")
    return size


def _moments_py(image: np.ndarray, order: int = 3) -> np.ndarray:
    y, x = np.mgrid[: image.shape[0], : image.shape[1]]
    y = y.astype(np.float64)
    x = x.astype(np.float64)

    out = np.zeros((order + 1, order + 1), dtype=np.float64)
    for p in range(order + 1):
        for q in range(order + 1):
            if p + q > order:
                continue
            out[p, q] = np.sum(image * (y ** p) * (x ** q))
    return out


def _centroid_py(image: np.ndarray) -> Tuple[float, float]:
    raw_moments = _moments_py(image, order=1)
    if raw_moments[0, 0] == 0.0:
        return 0.0, 0.0
    cx = raw_moments[0, 1] / raw_moments[0, 0]
    cy = raw_moments[1, 0] / raw_moments[0, 0]
    return float(cy), float(cx)


def _inertia_tensor_py(image: np.ndarray) -> np.ndarray:
    cy, cx = _centroid_py(image)
    y, x = np.mgrid[: image.shape[0], : image.shape[1]]
    y = y.astype(np.float64) - cy
    x = x.astype(np.float64) - cx

    mu20 = np.sum(image * y * y)
    mu02 = np.sum(image * x * x)
    mu11 = np.sum(image * y * x)

    return np.array([[mu20, mu11], [mu11, mu02]], dtype=np.float64)


def _perimeter_py(binary_image: np.ndarray) -> float:
    img = (binary_image > 0).astype(np.uint8)
    h, w = img.shape
    padded = np.pad(img, 1, mode="constant", constant_values=0)

    perim = 0.0
    for dy, dx in [(-1, 0), (1, 0), (0, -1), (0, 1)]:
        shifted = padded[1 + dy : 1 + dy + h, 1 + dx : 1 + dx + w]
        perim += np.sum(img & (shifted == 0))
    return float(perim)


def _mse_py(image1: np.ndarray, image2: np.ndarray) -> float:
    return float(np.mean((image1 - image2) ** 2))


def _ssim_2d_py(
    image1: np.ndarray,
    image2: np.ndarray,
    *,
    data_range: float,
    window_size: int,
) -> float:
    sigma = 1.5
    radius = window_size // 2
    x = np.arange(-radius, radius + 1, dtype=np.float64)
    gauss_1d = np.exp(-0.5 * (x / sigma) ** 2)
    gauss_1d /= gauss_1d.sum()
    window = np.outer(gauss_1d, gauss_1d)

    h, w = image1.shape
    padded1 = np.pad(image1, radius, mode="reflect")
    padded2 = np.pad(image2, radius, mode="reflect")

    shape = (h, w, window_size, window_size)
    strides1 = padded1.strides * 2
    strides2 = padded2.strides * 2

    win1 = np.lib.stride_tricks.as_strided(padded1, shape=shape, strides=strides1)
    win2 = np.lib.stride_tricks.as_strided(padded2, shape=shape, strides=strides2)

    c1 = (0.01 * data_range) ** 2
    c2 = (0.03 * data_range) ** 2

    mu1 = np.einsum("ijkl,kl->ij", win1, window)
    mu2 = np.einsum("ijkl,kl->ij", win2, window)

    mu1_sq = mu1 * mu1
    mu2_sq = mu2 * mu2
    mu1_mu2 = mu1 * mu2

    sigma1_sq = np.einsum("ijkl,kl->ij", win1 * win1, window) - mu1_sq
    sigma2_sq = np.einsum("ijkl,kl->ij", win2 * win2, window) - mu2_sq
    sigma12 = np.einsum("ijkl,kl->ij", win1 * win2, window) - mu1_mu2

    sigma1_sq = np.maximum(sigma1_sq, 0.0)
    sigma2_sq = np.maximum(sigma2_sq, 0.0)

    numerator = (2.0 * mu1_mu2 + c1) * (2.0 * sigma12 + c2)
    denominator = (mu1_sq + mu2_sq + c1) * (sigma1_sq + sigma2_sq + c2)
    return float(np.mean(numerator / denominator))


def moments(image: np.ndarray, order: int = 3) -> np.ndarray:
    img = _as_float_image(image)
    order = int(order)
    if order < 0:
        raise ValueError("order must be non-negative")

    native = _call_native_array_op("hala_measure_moments", (img,), _ctypes.c_int32(order))
    if native is not None:
        return native
    return _moments_py(img, order=order)


def centroid(image: np.ndarray) -> Tuple[float, float]:
    img = _as_float_image(image)
    native = _call_native_centroid(img)
    if native is not None:
        return native
    return _centroid_py(img)


def inertia_tensor(image: np.ndarray) -> np.ndarray:
    img = _as_float_image(image)
    native = _call_native_array_op("hala_measure_inertia_tensor", (img,))
    if native is not None:
        return native
    return _inertia_tensor_py(img)


def perimeter(binary_image: np.ndarray) -> float:
    img = _as_binary_image(binary_image)
    native = _call_native_scalar_op("hala_measure_binary_perimeter", (img,))
    if native is not None and np.isfinite(native):
        return native
    return _perimeter_py(img)


def area(binary_image: np.ndarray) -> int:
    img = np.asarray(binary_image, dtype=np.float64)
    native = _call_native_int64_op("hala_measure_binary_area", (img,))
    if native is not None and native >= 0:
        return native
    return int(np.sum(img > 0.0))


def circularity(binary_image: np.ndarray) -> float:
    img = _as_binary_image(binary_image)
    native = _call_native_scalar_op("hala_measure_binary_circularity", (img,))
    if native is not None and np.isfinite(native):
        return native

    binary_area = area(img)
    binary_perimeter = perimeter(img)
    if binary_perimeter == 0.0:
        return 0.0
    return float(4.0 * np.pi * binary_area / (binary_perimeter ** 2))


def mse(image1: np.ndarray, image2: np.ndarray) -> float:
    img1, img2 = _ensure_same_shape(image1, image2)
    native = _call_native_scalar_op("hala_measure_mse", (img1, img2))
    if native is not None and np.isfinite(native):
        return native
    return _mse_py(img1, img2)


def psnr(image1: np.ndarray, image2: np.ndarray, data_range: float = None) -> float:
    img1, img2 = _ensure_same_shape(image1, image2)
    actual_data_range = _infer_data_range(img1) if data_range is None else float(data_range)

    native = _call_native_scalar_op(
        "hala_measure_psnr",
        (img1, img2),
        _ctypes.c_double(actual_data_range),
    )
    if native is not None and (np.isfinite(native) or np.isinf(native)):
        return native

    mse_val = _mse_py(img1, img2)
    if mse_val == 0.0:
        return float("inf")
    return float(10.0 * np.log10((actual_data_range ** 2) / mse_val))


def ssim(
    image1: np.ndarray,
    image2: np.ndarray,
    data_range: float = None,
    window_size: int = 7,
) -> float:
    img1, img2 = _ensure_same_shape(image1, image2)
    actual_window_size = _validate_window_size(window_size)

    if img1.ndim == 3:
        values = [
            ssim(
                img1[:, :, channel],
                img2[:, :, channel],
                data_range=data_range,
                window_size=actual_window_size,
            )
            for channel in range(img1.shape[2])
        ]
        return float(np.mean(values))

    if img1.ndim != 2:
        raise ValueError("ssim expects a 2D or 3D image")

    actual_data_range = _infer_data_range(img1) if data_range is None else float(data_range)
    native = _call_native_scalar_op(
        "hala_measure_ssim",
        (img1, img2),
        _ctypes.c_double(actual_data_range),
        _ctypes.c_int32(actual_window_size),
    )
    if native is not None and np.isfinite(native):
        return native

    return _ssim_2d_py(
        img1,
        img2,
        data_range=actual_data_range,
        window_size=actual_window_size,
    )
