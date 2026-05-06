"""
HaLa 图像处理 - 图像读写

提供图像读取、保存、显示等功能。
原生支持 PPM/PGM/BMP 格式（纯 numpy 实现），PNG/JPEG 通过可选 PIL 支持。
"""

import ctypes
import numpy as np
import re
from pathlib import Path
from typing import Any, Dict, Optional, Tuple, Union
import os
import struct

from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
from hala.image.color import (
    build_color_space_table,
    compute_precision_card,
    convert_pixel_object,
    describe_color_space,
    make_pixel_object,
)
from hala.image.foundation import ImageDatasetSamplePackage, audit_image_foundation_quartet
from hala.image._surface import get_c_library as _get_c_lib


_HALA_MAX_NDIM = 32
_HALA_F32 = 0
_HALA_F64 = 1
_HALA_U8 = 6

_HALA_CS_GRAY = 0
_HALA_CS_RGB = 1
_HALA_CS_SRGB = 2
_HALA_CS_BGR = 3
_HALA_CS_RGBA = 4
_HALA_CS_BGRA = 5
_HALA_CS_HSV = 6
_HALA_CS_HSL = 7
_HALA_CS_XYZ = 8
_HALA_CS_LAB = 9
_HALA_CS_LUV = 10
_HALA_CS_YCBCR601 = 11
_HALA_CS_YCBCR709 = 12
_HALA_CS_YCBCR2020 = 13
_HALA_CS_YUV = 14
_HALA_CS_CMY = 15
_HALA_CS_CMYK = 16
_HALA_CS_LCH = 17
_HALA_CS_OKLAB = 18
_HALA_CS_OKLCH = 19
_HALA_CS_REC2020 = 20
_HALA_CS_DISPLAYP3 = 21
_HALA_CS_ADOBERGB = 22
_HALA_CS_PROPHOTO = 23

_HALA_IMG_FMT_BMP = 1
_HALA_IMG_FMT_TGA = 2
_HALA_IMG_FMT_PPM = 3
_HALA_IMG_FMT_PGM = 4
_HALA_IMG_FMT_PBM = 5
_HALA_IMG_FMT_QOI = 6

_HALA_STATUS_OK = 0

_HALA_NATIVE_IMAGE_IO_CONFIGURED = False

_HALA_NUMPY_DTYPE_FROM_CODE = {
    _HALA_F32: np.dtype(np.float32),
    _HALA_F64: np.dtype(np.float64),
    _HALA_U8: np.dtype(np.uint8),
}

_HALA_IMAGE_FORMAT_CODES = {
    'bmp': _HALA_IMG_FMT_BMP,
    'tga': _HALA_IMG_FMT_TGA,
    'ppm': _HALA_IMG_FMT_PPM,
    'pgm': _HALA_IMG_FMT_PGM,
    'pbm': _HALA_IMG_FMT_PBM,
    'qoi': _HALA_IMG_FMT_QOI,
}

_HALA_COLORSPACE_NAMES = {
    _HALA_CS_GRAY: 'gray',
    _HALA_CS_RGB: 'rgb',
    _HALA_CS_SRGB: 'srgb',
    _HALA_CS_BGR: 'bgr',
    _HALA_CS_RGBA: 'rgba',
    _HALA_CS_BGRA: 'bgra',
    _HALA_CS_HSV: 'hsv',
    _HALA_CS_HSL: 'hsl',
    _HALA_CS_XYZ: 'xyz',
    _HALA_CS_LAB: 'lab',
    _HALA_CS_LUV: 'luv',
    _HALA_CS_YCBCR601: 'ycbcr601',
    _HALA_CS_YCBCR709: 'ycbcr709',
    _HALA_CS_YCBCR2020: 'ycbcr2020',
    _HALA_CS_YUV: 'yuv',
    _HALA_CS_CMY: 'cmy',
    _HALA_CS_CMYK: 'cmyk',
    _HALA_CS_LCH: 'lch',
    _HALA_CS_OKLAB: 'oklab',
    _HALA_CS_OKLCH: 'oklch',
    _HALA_CS_REC2020: 'rec2020',
    _HALA_CS_DISPLAYP3: 'displayp3',
    _HALA_CS_ADOBERGB: 'adobergb',
    _HALA_CS_PROPHOTO: 'prophoto',
}
_HALA_COLORSPACE_CODES = {name: code for code, name in _HALA_COLORSPACE_NAMES.items()}
_HALA_FORMAT_NAME_BY_CODE = {code: name.upper() for name, code in _HALA_IMAGE_FORMAT_CODES.items()}

_PORTABLE_ANYMAP_FORMATS = frozenset({'pbm', 'pgm', 'ppm', 'pnm'})
_PORTABLE_ANYMAP_MAGIC_TO_FORMAT = {
    b'P1': 'pbm',
    b'P2': 'pgm',
    b'P3': 'ppm',
    b'P4': 'pbm',
    b'P5': 'pgm',
    b'P6': 'ppm',
}
_NATIVE_READ_FORMATS = frozenset({'bmp', 'pbm', 'pgm', 'ppm', 'qoi', 'tga'})
_NATIVE_WRITE_FORMATS = frozenset({'bmp', 'pbm', 'pgm', 'ppm', 'qoi', 'tga'})
_IMAGE_WORKSPACE_TARGETS = (
    'desktop_shell.workspace',
    'task_scheduler',
    'project_space',
)

_PIL_MODE_TO_COLORSPACE = {
    '1': 'gray',
    'L': 'gray',
    'LA': 'rgba',
    'P': 'srgb',
    'RGB': 'srgb',
    'RGBA': 'rgba',
    'CMYK': 'cmyk',
    'YCBCR': 'ycbcr601',
    'LAB': 'lab',
    'HSV': 'hsv',
    'I': 'gray',
    'I;16': 'gray',
    'F': 'gray',
}
_PIL_MODE_TO_DTYPE = {
    '1': 'bool',
    'L': 'uint8',
    'LA': 'uint8',
    'P': 'uint8',
    'RGB': 'uint8',
    'RGBA': 'uint8',
    'CMYK': 'uint8',
    'YCbCr': 'uint8',
    'LAB': 'uint8',
    'HSV': 'uint8',
    'I': 'int32',
    'I;16': 'uint16',
    'F': 'float32',
}
_DTYPE_TO_BITS_PER_CHANNEL = {
    'bool': 1,
    'uint8': 8,
    'int8': 8,
    'uint16': 16,
    'int16': 16,
    'uint32': 32,
    'int32': 32,
    'float32': 32,
    'uint64': 64,
    'int64': 64,
    'float64': 64,
}


class _HalaArray(ctypes.Structure):
    _fields_ = [
        ('data', ctypes.c_void_p),
        ('shape', ctypes.c_int64 * _HALA_MAX_NDIM),
        ('strides', ctypes.c_int64 * _HALA_MAX_NDIM),
        ('ndim', ctypes.c_int32),
        ('size', ctypes.c_int64),
        ('dtype', ctypes.c_int32),
        ('refcount', ctypes.c_int32),
        ('flags', ctypes.c_uint32),
        ('base', ctypes.c_void_p),
    ]


class _HalaMetadataEntry(ctypes.Structure):
    _fields_ = [
        ('key', ctypes.c_char * 64),
        ('value', ctypes.c_char * 256),
    ]


class _HalaImageMetadata(ctypes.Structure):
    _fields_ = [
        ('width', ctypes.c_int64),
        ('height', ctypes.c_int64),
        ('channels', ctypes.c_int32),
        ('bits_per_channel', ctypes.c_int32),
        ('pixel_dtype', ctypes.c_int32),
        ('colorspace', ctypes.c_int32),
        ('source_format', ctypes.c_int32),
        ('file_size_bytes', ctypes.c_int64),
        ('filename', ctypes.c_char * 512),
        ('dpi_x', ctypes.c_double),
        ('dpi_y', ctypes.c_double),
        ('entries', _HalaMetadataEntry * 64),
        ('num_entries', ctypes.c_int32),
    ]


class _HalaImageObj(ctypes.Structure):
    _fields_ = [
        ('data', ctypes.POINTER(_HalaArray)),
        ('metadata', _HalaImageMetadata),
        ('colorspace', ctypes.c_int32),
        ('refcount', ctypes.c_int32),
    ]


def _configure_native_image_io_api(lib):
    global _HALA_NATIVE_IMAGE_IO_CONFIGURED
    if _HALA_NATIVE_IMAGE_IO_CONFIGURED:
        return lib

    required = (
        'hala_image_read_memory',
        'hala_image_write_memory',
        'hala_image_obj_create',
        'hala_image_obj_decref',
        'hala_array_from_data',
        'hala_array_decref',
        'hala_free',
    )
    if any(not hasattr(lib, name) for name in required):
        return None

    lib.hala_image_read_memory.argtypes = [
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_size_t,
        ctypes.c_int32,
    ]
    lib.hala_image_read_memory.restype = ctypes.POINTER(_HalaImageObj)

    lib.hala_image_write_memory.argtypes = [
        ctypes.POINTER(_HalaImageObj),
        ctypes.c_int32,
        ctypes.POINTER(ctypes.POINTER(ctypes.c_uint8)),
        ctypes.POINTER(ctypes.c_size_t),
    ]
    lib.hala_image_write_memory.restype = ctypes.c_int32

    lib.hala_image_obj_create.argtypes = [
        ctypes.POINTER(_HalaArray),
        ctypes.c_int32,
    ]
    lib.hala_image_obj_create.restype = ctypes.POINTER(_HalaImageObj)

    lib.hala_image_obj_decref.argtypes = [ctypes.POINTER(_HalaImageObj)]
    lib.hala_image_obj_decref.restype = None

    lib.hala_array_from_data.argtypes = [
        ctypes.c_void_p,
        ctypes.c_int32,
        ctypes.POINTER(ctypes.c_int64),
        ctypes.c_int32,
    ]
    lib.hala_array_from_data.restype = ctypes.POINTER(_HalaArray)

    lib.hala_array_decref.argtypes = [ctypes.POINTER(_HalaArray)]
    lib.hala_array_decref.restype = None

    lib.hala_free.argtypes = [ctypes.c_void_p]
    lib.hala_free.restype = None

    _HALA_NATIVE_IMAGE_IO_CONFIGURED = True
    return lib


def _get_native_image_io_lib():
    lib = _get_c_lib()
    if lib is None:
        return None
    try:
        return _configure_native_image_io_api(lib)
    except Exception:
        return None


def _decode_c_string(raw: bytes) -> str:
    return bytes(raw).split(b'\x00', 1)[0].decode('utf-8', errors='ignore')


def _hala_array_to_numpy(handle) -> np.ndarray:
    if not handle:
        raise ValueError('null hala_array_t handle')

    array_view = handle.contents
    np_dtype = _HALA_NUMPY_DTYPE_FROM_CODE.get(int(array_view.dtype))
    if np_dtype is None:
        raise TypeError(f'unsupported HaLa image dtype code: {array_view.dtype}')

    size = int(array_view.size)
    nbytes = size * np_dtype.itemsize
    raw = ctypes.string_at(array_view.data, nbytes)
    dense = np.frombuffer(raw, dtype=np_dtype, count=size).copy()
    shape = tuple(int(array_view.shape[index]) for index in range(int(array_view.ndim)))
    if not shape:
        return dense.reshape(())
    return dense.reshape(shape)


def _native_image_metadata(image_handle) -> Dict[str, object]:
    meta = image_handle.contents.metadata
    entry_count = max(0, min(int(meta.num_entries), len(meta.entries)))
    entries = {}
    for index in range(entry_count):
        key = _decode_c_string(meta.entries[index].key)
        if not key:
            continue
        entries[key] = _decode_c_string(meta.entries[index].value)
    return {
        'width': int(meta.width),
        'height': int(meta.height),
        'channels': int(meta.channels),
        'bits_per_channel': int(meta.bits_per_channel),
        'pixel_dtype': int(meta.pixel_dtype),
        'colorspace': int(meta.colorspace),
        'source_format': int(meta.source_format),
        'file_size_bytes': int(meta.file_size_bytes),
        'filename': _decode_c_string(meta.filename),
        'dpi_x': float(meta.dpi_x),
        'dpi_y': float(meta.dpi_y),
        'entries': entries,
    }


def _native_colorspace_name(code: object) -> Optional[str]:
    try:
        return _HALA_COLORSPACE_NAMES[int(code)]
    except (KeyError, TypeError, ValueError):
        return None


def _native_format_name(code: object) -> Optional[str]:
    try:
        return _HALA_FORMAT_NAME_BY_CODE[int(code)]
    except (KeyError, TypeError, ValueError):
        return None


def _infer_colorspace_from_mode(mode: object) -> Optional[str]:
    if not isinstance(mode, str):
        return None
    mode_key = mode.upper()
    if mode_key in {'P1', 'P2', 'P4', 'P5'}:
        return 'gray'
    if mode_key in {'P3', 'P6'}:
        return 'srgb'
    return _PIL_MODE_TO_COLORSPACE.get(mode_key)


def _infer_colorspace_from_shape(image: np.ndarray) -> Optional[str]:
    arr = np.asarray(image)
    if arr.ndim == 2:
        return 'gray'
    if arr.ndim != 3:
        return None
    channel_count = int(arr.shape[2])
    if channel_count == 1:
        return 'gray'
    if channel_count == 3:
        return 'srgb'
    if channel_count == 4:
        return 'rgba'
    return None


def _infer_colorspace_from_info(info: Dict[str, Any]) -> Optional[str]:
    colorspace = info.get('colorspace')
    if isinstance(colorspace, str) and colorspace:
        return colorspace

    mode_colorspace = _infer_colorspace_from_mode(info.get('mode'))
    if mode_colorspace is not None:
        return mode_colorspace

    channels = info.get('channels')
    if channels == 1:
        return 'gray'
    if channels == 3:
        return 'srgb'
    if channels == 4:
        return 'rgba'
    return None


def _dtype_name_from_numpy(array: np.ndarray) -> str:
    return str(np.asarray(array).dtype)


def _bits_per_channel_from_dtype_name(dtype_name: str) -> Optional[int]:
    return _DTYPE_TO_BITS_PER_CHANNEL.get(dtype_name)


def _pixels_per_meter_to_dpi(ppm: int) -> Optional[float]:
    if ppm <= 0:
        return None
    return float(ppm) * 0.0254


def _bmp_mode_and_channels(bits_per_pixel: int) -> Optional[Tuple[str, int]]:
    if bits_per_pixel == 8:
        return 'L', 1
    if bits_per_pixel == 24:
        return 'RGB', 3
    if bits_per_pixel == 32:
        return 'RGBA', 4
    return None


def _fast_bmp_info(path: str) -> Optional[Dict[str, Any]]:
    try:
        with open(path, 'rb') as f:
            header = f.read(54)
    except (IOError, OSError):
        return None

    if len(header) < 54 or header[:2] != b'BM':
        return None

    header_size = struct.unpack_from('<I', header, 14)[0]
    if header_size < 40:
        return None

    width = struct.unpack_from('<i', header, 18)[0]
    height = struct.unpack_from('<i', header, 22)[0]
    bits_per_pixel = struct.unpack_from('<H', header, 28)[0]
    compression = struct.unpack_from('<I', header, 30)[0]
    x_ppm = struct.unpack_from('<i', header, 38)[0]
    y_ppm = struct.unpack_from('<i', header, 42)[0]

    if width <= 0 or height == 0 or compression not in (0, 3):
        return None

    mode_and_channels = _bmp_mode_and_channels(bits_per_pixel)
    if mode_and_channels is None:
        return None

    mode, channels = mode_and_channels
    info: Dict[str, Any] = {
        'shape': (abs(height), width),
        'channels': channels,
        'dtype': 'uint8',
        'bits_per_channel': bits_per_pixel // channels,
        'bpp': bits_per_pixel,
        'mode': mode,
        'source_format': 'BMP',
        'source_format_code': _HALA_IMG_FMT_BMP,
    }

    inferred_colorspace = _infer_colorspace_from_info(info)
    if inferred_colorspace is not None:
        info['colorspace'] = inferred_colorspace
        info['colorspace_code'] = _HALA_COLORSPACE_CODES.get(inferred_colorspace)

    dpi_x = _pixels_per_meter_to_dpi(x_ppm)
    dpi_y = _pixels_per_meter_to_dpi(y_ppm)
    if dpi_x is not None or dpi_y is not None:
        info['dpi'] = (float(dpi_x or 0.0), float(dpi_y or 0.0))

    return info


def _colorspace_uses_unit_interval(record) -> bool:
    mins = np.asarray(record.channel_min, dtype=np.float64)
    maxs = np.asarray(record.channel_max, dtype=np.float64)
    return bool(np.allclose(mins, 0.0) and np.allclose(maxs, 1.0))


def _coerce_image_for_colorspace(image: np.ndarray, record) -> np.ndarray:
    array = np.asarray(image)

    if array.ndim == 2:
        if record.channels != 1:
            raise ValueError(
                f"colorspace {record.identifier} expects {record.channels} channels but received a 2D image"
            )
    elif array.ndim == 3:
        if int(array.shape[2]) != int(record.channels):
            raise ValueError(
                f"colorspace {record.identifier} expects {record.channels} channels but received {array.shape[2]}"
            )
    else:
        raise ValueError('image metadata package builder expects a 2D grayscale or 3D channel-last image')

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


def _representative_pixel_values(image: np.ndarray, record, strategy: str) -> np.ndarray:
    prepared = _coerce_image_for_colorspace(image, record)
    strategy_key = str(strategy).strip().lower()

    if prepared.ndim == 2:
        if strategy_key == 'center':
            values = np.asarray([prepared[prepared.shape[0] // 2, prepared.shape[1] // 2]], dtype=np.float64)
        elif strategy_key == 'mean':
            values = np.asarray([float(np.nanmean(prepared))], dtype=np.float64)
        else:
            raise ValueError(f"unsupported representative strategy: {strategy}")
    else:
        if strategy_key == 'center':
            values = prepared[prepared.shape[0] // 2, prepared.shape[1] // 2, :].astype(np.float64, copy=True)
        elif strategy_key == 'mean':
            values = np.nanmean(prepared.reshape(-1, record.channels), axis=0)
        else:
            raise ValueError(f"unsupported representative strategy: {strategy}")

    values = np.asarray(values, dtype=np.float64)
    # Preserve infinities so PixelObject keeps the colorspace-specific clip/diagnostic path.
    values = np.where(np.isnan(values), 0.0, values)
    return values


def _resolve_source_colorspace(image: np.ndarray, info: Dict[str, Any], requested: Optional[str]):
    candidates = []
    if requested is not None:
        candidates.append((requested, False))
    else:
        info_candidate = _infer_colorspace_from_info(info)
        if info_candidate is not None:
            candidates.append((info_candidate, True))
        shape_candidate = _infer_colorspace_from_shape(image)
        if shape_candidate is not None and shape_candidate != info_candidate:
            candidates.append((shape_candidate, True))

    for candidate, inferred in candidates:
        try:
            record = describe_color_space(candidate)
        except ValueError:
            continue

        if image.ndim == 2 and record.channels == 1:
            return record, inferred
        if image.ndim == 3 and int(image.shape[2]) == int(record.channels):
            return record, inferred

    raise ValueError(
        'unable to resolve a formal colorspace for the image; pass source_colorspace explicitly'
    )


def _canonical_sample_id(value: str) -> str:
    collapsed = re.sub(r'[^a-z0-9]+', '_', value.strip().lower())
    collapsed = collapsed.strip('_')
    return collapsed or 'image_io_metadata_sample'


def _plain_metadata_entry_value(value: Any) -> Any:
    if isinstance(value, np.ndarray):
        return [_plain_metadata_entry_value(item) for item in value.tolist()]
    if isinstance(value, np.generic):
        return value.item()
    if isinstance(value, dict):
        return {
            str(key): _plain_metadata_entry_value(item)
            for key, item in sorted(value.items(), key=lambda pair: str(pair[0]))
        }
    if isinstance(value, tuple):
        return tuple(_plain_metadata_entry_value(item) for item in value)
    if isinstance(value, list):
        return [_plain_metadata_entry_value(item) for item in value]
    return value


def _stable_metadata_entries(entries: Dict[str, Any]) -> Dict[str, Any]:
    return {
        str(key): _plain_metadata_entry_value(value)
        for key, value in sorted(entries.items(), key=lambda pair: str(pair[0]))
    }


def _diagnostic(code: str, severity: DiagnosticSeverity, message: str, **context: Any) -> DiagnosticRecord:
    return DiagnosticRecord(code=code, severity=severity, message=message, context=context)


def _native_default_image(image: np.ndarray, metadata: Dict[str, object]) -> np.ndarray:
    bits_per_channel = int(metadata.get('bits_per_channel', 0) or 0)
    if bits_per_channel <= 8:
        return _to_uint8(image)
    if bits_per_channel <= 16:
        return (np.clip(image, 0.0, 1.0) * 65535.0 + 0.5).astype(np.uint16)
    return np.array(image, copy=True)


def _native_read_image(path: str, fmt: str):
    lib = _get_native_image_io_lib()
    fmt_code = _HALA_IMAGE_FORMAT_CODES.get(fmt)
    if lib is None or fmt_code is None:
        return None

    with open(path, 'rb') as f:
        raw = f.read()
    if not raw:
        raise ValueError(f"empty image file: '{path}'")

    buffer = (ctypes.c_uint8 * len(raw)).from_buffer_copy(raw)
    image_handle = lib.hala_image_read_memory(
        buffer,
        ctypes.c_size_t(len(raw)),
        ctypes.c_int32(fmt_code),
    )
    if not image_handle:
        return None

    try:
        image = _hala_array_to_numpy(image_handle.contents.data)
        metadata = _native_image_metadata(image_handle)
        return image, metadata
    finally:
        lib.hala_image_obj_decref(image_handle)


def _native_colorspace_for_image(image: np.ndarray) -> int:
    if image.ndim == 2:
        return _HALA_CS_GRAY
    if image.shape[2] == 1:
        return _HALA_CS_GRAY
    return _HALA_CS_SRGB


def _native_write_image(path: str, image: np.ndarray, fmt: str) -> bool:
    lib = _get_native_image_io_lib()
    fmt_code = _HALA_IMAGE_FORMAT_CODES.get(fmt)
    if lib is None or fmt_code is None:
        return False

    source = np.asarray(image)
    if fmt == 'pbm':
        native = np.ascontiguousarray(_prepare_pbm_bitmap(source).astype(np.uint8) * 255)
    else:
        native = np.ascontiguousarray(_to_uint8(source))
    if native.ndim not in (2, 3):
        raise ValueError('native image writer expects a 2D or 3D array')
    if native.ndim == 3:
        allowed_channels = (1, 2, 3, 4) if fmt in ('pgm', 'pbm') else (1, 3, 4)
        if native.shape[2] not in allowed_channels:
            raise ValueError(f'native {fmt} writer does not support {native.shape[2]} channels')

    shape = (ctypes.c_int64 * native.ndim)(*(int(dim) for dim in native.shape))
    array_handle = lib.hala_array_from_data(
        native.ctypes.data_as(ctypes.c_void_p),
        ctypes.c_int32(native.ndim),
        shape,
        ctypes.c_int32(_HALA_U8),
    )
    if not array_handle:
        raise RuntimeError('failed to create native image array')

    image_handle = None
    out_data = ctypes.POINTER(ctypes.c_uint8)()
    out_len = ctypes.c_size_t(0)
    payload = None
    try:
        image_handle = lib.hala_image_obj_create(
            array_handle,
            ctypes.c_int32(_native_colorspace_for_image(native)),
        )
        if not image_handle:
            raise RuntimeError('failed to create native image object')

        status = lib.hala_image_write_memory(
            image_handle,
            ctypes.c_int32(fmt_code),
            ctypes.byref(out_data),
            ctypes.byref(out_len),
        )
        if status != _HALA_STATUS_OK:
            raise ValueError(f'native image writer failed with status={status}')
        payload = ctypes.string_at(out_data, int(out_len.value))
    finally:
        if out_data:
            lib.hala_free(out_data)
        if image_handle:
            lib.hala_image_obj_decref(image_handle)
        if array_handle:
            lib.hala_array_decref(array_handle)

    with open(path, 'wb') as f:
        f.write(payload)
    return True


# ============ 原生格式读取 ============

def _portable_anymap_format_from_magic(magic: bytes) -> Optional[str]:
    return _PORTABLE_ANYMAP_MAGIC_TO_FORMAT.get(magic)


def _read_next_portable_anymap_tokens(file_obj):
    while True:
        line = file_obj.readline()
        if not line:
            raise ValueError("鏂囦欢鎰忓缁撴潫")
        line = line.partition(b'#')[0].strip()
        if not line:
            continue
        tokens = line.split()
        if tokens:
            return tokens


def _read_portable_anymap_header(file_obj, magic: bytes) -> Tuple[str, int, int, Optional[int]]:
    fmt = _portable_anymap_format_from_magic(magic)
    if fmt is None:
        raise ValueError(f"涓嶆敮鎸佺殑 PNM 鏍煎紡: {magic}")

    required_tokens = 2 if fmt == 'pbm' else 3
    header_tokens = []
    while len(header_tokens) < required_tokens:
        header_tokens.extend(_read_next_portable_anymap_tokens(file_obj))

    width = int(header_tokens[0])
    height = int(header_tokens[1])
    maxval = None if fmt == 'pbm' else int(header_tokens[2])
    return fmt, width, height, maxval


def _read_portable_anymap(path: str) -> np.ndarray:
    with open(path, 'rb') as f:
        magic = f.readline().strip()
        fmt, width, height, maxval = _read_portable_anymap_header(f, magic)

        if fmt == 'pbm':
            if magic == b'P1':
                data = []
                while len(data) < width * height:
                    tokens = _read_next_portable_anymap_tokens(f)
                    data.extend(int(token) for token in tokens)
                bitmap = np.array(data[:width * height], dtype=np.uint8).reshape(height, width)
                return bitmap * np.uint8(255)

            row_bytes = (width + 7) // 8
            raw = f.read(row_bytes * height)
            if len(raw) < row_bytes * height:
                raise ValueError('PBM file data is incomplete')
            bitmap = np.zeros((height, width), dtype=np.uint8)
            for y in range(height):
                row = raw[y * row_bytes:(y + 1) * row_bytes]
                for x in range(width):
                    bit = (row[x // 8] >> (7 - (x % 8))) & 1
                    bitmap[y, x] = 255 if bit else 0
            return bitmap

        dtype = np.uint8 if maxval < 256 else np.uint16

        if magic == b'P2':
            data = []
            while len(data) < width * height:
                tokens = _read_next_portable_anymap_tokens(f)
                data.extend(int(token) for token in tokens)
            return np.array(data[:width * height], dtype=dtype).reshape(height, width)

        if magic == b'P3':
            data = []
            while len(data) < width * height * 3:
                tokens = _read_next_portable_anymap_tokens(f)
                data.extend(int(token) for token in tokens)
            return np.array(data[:width * height * 3], dtype=dtype).reshape(height, width, 3)

        if magic == b'P5':
            bytes_per_pixel = 2 if maxval >= 256 else 1
            raw = f.read(width * height * bytes_per_pixel)
            if bytes_per_pixel == 2:
                return np.frombuffer(raw, dtype='>u2').reshape(height, width).astype(np.uint16)
            return np.frombuffer(raw, dtype=np.uint8).reshape(height, width)

        bytes_per_pixel = 2 if maxval >= 256 else 1
        raw = f.read(width * height * 3 * bytes_per_pixel)
        if bytes_per_pixel == 2:
            return np.frombuffer(raw, dtype='>u2').reshape(height, width, 3).astype(np.uint16)
        return np.frombuffer(raw, dtype=np.uint8).reshape(height, width, 3)


def _read_ppm_pgm(path: str) -> np.ndarray:
    """
    原生读取 PPM (P3/P6) 和 PGM (P2/P5) 格式

    支持:
    - P2: ASCII PGM (灰度)
    - P3: ASCII PPM (彩色)
    - P5: 二进制 PGM (灰度)
    - P6: 二进制 PPM (彩色)

    参数
    ----
    path : str
        文件路径

    返回
    ----
    image : ndarray
        图像数组
    """
    with open(path, 'rb') as f:
        # 读取 magic number
        magic = f.readline().strip()
        if magic not in (b'P2', b'P3', b'P5', b'P6'):
            raise ValueError(f"不支持的 PNM 格式: {magic}")

        # 跳过注释行
        def _read_next_token(file_obj):
            """读取下一个非注释 token"""
            while True:
                line = file_obj.readline()
                if not line:
                    raise ValueError("文件意外结束")
                line = line.strip()
                if line.startswith(b'#'):
                    continue
                tokens = line.split()
                if tokens:
                    return tokens

        # 读取宽度和高度
        header_tokens = []
        while len(header_tokens) < 3:
            tokens = _read_next_token(f)
            header_tokens.extend(tokens)

        width = int(header_tokens[0])
        height = int(header_tokens[1])
        maxval = int(header_tokens[2])

        dtype = np.uint8 if maxval < 256 else np.uint16

        if magic == b'P2':
            # ASCII PGM
            data = []
            while len(data) < width * height:
                line = f.readline()
                if not line:
                    break
                line = line.strip()
                if line.startswith(b'#'):
                    continue
                data.extend(int(x) for x in line.split())
            image = np.array(data[:width * height], dtype=dtype).reshape(height, width)

        elif magic == b'P3':
            # ASCII PPM
            data = []
            while len(data) < width * height * 3:
                line = f.readline()
                if not line:
                    break
                line = line.strip()
                if line.startswith(b'#'):
                    continue
                data.extend(int(x) for x in line.split())
            image = np.array(data[:width * height * 3], dtype=dtype).reshape(height, width, 3)

        elif magic == b'P5':
            # 二进制 PGM
            bytes_per_pixel = 2 if maxval >= 256 else 1
            raw = f.read(width * height * bytes_per_pixel)
            if bytes_per_pixel == 2:
                image = np.frombuffer(raw, dtype='>u2').reshape(height, width).astype(np.uint16)
            else:
                image = np.frombuffer(raw, dtype=np.uint8).reshape(height, width)

        elif magic == b'P6':
            # 二进制 PPM
            bytes_per_pixel = 2 if maxval >= 256 else 1
            raw = f.read(width * height * 3 * bytes_per_pixel)
            if bytes_per_pixel == 2:
                image = np.frombuffer(raw, dtype='>u2').reshape(height, width, 3).astype(np.uint16)
            else:
                image = np.frombuffer(raw, dtype=np.uint8).reshape(height, width, 3)

    return image


def _prepare_pgm_pixels(image: np.ndarray) -> np.ndarray:
    img = _to_uint8(image)
    if img.ndim == 2:
        return img
    if img.ndim != 3:
        raise ValueError('PGM writer expects a 2D grayscale image or a 3D image with channels')
    if img.shape[2] == 1:
        return img[:, :, 0]
    if img.shape[2] >= 3:
        gray = np.rint(
            0.299 * img[:, :, 0].astype(np.float64) +
            0.587 * img[:, :, 1].astype(np.float64) +
            0.114 * img[:, :, 2].astype(np.float64)
        )
        return gray.clip(0, 255).astype(np.uint8)
    return img[:, :, 0]


def _prepare_ppm_pixels(image: np.ndarray) -> np.ndarray:
    img = _to_uint8(image)
    if img.ndim == 2:
        return np.stack([img, img, img], axis=-1)
    if img.ndim != 3:
        raise ValueError('PPM writer expects a 2D grayscale image or a 3D image with channels')
    if img.shape[2] == 1:
        return np.repeat(img, 3, axis=2)
    if img.shape[2] < 3:
        raise ValueError('PPM writer expects at least one grayscale channel or three color channels')
    return img[:, :, :3]


def _portable_anymap_write_format(path: str, image: np.ndarray) -> str:
    ext = os.path.splitext(path)[1].lower()
    if ext == '.ppm':
        return 'ppm'
    if ext == '.pgm':
        return 'pgm'
    if ext != '.pnm':
        raise ValueError(f"unsupported portable anymap extension: {ext}")

    arr = np.asarray(image)
    if arr.ndim == 2:
        return 'pgm'
    if arr.ndim == 3 and arr.shape[2] == 1:
        return 'pgm'
    return 'ppm'


def _write_ppm_pgm(path: str, image: np.ndarray, binary: bool = True):
    """
    原生写入 PPM/PGM 格式

    参数
    ----
    path : str
        输出文件路径
    image : ndarray
        图像数组
    binary : bool
        是否使用二进制格式 (P5/P6 vs P2/P3)
    """
    write_format = _portable_anymap_write_format(path, image)
    if write_format == 'pgm':
        img = _prepare_pgm_pixels(image)
    else:
        img = _prepare_ppm_pixels(image)

    h, w = img.shape[:2]
    maxval = 255

    with open(path, 'wb') as f:
        if write_format == 'pgm':
            # PGM
            if binary:
                f.write(f'P5\n{w} {h}\n{maxval}\n'.encode('ascii'))
                f.write(img.tobytes())
            else:
                f.write(f'P2\n{w} {h}\n{maxval}\n'.encode('ascii'))
                for row in img:
                    line = ' '.join(str(v) for v in row)
                    f.write((line + '\n').encode('ascii'))
        else:
            # PPM
            if binary:
                f.write(f'P6\n{w} {h}\n{maxval}\n'.encode('ascii'))
                f.write(img.tobytes())
            else:
                f.write(f'P3\n{w} {h}\n{maxval}\n'.encode('ascii'))
                for row in img:
                    vals = []
                    for pixel in row:
                        vals.extend(str(v) for v in pixel[:3])
                    f.write((' '.join(vals) + '\n').encode('ascii'))


def _is_binary_like_image(image: np.ndarray) -> bool:
    arr = np.asarray(image)
    if arr.size == 0 or arr.dtype == np.bool_:
        return True

    if np.issubdtype(arr.dtype, np.integer):
        if np.any(arr < 0):
            return False
        max_value = int(arr.max())
        if max_value == 0:
            return True
        normalized = arr.astype(np.float64) / float(max_value)
        return bool(np.all((normalized == 0.0) | (normalized == 1.0)))

    if np.issubdtype(arr.dtype, np.floating):
        finite = np.nan_to_num(arr, nan=0.0, posinf=1.0, neginf=0.0)
        if np.any(finite < 0.0):
            return False
        if np.all(np.isclose(finite, 0.0) | np.isclose(finite, 1.0)):
            return True
        max_value = float(np.max(finite))
        if max_value == 0.0:
            return True
        normalized = finite / max_value
        return bool(np.all(np.isclose(normalized, 0.0) | np.isclose(normalized, 1.0)))

    return False


def _prepare_pbm_bitmap(image: np.ndarray) -> np.ndarray:
    arr = np.asarray(image)
    if arr.ndim == 3:
        if arr.shape[2] == 1:
            gray = arr[:, :, 0]
        elif arr.shape[2] >= 3:
            rgb = _to_float64(arr[:, :, :3])
            gray = 0.299 * rgb[:, :, 0] + 0.587 * rgb[:, :, 1] + 0.114 * rgb[:, :, 2]
        else:
            gray = arr[:, :, 0]
    elif arr.ndim == 2:
        gray = arr
    else:
        raise ValueError('PBM writer expects a 2D grayscale image or a 3D image with channels')

    if _is_binary_like_image(gray):
        if gray.dtype == np.bool_:
            black = gray
        elif np.issubdtype(gray.dtype, np.integer):
            black = gray > 0
        else:
            finite = np.nan_to_num(gray, nan=0.0, posinf=1.0, neginf=0.0)
            black = finite >= 0.5
    else:
        intensity = np.nan_to_num(_to_float64(gray), nan=0.0, posinf=1.0, neginf=0.0)
        black = intensity < 0.5

    return np.ascontiguousarray(black.astype(np.bool_))


def _write_pbm(path: str, image: np.ndarray, binary: bool = True):
    bitmap = _prepare_pbm_bitmap(image)
    h, w = bitmap.shape

    with open(path, 'wb') as f:
        if binary:
            f.write(f'P4\n{w} {h}\n'.encode('ascii'))
            row_bytes = (w + 7) // 8
            packed = bytearray(row_bytes * h)
            for y in range(h):
                row_offset = y * row_bytes
                for x in range(w):
                    if bitmap[y, x]:
                        packed[row_offset + x // 8] |= 1 << (7 - (x % 8))
            f.write(packed)
        else:
            f.write(f'P1\n{w} {h}\n'.encode('ascii'))
            for row in bitmap:
                line = ' '.join('1' if value else '0' for value in row)
                f.write((line + '\n').encode('ascii'))


def _read_bmp(path: str) -> np.ndarray:
    """
    原生读取 BMP 格式（支持 24 位和 8 位未压缩 BMP）

    参数
    ----
    path : str
        文件路径

    返回
    ----
    image : ndarray
        图像数组 (H, W, 3) RGB
    """
    with open(path, 'rb') as f:
        # BMP 文件头 (14 bytes)
        sig = f.read(2)
        if sig != b'BM':
            raise ValueError("不是有效的 BMP 文件")

        file_size = struct.unpack('<I', f.read(4))[0]
        f.read(4)  # reserved
        data_offset = struct.unpack('<I', f.read(4))[0]

        # DIB 头
        dib_size = struct.unpack('<I', f.read(4))[0]
        width = struct.unpack('<i', f.read(4))[0]
        height = struct.unpack('<i', f.read(4))[0]
        planes = struct.unpack('<H', f.read(2))[0]
        bpp = struct.unpack('<H', f.read(2))[0]
        compression = struct.unpack('<I', f.read(4))[0]

        if compression != 0:
            raise ValueError(f"不支持压缩 BMP (compression={compression})")

        # 跳到像素数据
        f.seek(data_offset)

        # 高度为负表示自上而下存储
        top_down = height < 0
        height = abs(height)

        if bpp == 24:
            # 每行字节数（4 字节对齐）
            row_size = ((width * 3 + 3) // 4) * 4
            raw = f.read(row_size * height)
            image = np.zeros((height, width, 3), dtype=np.uint8)
            for y in range(height):
                offset = y * row_size
                for x in range(width):
                    px_offset = offset + x * 3
                    b = raw[px_offset]
                    g = raw[px_offset + 1]
                    r = raw[px_offset + 2]
                    image[y, x] = [r, g, b]

            if not top_down:
                image = image[::-1]

        elif bpp == 32:
            row_size = width * 4
            raw = f.read(row_size * height)
            image = np.zeros((height, width, 3), dtype=np.uint8)
            for y in range(height):
                offset = y * row_size
                for x in range(width):
                    px_offset = offset + x * 4
                    b = raw[px_offset]
                    g = raw[px_offset + 1]
                    r = raw[px_offset + 2]
                    image[y, x] = [r, g, b]

            if not top_down:
                image = image[::-1]

        elif bpp == 8:
            # 读取调色板
            f.seek(14 + dib_size)
            palette = np.zeros((256, 3), dtype=np.uint8)
            for i in range(256):
                bgra = f.read(4)
                if len(bgra) < 4:
                    break
                palette[i] = [bgra[2], bgra[1], bgra[0]]

            f.seek(data_offset)
            row_size = ((width + 3) // 4) * 4
            raw = f.read(row_size * height)
            image = np.zeros((height, width, 3), dtype=np.uint8)
            for y in range(height):
                for x in range(width):
                    idx = raw[y * row_size + x]
                    image[y, x] = palette[idx]

            if not top_down:
                image = image[::-1]
        else:
            raise ValueError(f"不支持 {bpp} 位 BMP")

    return image


def _write_bmp(path: str, image: np.ndarray):
    """
    原生写入 24 位 BMP 格式

    参数
    ----
    path : str
        输出文件路径
    image : ndarray
        图像数组
    """
    img = _to_uint8(image)
    if img.ndim == 2:
        img = np.stack([img, img, img], axis=-1)

    h, w = img.shape[:2]
    row_size = ((w * 3 + 3) // 4) * 4
    padding = row_size - w * 3
    pixel_data_size = row_size * h
    file_size = 54 + pixel_data_size

    with open(path, 'wb') as f:
        # 文件头 (14 bytes)
        f.write(b'BM')
        f.write(struct.pack('<I', file_size))
        f.write(struct.pack('<HH', 0, 0))
        f.write(struct.pack('<I', 54))

        # DIB 头 (40 bytes - BITMAPINFOHEADER)
        f.write(struct.pack('<I', 40))
        f.write(struct.pack('<i', w))
        f.write(struct.pack('<i', h))
        f.write(struct.pack('<H', 1))       # planes
        f.write(struct.pack('<H', 24))      # bpp
        f.write(struct.pack('<I', 0))       # compression
        f.write(struct.pack('<I', pixel_data_size))
        f.write(struct.pack('<i', 2835))    # h resolution (72 DPI)
        f.write(struct.pack('<i', 2835))    # v resolution
        f.write(struct.pack('<I', 0))       # colors
        f.write(struct.pack('<I', 0))       # important colors

        # 像素数据（自下而上，BGR 顺序）
        pad_bytes = b'\x00' * padding
        for y in range(h - 1, -1, -1):
            for x in range(w):
                r, g, b = img[y, x, 0], img[y, x, 1], img[y, x, 2]
                f.write(bytes([b, g, r]))
            if padding > 0:
                f.write(pad_bytes)


# ============ 辅助函数 ============

def _to_uint8(image: np.ndarray) -> np.ndarray:
    """将图像转换为 uint8"""
    out = image.copy()
    if out.dtype in (np.float32, np.float64):
        if out.max() <= 1.0 and out.min() >= 0:
            out = (out * 255.0).clip(0, 255).astype(np.uint8)
        else:
            out = out.clip(0, 255).astype(np.uint8)
    elif out.dtype == np.bool_:
        out = out.astype(np.uint8) * 255
    elif out.dtype == np.uint16:
        out = (out / 257).astype(np.uint8)
    elif out.dtype != np.uint8:
        out = out.clip(0, 255).astype(np.uint8)
    return out


def _to_float64(image: np.ndarray) -> np.ndarray:
    """将图像转换为 float64 [0, 1]"""
    img = image.astype(np.float64)
    if image.dtype == np.uint8:
        img /= 255.0
    elif image.dtype == np.uint16:
        img /= 65535.0
    elif image.dtype == np.bool_:
        pass  # already 0/1
    elif img.max() > 1.0:
        img /= img.max()
    return img


def _detect_format(path: str) -> str:
    """根据文件头和扩展名检测图像格式"""
    ext = os.path.splitext(path)[1].lower()

    # 尝试通过文件头检测
    try:
        with open(path, 'rb') as f:
            header = f.read(18)
            if header[:2] == b'BM':
                return 'bmp'
            if header[:4] == b'qoif':
                return 'qoi'
            if header[:2] in (b'P1', b'P4'):
                return 'pbm'
            if header[:2] in (b'P2', b'P5'):
                return 'pgm'
            if header[:2] in (b'P3', b'P6'):
                return 'ppm'
            if header[:1] in (b'P',):
                # 可能是 PNM 格式，第二个字符是换行前的数字
                return 'pnm'
            if header[:8] == b'\x89PNG\r\n\x1a\n':
                return 'png'
            if header[:2] == b'\xff\xd8':
                return 'jpeg'
            if header[:4] == b'GIF8':
                return 'gif'
            if header[:4] in (b'II\x2a\x00', b'MM\x00\x2a'):
                return 'tiff'
    except (IOError, OSError):
        pass

    # 回退到扩展名
    format_map = {
        '.bmp': 'bmp',
        '.tga': 'tga',
        '.ppm': 'ppm', '.pgm': 'pgm', '.pnm': 'pnm',
        '.pbm': 'pbm',
        '.qoi': 'qoi',
        '.png': 'png',
        '.jpg': 'jpeg', '.jpeg': 'jpeg',
        '.gif': 'gif',
        '.tif': 'tiff', '.tiff': 'tiff',
    }
    return format_map.get(ext, 'unknown')


# ============ 主要 I/O 函数 ============

def imread(path: str, as_gray: bool = False, dtype=None) -> np.ndarray:
    """
    读取图像文件

    原生支持 PPM/PGM/BMP 格式，PNG/JPEG 通过 PIL 或 matplotlib 读取。

    参数
    ----
    path : str
        图像文件路径
    as_gray : bool
        是否转换为灰度图
    dtype : dtype, optional
        输出数据类型。若为 np.float64，输出范围 [0, 1]。

    返回
    ----
    image : ndarray
        图像数组
        - 灰度图: (H, W)
        - 彩色图: (H, W, 3) 或 (H, W, 4)

    示例
    ----
    >>> img = imread('photo.jpg')
    >>> gray = imread('photo.jpg', as_gray=True)
    >>> img_f = imread('photo.bmp', dtype=np.float64)
    """
    fmt = _detect_format(path)
    img = None

    # 原生格式
    if fmt in _NATIVE_READ_FORMATS:
        native_result = _native_read_image(path, fmt)
        if native_result is not None:
            native_img, native_meta = native_result
            img = _native_default_image(native_img, native_meta)
    if img is None and fmt in _PORTABLE_ANYMAP_FORMATS:
        img = _read_portable_anymap(path)
    elif img is None and fmt == 'bmp':
        img = _read_bmp(path)

    # PIL 后端
    if img is None:
        try:
            from PIL import Image as PILImage
            pil_img = PILImage.open(path)
            if pil_img.mode == 'P':
                pil_img = pil_img.convert('RGB')
            elif pil_img.mode == 'LA':
                pil_img = pil_img.convert('RGBA')
            elif pil_img.mode == '1':
                pil_img = pil_img.convert('L')
            elif pil_img.mode == 'I':
                pil_img = pil_img.convert('I;16')
            img = np.array(pil_img)
        except ImportError:
            pass

    # matplotlib 后端
    if img is None:
        try:
            import matplotlib.pyplot as plt
            img = plt.imread(path)
            if img.dtype == np.float32 and img.max() <= 1.0:
                img = (img * 255).astype(np.uint8)
        except ImportError:
            pass

    if img is None:
        raise ImportError(
            f"无法读取 '{path}'。原生支持 PPM/PGM/BMP，"
            "其他格式需要 Pillow 或 matplotlib。"
        )

    # 灰度转换
    if as_gray and img.ndim == 3:
        if img.shape[2] >= 3:
            img = (0.2989 * img[:, :, 0].astype(np.float64) +
                   0.5870 * img[:, :, 1].astype(np.float64) +
                   0.1140 * img[:, :, 2].astype(np.float64))
            if dtype is None:
                dtype = np.float64

    if dtype is not None:
        if dtype in (np.float32, np.float64):
            img = _to_float64(img).astype(dtype)
        else:
            img = img.astype(dtype)

    return img


def imwrite(path: str, image: np.ndarray, quality: int = 95, binary: bool = True, **kwargs):
    """
    保存图像到文件

    原生支持 PPM/PGM/BMP 格式，PNG/JPEG 通过 PIL 保存。

    参数
    ----
    path : str
        输出文件路径
    image : ndarray
        图像数组
    quality : int
        JPEG 质量 (1-100)
    binary : bool
        PPM/PGM 是否使用二进制格式

    示例
    ----
    >>> imwrite('output.ppm', img)
    >>> imwrite('output.bmp', img)
    >>> imwrite('output.png', img)
    >>> imwrite('output.jpg', img, quality=90)
    """
    ext = os.path.splitext(path)[1].lower()

    # 原生格式
    native_fmt = None
    if ext == '.pbm':
        if binary:
            native_fmt = 'pbm'
    elif ext in ('.ppm', '.pgm'):
        if binary:
            native_fmt = ext[1:]
    elif ext == '.pnm':
        if binary:
            native_fmt = _portable_anymap_write_format(path, image)
    else:
        candidate = ext[1:]
        if candidate in _NATIVE_WRITE_FORMATS:
            native_fmt = candidate

    if native_fmt is not None and _native_write_image(path, image, native_fmt):
        return

    if ext == '.pbm':
        _write_pbm(path, image, binary=binary)
        return
    if ext in ('.ppm', '.pgm', '.pnm'):
        _write_ppm_pgm(path, image, binary=binary)
        return
    if ext == '.bmp':
        _write_bmp(path, image)
        return

    # PIL 后端
    out = _to_uint8(image)
    try:
        from PIL import Image as PILImage
        pil_img = PILImage.fromarray(out)
        save_kwargs = dict(kwargs)
        if ext in ('.jpg', '.jpeg'):
            save_kwargs['quality'] = quality
        pil_img.save(path, **save_kwargs)
        return
    except ImportError:
        pass

    # matplotlib 后端
    try:
        import matplotlib.pyplot as plt
        plt.imsave(path, out)
        return
    except ImportError:
        pass

    raise ImportError(
        f"无法保存为 '{ext}' 格式。原生支持 PPM/PGM/BMP，"
        "其他格式需要 Pillow 或 matplotlib。"
    )


def imsave(path: str, image: np.ndarray, **kwargs):
    """imwrite 的别名"""
    return imwrite(path, image, **kwargs)


def imshow(image: np.ndarray, cmap: str = None, title: str = None,
           figsize: Tuple[int, int] = None, colorbar: bool = False, **kwargs):
    """
    显示图像

    参数
    ----
    image : ndarray
        图像数组
    cmap : str, optional
        颜色映射（灰度图使用 'gray'）
    title : str, optional
        图像标题
    figsize : tuple, optional
        图像大小
    colorbar : bool
        是否显示颜色条

    返回
    ----
    fig, ax
        matplotlib 图形对象

    示例
    ----
    >>> imshow(img, title='My Image')
    >>> imshow(gray_img, cmap='gray')
    """
    import matplotlib.pyplot as plt

    if figsize:
        fig, ax = plt.subplots(figsize=figsize)
    else:
        fig, ax = plt.subplots()

    if cmap is None and image.ndim == 2:
        cmap = 'gray'

    display_img = image
    if image.dtype in (np.float32, np.float64):
        if image.ndim == 3:
            display_img = np.clip(image, 0, 1)
    elif image.dtype == np.bool_:
        display_img = image.astype(np.uint8) * 255

    im = ax.imshow(display_img, cmap=cmap, **kwargs)

    if title:
        ax.set_title(title)

    ax.axis('off')

    if colorbar:
        plt.colorbar(im, ax=ax)

    plt.tight_layout()
    return fig, ax


def imshow_compare(*images, titles=None, figsize=None, cmap=None):
    """
    并排显示多张图像进行比较

    参数
    ----
    *images : ndarray
        要比较的图像
    titles : list of str, optional
        每张图像的标题
    figsize : tuple, optional
        总图大小
    cmap : str, optional
        颜色映射

    返回
    ----
    fig, axes
        matplotlib 图形对象

    示例
    ----
    >>> imshow_compare(original, filtered, titles=['原图', '滤波后'])
    """
    import matplotlib.pyplot as plt

    n = len(images)
    if figsize is None:
        figsize = (5 * n, 5)

    fig, axes = plt.subplots(1, n, figsize=figsize)
    if n == 1:
        axes = [axes]

    for i, (ax, img) in enumerate(zip(axes, images)):
        c = cmap
        if c is None and img.ndim == 2:
            c = 'gray'
        ax.imshow(img, cmap=c)
        ax.axis('off')
        if titles and i < len(titles):
            ax.set_title(titles[i])

    plt.tight_layout()
    return fig, axes


def iminfo(path: str) -> Dict:
    """
    获取图像文件信息（不完全加载图像）

    参数
    ----
    path : str
        图像文件路径

    返回
    ----
    info : dict
        包含 shape, channels, dtype, size, format 等信息

    示例
    ----
    >>> info = iminfo('photo.jpg')
    >>> print(f"尺寸: {info['shape']}")
    """
    info = {
        'path': os.path.abspath(path),
        'size': os.path.getsize(path),
    }

    fmt = _detect_format(path)
    info['format'] = fmt.upper()

    # 原生格式快速读取头信息
    if fmt == 'pnm':
        with open(path, 'rb') as f:
            magic = f.readline().strip()
            tokens = []
            while len(tokens) < 3:
                line = f.readline().strip()
                if line.startswith(b'#'):
                    continue
                tokens.extend(line.split())
            w, h, maxval = int(tokens[0]), int(tokens[1]), int(tokens[2])
            info['shape'] = (h, w)
            info['channels'] = 3 if magic in (b'P3', b'P6') else 1
            info['dtype'] = 'uint8' if maxval < 256 else 'uint16'
            info['bits_per_channel'] = 8 if maxval < 256 else 16
            info['bpp'] = int(info['channels']) * int(info['bits_per_channel'])
            info['mode'] = magic.decode('ascii')
            inferred_colorspace = _infer_colorspace_from_mode(info['mode'])
            if inferred_colorspace is not None:
                info['colorspace'] = inferred_colorspace
            return info

    if fmt == 'bmp':
        bmp_info = _fast_bmp_info(path)
        if bmp_info is not None:
            info.update(bmp_info)
            return info

    if fmt in _NATIVE_READ_FORMATS:
        native_result = _native_read_image(path, fmt)
        if native_result is not None:
            native_img, native_meta = native_result
            channels = int(native_meta.get('channels', native_img.shape[2] if native_img.ndim == 3 else 1))
            bits_per_channel = int(native_meta.get('bits_per_channel', 8) or 8)
            info['shape'] = (
                int(native_meta.get('height', native_img.shape[0])),
                int(native_meta.get('width', native_img.shape[1])),
            )
            info['channels'] = channels
            info['dtype'] = 'uint8' if bits_per_channel <= 8 else str(native_img.dtype)
            info['bpp'] = channels * bits_per_channel
            info['mode'] = 'L' if channels == 1 else ('RGBA' if channels == 4 else 'RGB')
            info['bits_per_channel'] = bits_per_channel
            info['colorspace_code'] = int(native_meta.get('colorspace', -1))
            native_colorspace = _native_colorspace_name(native_meta.get('colorspace'))
            if native_colorspace is not None:
                info['colorspace'] = native_colorspace
            info['source_format_code'] = int(native_meta.get('source_format', -1))
            native_format = _native_format_name(native_meta.get('source_format'))
            if native_format is not None:
                info['source_format'] = native_format
            filename = native_meta.get('filename')
            if isinstance(filename, str) and filename:
                info['filename'] = filename
            entries = native_meta.get('entries')
            if isinstance(entries, dict) and entries:
                info['entries'] = dict(entries)
            if native_meta.get('dpi_x') or native_meta.get('dpi_y'):
                info['dpi'] = (float(native_meta.get('dpi_x', 0.0)), float(native_meta.get('dpi_y', 0.0)))
            return info

    # PIL 后端
    try:
        from PIL import Image as PILImage
        with PILImage.open(path) as pil_img:
            info['shape'] = (pil_img.height, pil_img.width)
            mode = pil_img.mode
            channel_map = {'1': 1, 'L': 1, 'P': 1, 'RGB': 3, 'RGBA': 4,
                           'CMYK': 4, 'YCbCr': 3, 'LAB': 3, 'HSV': 3,
                           'I': 1, 'F': 1, 'LA': 2}
            info['channels'] = channel_map.get(mode, len(mode))
            info['format'] = pil_img.format
            info['mode'] = mode
            dtype_name = _PIL_MODE_TO_DTYPE.get(mode, 'uint8')
            info['dtype'] = dtype_name
            bits_per_channel = _bits_per_channel_from_dtype_name(dtype_name)
            if bits_per_channel is not None:
                info['bits_per_channel'] = bits_per_channel
                info['bpp'] = bits_per_channel * int(info['channels'])
            inferred_colorspace = _infer_colorspace_from_mode(mode)
            if inferred_colorspace is not None:
                info['colorspace'] = inferred_colorspace
            dpi = pil_img.info.get('dpi')
            if isinstance(dpi, tuple) and len(dpi) >= 2:
                info['dpi'] = (float(dpi[0]), float(dpi[1]))
        return info
    except ImportError:
        pass

    # 回退：完全读取
    img = imread(path)
    info['shape'] = img.shape[:2]
    info['dtype'] = _dtype_name_from_numpy(img)
    info['channels'] = img.shape[2] if img.ndim == 3 else 1
    bits_per_channel = _bits_per_channel_from_dtype_name(info['dtype'])
    if bits_per_channel is not None:
        info['bits_per_channel'] = bits_per_channel
        info['bpp'] = bits_per_channel * int(info['channels'])
    inferred_colorspace = _infer_colorspace_from_shape(img)
    if inferred_colorspace is not None:
        info['colorspace'] = inferred_colorspace
    return info


def build_image_io_metadata_package(
    path: Union[str, os.PathLike[str]],
    *,
    source_colorspace: Optional[str] = None,
    destination_colorspace: str = 'ycbcr601',
    sample_count: int = 64,
    representative_strategy: str = 'mean',
    sample_id: Optional[str] = None,
) -> ImageDatasetSamplePackage:
    """
    Materialize a frozen-style ingress package from a real image file.

    The package mirrors the metadata reproducibility workflow, but binds it to a
    concrete file path and a representative pixel sampled from the decoded image.
    """
    path_str = os.fspath(path)
    absolute_path = os.path.abspath(path_str)
    info = iminfo(path_str)
    image = imread(path_str, dtype=np.float64)

    source_record, inferred = _resolve_source_colorspace(image, info, source_colorspace)
    representative_values = _representative_pixel_values(image, source_record, representative_strategy)
    source_dtype = str(info.get('dtype') or _dtype_name_from_numpy(image))
    source_pixel = make_pixel_object(
        representative_values,
        source_record.identifier,
        source_dtype=source_dtype,
    )

    pixel_object, trace = convert_pixel_object(source_pixel, destination_colorspace)
    precision = compute_precision_card(
        source_record.identifier,
        destination_colorspace,
        sample_count=sample_count,
    )
    color_space_table = build_color_space_table()
    quartet_audit = audit_image_foundation_quartet(
        pixel_object,
        color_space_table,
        trace,
        precision,
    )
    if not quartet_audit.passed:
        raise ValueError(
            "image I/O metadata package failed the foundation quartet audit: "
            + ", ".join(quartet_audit.failure_codes)
        )

    resolved_sample_id = _canonical_sample_id(sample_id or Path(path_str).stem)
    diagnostics = []
    if inferred:
        diagnostics.append(
            _diagnostic(
                'HALA_IMAGE_INGRESS_COLORSPACE_INFERRED',
                DiagnosticSeverity.INFO,
                'image ingress colorspace was inferred from decoded metadata and channel layout',
                source_colorspace=source_record.identifier,
                requested_colorspace=source_colorspace,
            )
        )

    diagnostics.append(
        _diagnostic(
            'HALA_IMAGE_IO_METADATA_PACKAGE_READY',
            DiagnosticSeverity.INFO,
            'image I/O metadata package is ready for the frozen ingress workflow',
            path=absolute_path,
            format=info.get('format'),
            source_dtype=source_dtype,
            source_colorspace=source_record.identifier,
            destination_colorspace=destination_colorspace,
            representative_strategy=representative_strategy,
            metadata_fields=(
                'colorspace',
                'dtype',
                'format',
                'precision_card',
                'conversion_trajectory_record',
            ),
        )
    )

    entries = info.get('entries')
    if isinstance(entries, dict) and entries:
        stable_entries = _stable_metadata_entries(entries)
        diagnostics.append(
            _diagnostic(
                'HALA_IMAGE_IO_NATIVE_METADATA_CAPTURED',
                DiagnosticSeverity.INFO,
                'native image metadata entries were captured for ingress reproducibility',
                entry_count=len(stable_entries),
                keys=tuple(stable_entries.keys()),
                entries=stable_entries,
            )
        )

    return ImageDatasetSamplePackage(
        package_id=f'hala.image.dataset_sample_pack.{resolved_sample_id}.v1',
        sample_id=resolved_sample_id,
        scenario='image_io_and_metadata_research_reproduction',
        workflow_id='data_ingress_and_annotation_asset_loading',
        pixel_object=pixel_object,
        color_space_table=color_space_table,
        conversion_trajectory_record=trace,
        precision_card=precision,
        workspace_targets=_IMAGE_WORKSPACE_TARGETS,
        diagnostics=tuple(diagnostics),
        asset_path=f'dataset_and_evaluation_sample_pack/{resolved_sample_id}',
    )


def create_test_image(shape: Tuple[int, ...] = (256, 256),
                      pattern: str = 'checkerboard',
                      **kwargs) -> np.ndarray:
    """
    创建测试图像

    参数
    ----
    shape : tuple
        图像形状 (H, W) 或 (H, W, C)
    pattern : str
        图案类型: 'checkerboard', 'gradient', 'circle', 'noise', 'stripes'

    返回
    ----
    image : ndarray
        测试图像 (float64, 0-1)

    示例
    ----
    >>> img = create_test_image((256, 256), 'checkerboard')
    >>> img = create_test_image((256, 256, 3), 'gradient')
    """
    h, w = shape[0], shape[1]
    channels = shape[2] if len(shape) > 2 else 0

    if pattern == 'checkerboard':
        block = kwargs.get('block_size', 32)
        y, x = np.mgrid[:h, :w]
        img = ((y // block + x // block) % 2).astype(np.float64)

    elif pattern == 'gradient':
        x = np.linspace(0, 1, w, dtype=np.float64)
        y = np.linspace(0, 1, h, dtype=np.float64)
        img = np.outer(y, np.ones(w)) * 0.5 + np.outer(np.ones(h), x) * 0.5

    elif pattern == 'circle':
        cy, cx = h / 2, w / 2
        radius = kwargs.get('radius', min(h, w) / 4)
        y, x = np.mgrid[:h, :w]
        dist = np.sqrt((y - cy) ** 2 + (x - cx) ** 2)
        img = (dist <= radius).astype(np.float64)

    elif pattern == 'noise':
        rng = np.random.RandomState(kwargs.get('seed', 42))
        img = rng.rand(h, w)

    elif pattern == 'stripes':
        freq = kwargs.get('frequency', 8)
        direction = kwargs.get('direction', 'horizontal')
        if direction == 'horizontal':
            t = np.linspace(0, freq * 2 * np.pi, h)
            img = (np.sin(t)[:, np.newaxis] * np.ones(w)[np.newaxis, :] + 1) / 2
        else:
            t = np.linspace(0, freq * 2 * np.pi, w)
            img = (np.sin(t)[np.newaxis, :] * np.ones(h)[:, np.newaxis] + 1) / 2

    else:
        img = np.zeros((h, w), dtype=np.float64)

    if channels > 0:
        img = np.stack([img] * channels, axis=-1)

    return img.astype(np.float64)
