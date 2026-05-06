"""Phase 1 shared foundation contracts for the HaLa Python surface."""

from __future__ import annotations

import copy
import ctypes as _ct
import json
from dataclasses import dataclass, fields, is_dataclass
from enum import Enum
from functools import lru_cache
from pathlib import Path
from typing import Any, Dict, Mapping, Optional, Tuple

import numpy as np

from hala._paths import hala_project_root, hala_resource_root
from hala.core.runtime import memory_pool_foundation_packet


PHASE1_RUNTIME_ABI_PACKET = "P1-RUNTIME-ABI-001"
PHASE1_DESCRIPTOR_PACKET = "P1-DESCRIPTORS-001"
PHASE1_CONTAINER_PACKET = "P1-CONTAINERS-001"
PHASE1_MEMORY_CONTRACT_PACKET = "P1-MEMORY-CONTRACTS-001"

PHASE1_RUNTIME_ABI_HEADER_GATED_SYMBOLS = {
    "csrc/include/hala_array.h": (
        "hala_array_copy",
        "hala_array_astype",
    ),
    "csrc/include/hala_ops.h": (
        "hala_mod",
        "hala_maximum",
        "hala_minimum",
        "hala_std",
    ),
    "csrc/include/hala_linalg.h": (
        "hala_pinv",
        "hala_trace",
        "hala_rank",
        "hala_cond",
    ),
    "csrc/include/hala_dtype.h": (
        "hala_dtype_name",
        "hala_dtype_is_float",
        "hala_dtype_is_complex",
        "hala_dtype_is_integer",
        "hala_dtype_promote",
    ),
}

PHASE1_RUNTIME_VIEW_SLICE_GAPS = {
    "as_slice_f64": {
        "requires_base_guard": False,
        "requires_stride_guard": False,
        "requires_contiguity_guard": False,
    },
    "as_mut_slice_f64": {
        "requires_base_guard": False,
        "requires_stride_guard": False,
        "requires_contiguity_guard": False,
    },
}


class StorageOrder(str, Enum):
    SCALAR = "scalar"
    ROW_MAJOR = "row_major"
    COLUMN_MAJOR = "column_major"
    STRIDED = "strided"


class DeviceKind(str, Enum):
    CPU = "cpu"
    CUDA = "cuda"
    DIRECTML = "directml"
    UNKNOWN = "unknown"


class DiagnosticSeverity(str, Enum):
    INFO = "info"
    WARNING = "warning"


@dataclass(frozen=True)
class DiagnosticRecord:
    code: str
    severity: DiagnosticSeverity
    message: str
    context: Mapping[str, Any]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DenseDescriptor:
    name: Optional[str]
    shape: Tuple[int, ...]
    ndim: int
    size: int
    dtype: str
    strides: Tuple[int, ...]
    itemsize: int
    nbytes: int
    storage_order: StorageOrder
    contiguous: bool
    writeable: bool
    device_kind: DeviceKind
    device_id: int
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class SparseDescriptor:
    name: Optional[str]
    shape: Tuple[int, int]
    dtype: str
    nnz: int
    density: float
    format: str
    index_dtype: Optional[str]
    nbytes: int
    device_kind: DeviceKind
    device_id: int
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class ViewDescriptor:
    name: Optional[str]
    base_shape: Tuple[int, ...]
    shape: Tuple[int, ...]
    dtype: str
    strides: Tuple[int, ...]
    byte_offset: int
    shares_memory: bool
    contiguous: bool
    writeable: bool
    storage_order: StorageOrder
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class DeviceBufferHandle:
    name: Optional[str]
    handle_id: str
    storage_kind: str
    device_kind: DeviceKind
    device_id: int
    nbytes: int
    mutable: bool
    owner: str
    lease_id: int = 0
    ref_count: int = 1
    flags: Tuple[str, ...] = tuple()
    memory_class: str = "host"
    route_kind: str = "host_native"
    backend_name: str = "cpu-host"
    cpu_fallback_active: bool = False
    host_accessible: bool = True

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


@dataclass(frozen=True)
class BatchLayout:
    name: Optional[str]
    shape: Tuple[int, ...]
    batch_shape: Tuple[int, ...]
    sample_shape: Tuple[int, ...]
    sample_count: int
    sample_ndim: int
    storage_order: StorageOrder
    contiguous: bool
    diagnostics: Tuple[DiagnosticRecord, ...]

    def to_dict(self) -> Dict[str, Any]:
        return _dataclass_to_dict(self)


_HALA_HANDLE_DEVICE = 0x0400
_HALA_DEV_MEM_HOST = 0
_HALA_DEV_MEM_PINNED = 1
_HALA_DEV_MEM_DEVICE = 2
_HALA_DEV_MEM_MANAGED = 3
_HALA_DEV_MEM_STAGING = 4
_HALA_F32 = 0
_HALA_F64 = 1
_HALA_C64 = 2
_HALA_C128 = 3
_HALA_I32 = 4
_HALA_I64 = 5
_HALA_U8 = 6
_HALA_BOOL = 7
_HALA_DEVICE_CPU = 0
_HALA_DEVICE_CUDA = 1
_HALA_DEVICE_DIRECTX = 2
_HALA_DEVICE_VULKAN = 3
_HALA_DEVICE_OPENCL = 4
_HALA_DEVICE_ROUTE_HOST_NATIVE = 0
_HALA_DEVICE_ROUTE_BACKEND_NATIVE = 1
_HALA_DEVICE_ROUTE_STAGING_FALLBACK = 2
_HALA_FLAG_CONTIGUOUS = 1 << 1
_HALA_FLAG_F_CONTIG = 1 << 2
_HALA_FLAG_WRITEABLE = 1 << 3
_HALA_MAX_NDIM = 32
_NATIVE_DEVICE_BUFFER_READY = False


class _HalaHandle(_ct.Structure):
    _fields_ = [
        ("magic", _ct.c_uint32),
        ("type_tag", _ct.c_uint16),
        ("ownership", _ct.c_uint8),
        ("flags", _ct.c_uint8),
        ("generation", _ct.c_uint32),
        ("reserved", _ct.c_uint32),
        ("ptr", _ct.c_void_p),
        ("ref_count", _ct.POINTER(_ct.c_int32)),
    ]


class _HalaArray(_ct.Structure):
    pass


_HalaArray._fields_ = [
    ("data", _ct.c_void_p),
    ("shape", _ct.c_int64 * _HALA_MAX_NDIM),
    ("strides", _ct.c_int64 * _HALA_MAX_NDIM),
    ("ndim", _ct.c_int32),
    ("size", _ct.c_int64),
    ("dtype", _ct.c_uint32),
    ("refcount", _ct.c_int32),
    ("flags", _ct.c_uint32),
    ("base", _ct.POINTER(_HalaArray)),
]


class _HalaDeviceBufferDesc(_ct.Structure):
    _fields_ = [
        ("buffer_id", _ct.c_uint32),
        ("lease_id", _ct.c_uint32),
        ("ref_count", _ct.c_uint32),
        ("flags", _ct.c_uint32),
        ("device_kind", _ct.c_int32),
        ("device_id", _ct.c_int32),
        ("mem_type", _ct.c_int32),
        ("route_kind", _ct.c_int32),
        ("size", _ct.c_size_t),
        ("host_accessible", _ct.c_int32),
        ("cpu_fallback_active", _ct.c_int32),
        ("backend_name", _ct.c_char_p),
    ]


def _device_kind_to_native(device_kind: DeviceKind | str) -> int:
    kind = DeviceKind(device_kind)
    return {
        DeviceKind.CPU: _HALA_DEVICE_CPU,
        DeviceKind.CUDA: _HALA_DEVICE_CUDA,
        DeviceKind.DIRECTML: _HALA_DEVICE_DIRECTX,
        DeviceKind.UNKNOWN: _HALA_DEVICE_CPU,
    }.get(kind, _HALA_DEVICE_CPU)


def _device_kind_from_native(device_kind: int) -> DeviceKind:
    return {
        _HALA_DEVICE_CPU: DeviceKind.CPU,
        _HALA_DEVICE_CUDA: DeviceKind.CUDA,
        _HALA_DEVICE_DIRECTX: DeviceKind.DIRECTML,
        _HALA_DEVICE_VULKAN: DeviceKind.UNKNOWN,
        _HALA_DEVICE_OPENCL: DeviceKind.UNKNOWN,
    }.get(int(device_kind), DeviceKind.UNKNOWN)


def _device_mem_type_label(mem_type: int) -> str:
    return {
        _HALA_DEV_MEM_HOST: "host",
        _HALA_DEV_MEM_PINNED: "pinned",
        _HALA_DEV_MEM_DEVICE: "device",
        _HALA_DEV_MEM_MANAGED: "managed",
        _HALA_DEV_MEM_STAGING: "staging",
    }.get(int(mem_type), "unknown")


def _device_route_kind_label(route_kind: int) -> str:
    return {
        _HALA_DEVICE_ROUTE_HOST_NATIVE: "host_native",
        _HALA_DEVICE_ROUTE_BACKEND_NATIVE: "backend_native",
        _HALA_DEVICE_ROUTE_STAGING_FALLBACK: "staging_fallback",
    }.get(int(route_kind), "unknown")


def _numpy_to_hala_dtype(dtype: Any) -> int:
    dtype_obj = np.dtype(dtype)
    mapping = {
        np.dtype(np.float32): _HALA_F32,
        np.dtype(np.float64): _HALA_F64,
        np.dtype(np.complex64): _HALA_C64,
        np.dtype(np.complex128): _HALA_C128,
        np.dtype(np.int32): _HALA_I32,
        np.dtype(np.int64): _HALA_I64,
        np.dtype(np.uint8): _HALA_U8,
        np.dtype(np.bool_): _HALA_BOOL,
    }
    if dtype_obj not in mapping:
        raise TypeError(f"unsupported dtype for native array bridge: {dtype_obj}")
    return mapping[dtype_obj]


def _hala_to_numpy_dtype(dtype_code: int) -> np.dtype:
    mapping = {
        _HALA_F32: np.dtype(np.float32),
        _HALA_F64: np.dtype(np.float64),
        _HALA_C64: np.dtype(np.complex64),
        _HALA_C128: np.dtype(np.complex128),
        _HALA_I32: np.dtype(np.int32),
        _HALA_I64: np.dtype(np.int64),
        _HALA_U8: np.dtype(np.uint8),
        _HALA_BOOL: np.dtype(np.bool_),
    }
    if int(dtype_code) not in mapping:
        raise TypeError(f"unsupported native dtype code for dense bridge: {dtype_code}")
    return mapping[int(dtype_code)]


def _native_dense_array_view(array: np.ndarray) -> _HalaArray:
    array_value = np.asarray(array)
    if array_value.ndim > _HALA_MAX_NDIM:
        raise ValueError(f"native array bridge supports at most {_HALA_MAX_NDIM} dimensions")

    metadata = _HalaArray()
    metadata.data = _ct.c_void_p(int(array_value.__array_interface__["data"][0]))
    metadata.ndim = int(array_value.ndim)
    metadata.size = int(array_value.size)
    metadata.dtype = _numpy_to_hala_dtype(array_value.dtype)
    metadata.refcount = 1
    flags = 0
    if array_value.flags.c_contiguous:
        flags |= _HALA_FLAG_CONTIGUOUS
    if array_value.flags.f_contiguous:
        flags |= _HALA_FLAG_F_CONTIG
    if array_value.flags.writeable:
        flags |= _HALA_FLAG_WRITEABLE
    metadata.flags = flags
    metadata.base = None

    for axis, extent in enumerate(array_value.shape):
        metadata.shape[axis] = int(extent)
    for axis, stride in enumerate(array_value.strides):
        metadata.strides[axis] = int(stride)
    return metadata


def _device_buffer_flags(flags: int) -> Tuple[str, ...]:
    mapping = (
        (1 << 0, "pinned"),
        (1 << 1, "mapped"),
        (1 << 2, "staging"),
        (1 << 3, "cpu_fallback"),
        (1 << 4, "host_visible"),
        (1 << 5, "backend_native"),
    )
    return tuple(name for bit, name in mapping if int(flags) & bit)


def _native_device_buffer_lib():
    global _NATIVE_DEVICE_BUFFER_READY
    try:
        from hala.backends._clib import get_lib

        lib = get_lib()
    except Exception:
        lib = None
    if lib is None:
        return None
    if _NATIVE_DEVICE_BUFFER_READY:
        return lib
    if getattr(lib, "hala_device_buffer_new", None) is None:
        return None
    lib.hala_device_buffer_new.argtypes = [_ct.c_size_t, _ct.c_int32, _ct.c_int32]
    lib.hala_device_buffer_new.restype = _HalaHandle
    if getattr(lib, "hala_device_buffer_share_handle", None) is not None:
        lib.hala_device_buffer_share_handle.argtypes = [_ct.POINTER(_HalaHandle)]
        lib.hala_device_buffer_share_handle.restype = _HalaHandle
    if getattr(lib, "hala_device_buffer_borrow_handle", None) is not None:
        lib.hala_device_buffer_borrow_handle.argtypes = [_ct.POINTER(_HalaHandle)]
        lib.hala_device_buffer_borrow_handle.restype = _HalaHandle
    lib.hala_device_buffer_share.argtypes = [_ct.c_void_p]
    lib.hala_device_buffer_share.restype = _HalaHandle
    lib.hala_device_buffer_describe_handle.argtypes = [_ct.POINTER(_HalaHandle), _ct.POINTER(_HalaDeviceBufferDesc)]
    lib.hala_device_buffer_describe_handle.restype = _ct.c_int32
    lib.hala_device_buffer_upload_handle.argtypes = [_ct.POINTER(_HalaHandle), _ct.c_void_p, _ct.c_size_t]
    lib.hala_device_buffer_upload_handle.restype = _ct.c_int32
    lib.hala_device_buffer_download_handle.argtypes = [_ct.POINTER(_HalaHandle), _ct.c_void_p, _ct.c_size_t]
    lib.hala_device_buffer_download_handle.restype = _ct.c_int32
    lib.hala_device_buffer_copy_handle.argtypes = [_ct.POINTER(_HalaHandle), _ct.POINTER(_HalaHandle), _ct.c_size_t]
    lib.hala_device_buffer_copy_handle.restype = _ct.c_int32
    lib.hala_handle_release.argtypes = [_ct.POINTER(_HalaHandle)]
    lib.hala_handle_release.restype = None
    lib.hala_handle_validate.argtypes = [_ct.POINTER(_HalaHandle), _ct.c_uint16]
    lib.hala_handle_validate.restype = _ct.c_int32
    if getattr(lib, "hala_array_to_device_buffer", None) is not None:
        lib.hala_array_to_device_buffer.argtypes = [_ct.POINTER(_HalaArray), _ct.c_int32, _ct.c_int32]
        lib.hala_array_to_device_buffer.restype = _HalaHandle
    if getattr(lib, "hala_array_upload_to_device_buffer", None) is not None:
        lib.hala_array_upload_to_device_buffer.argtypes = [_ct.POINTER(_HalaArray), _ct.POINTER(_HalaHandle)]
        lib.hala_array_upload_to_device_buffer.restype = _ct.c_int32
    if getattr(lib, "hala_array_download_from_device_buffer", None) is not None:
        lib.hala_array_download_from_device_buffer.argtypes = [_ct.POINTER(_HalaArray), _ct.POINTER(_HalaHandle)]
        lib.hala_array_download_from_device_buffer.restype = _ct.c_int32
    if getattr(lib, "hala_array_from_device_buffer", None) is not None:
        lib.hala_array_from_device_buffer.argtypes = [
            _ct.POINTER(_HalaHandle),
            _ct.c_int32,
            _ct.POINTER(_ct.c_int64),
            _ct.c_int32,
        ]
        lib.hala_array_from_device_buffer.restype = _ct.POINTER(_HalaArray)
    if getattr(lib, "hala_array_decref", None) is not None:
        lib.hala_array_decref.argtypes = [_ct.POINTER(_HalaArray)]
        lib.hala_array_decref.restype = None
    _NATIVE_DEVICE_BUFFER_READY = True
    return lib


class NativeDeviceBuffer:
    def __init__(self, handle: _HalaHandle):
        self._handle = handle
        self._closed = False

    @classmethod
    def allocate(
        cls,
        size: int,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> "NativeDeviceBuffer":
        lib = _native_device_buffer_lib()
        if lib is None:
            raise RuntimeError("native device-buffer ABI is unavailable in this workspace")
        handle = lib.hala_device_buffer_new(
            _ct.c_size_t(int(size)),
            _ct.c_int32(_device_kind_to_native(device_kind)),
            _ct.c_int32(int(device_id)),
        )
        if not bool(handle.ptr):
            raise RuntimeError("hala_device_buffer_new returned a null handle")
        return cls(handle)

    @classmethod
    def from_array(
        cls,
        value: Any,
        *,
        device_kind: DeviceKind | str = DeviceKind.CPU,
        device_id: int = 0,
    ) -> "NativeDeviceBuffer":
        lib = _native_device_buffer_lib()
        if lib is None:
            raise RuntimeError("native device-buffer ABI is unavailable in this workspace")

        payload = _coerce_dense_array(value)
        if getattr(lib, "hala_array_to_device_buffer", None) is not None:
            metadata = _native_dense_array_view(payload)
            handle = lib.hala_array_to_device_buffer(
                _ct.byref(metadata),
                _ct.c_int32(_device_kind_to_native(device_kind)),
                _ct.c_int32(int(device_id)),
            )
            if bool(handle.ptr):
                return cls(handle)

        buffer = cls.allocate(
            int(payload.nbytes),
            device_kind=device_kind,
            device_id=device_id,
        )
        buffer.upload(payload)
        return buffer

    def _require_open(self):
        if self._closed or not bool(self._handle.ptr):
            raise RuntimeError("native device buffer handle is closed")
        lib = _native_device_buffer_lib()
        if lib is None:
            raise RuntimeError("native device-buffer ABI is unavailable in this workspace")
        status = int(lib.hala_handle_validate(_ct.byref(self._handle), _ct.c_uint16(_HALA_HANDLE_DEVICE)))
        if status != 0:
            raise RuntimeError(f"native device buffer handle validation failed with status {status}")
        return lib

    def close(self) -> None:
        if self._closed:
            return
        lib = _native_device_buffer_lib()
        if lib is not None:
            lib.hala_handle_release(_ct.byref(self._handle))
        self._closed = True

    def clone(self) -> "NativeDeviceBuffer":
        lib = self._require_open()
        if getattr(lib, "hala_device_buffer_share_handle", None) is not None:
            handle = lib.hala_device_buffer_share_handle(_ct.byref(self._handle))
        else:
            handle = lib.hala_device_buffer_share(_ct.c_void_p(int(self._handle.ptr)))
        if not bool(handle.ptr):
            raise RuntimeError("hala_device_buffer_share returned a null handle")
        return NativeDeviceBuffer(handle)

    def __enter__(self) -> "NativeDeviceBuffer":
        self._require_open()
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close()

    def __del__(self):
        try:
            self.close()
        except Exception:
            pass

    def descriptor(self) -> _HalaDeviceBufferDesc:
        lib = self._require_open()
        desc = _HalaDeviceBufferDesc()
        status = int(lib.hala_device_buffer_describe_handle(_ct.byref(self._handle), _ct.byref(desc)))
        if status != 0:
            raise RuntimeError(f"hala_device_buffer_describe_handle failed with status {status}")
        return desc

    @property
    def nbytes(self) -> int:
        return int(self.descriptor().size)

    def upload(self, value: Any) -> None:
        lib = self._require_open()
        payload = np.ascontiguousarray(value)
        status = int(
            lib.hala_device_buffer_upload_handle(
                _ct.byref(self._handle),
                _ct.c_void_p(int(payload.ctypes.data)),
                _ct.c_size_t(int(payload.nbytes)),
            )
        )
        if status != 0:
            raise RuntimeError(f"hala_device_buffer_upload_handle failed with status {status}")

    def upload_array(self, value: Any) -> None:
        lib = self._require_open()
        bridge = getattr(lib, "hala_array_upload_to_device_buffer", None)
        if bridge is None:
            self.upload(value)
            return

        array = _coerce_dense_array(value)
        metadata = _native_dense_array_view(array)
        status = int(bridge(_ct.byref(metadata), _ct.byref(self._handle)))
        if status != 0:
            raise RuntimeError(f"hala_array_upload_to_device_buffer failed with status {status}")

    def download_into(self, target: Any) -> None:
        lib = self._require_open()
        array = _coerce_dense_array(target)
        if int(array.nbytes) != int(self.nbytes):
            raise ValueError("target array size must exactly match the native device buffer size")

        bridge = getattr(lib, "hala_array_download_from_device_buffer", None)
        if bridge is None:
            restored = self.download(dtype=array.dtype, shape=array.shape)
            np.copyto(array, restored, casting="unsafe")
            return

        metadata = _native_dense_array_view(array)
        status = int(bridge(_ct.byref(metadata), _ct.byref(self._handle)))
        if status != 0:
            raise RuntimeError(f"hala_array_download_from_device_buffer failed with status {status}")

    def download(
        self,
        *,
        dtype: Any = np.uint8,
        shape: Optional[Tuple[int, ...]] = None,
    ) -> np.ndarray:
        lib = self._require_open()
        dtype_obj = np.dtype(dtype)
        total_bytes = int(self.descriptor().size)
        if shape is None:
            shape = (total_bytes // int(dtype_obj.itemsize),)
        output = np.empty(shape, dtype=dtype_obj)
        if int(output.nbytes) > total_bytes:
            raise ValueError("requested shape exceeds native device buffer capacity")
        status = int(
            lib.hala_device_buffer_download_handle(
                _ct.byref(self._handle),
                _ct.c_void_p(int(output.ctypes.data)),
                _ct.c_size_t(int(output.nbytes)),
            )
        )
        if status != 0:
            raise RuntimeError(f"hala_device_buffer_download_handle failed with status {status}")
        return output

    def to_dense_array(
        self,
        *,
        dtype: Any = np.uint8,
        shape: Optional[Tuple[int, ...]] = None,
    ) -> np.ndarray:
        lib = self._require_open()
        if shape is None or getattr(lib, "hala_array_download_from_device_buffer", None) is None:
            return self.download(dtype=dtype, shape=shape)

        output = np.empty(shape, dtype=np.dtype(dtype))
        metadata = _native_dense_array_view(output)
        status = int(lib.hala_array_download_from_device_buffer(_ct.byref(metadata), _ct.byref(self._handle)))
        if status != 0:
            raise RuntimeError(f"hala_array_download_from_device_buffer failed with status {status}")
        return output

    def copy_from(self, other: "NativeDeviceBuffer", *, size: Optional[int] = None) -> None:
        if not isinstance(other, NativeDeviceBuffer):
            raise TypeError("copy_from expects another NativeDeviceBuffer")
        lib = self._require_open()
        other._require_open()
        copy_bytes = int(other.descriptor().size if size is None else size)
        status = int(
            lib.hala_device_buffer_copy_handle(
                _ct.byref(other._handle),
                _ct.byref(self._handle),
                _ct.c_size_t(copy_bytes),
            )
        )
        if status != 0:
            raise RuntimeError(f"hala_device_buffer_copy_handle failed with status {status}")

    def describe(
        self,
        *,
        name: Optional[str] = None,
        owner: str = "native",
    ) -> DeviceBufferHandle:
        desc = self.descriptor()
        device_kind = _device_kind_from_native(desc.device_kind)
        memory_class = _device_mem_type_label(desc.mem_type)
        flags = _device_buffer_flags(desc.flags)
        return DeviceBufferHandle(
            name=name,
            handle_id=f"{device_kind.value}:{desc.device_id}:device-buffer:{desc.buffer_id}",
            storage_kind="device_buffer",
            device_kind=device_kind,
            device_id=int(desc.device_id),
            nbytes=int(desc.size),
            mutable=True,
            owner=owner,
            lease_id=int(desc.lease_id),
            ref_count=int(desc.ref_count),
            flags=flags,
            memory_class=memory_class,
            route_kind=_device_route_kind_label(desc.route_kind),
            backend_name=_native_text(desc.backend_name),
            cpu_fallback_active=bool(desc.cpu_fallback_active),
            host_accessible=bool(desc.host_accessible),
        )


def _plain_value(value: Any) -> Any:
    if isinstance(value, Enum):
        return value.value
    if hasattr(value, "to_dict"):
        return value.to_dict()
    if is_dataclass(value):
        return {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}
    if isinstance(value, tuple):
        return [_plain_value(item) for item in value]
    if isinstance(value, list):
        return [_plain_value(item) for item in value]
    if isinstance(value, dict):
        return {key: _plain_value(item) for key, item in value.items()}
    return value


def _dataclass_to_dict(value: Any) -> Dict[str, Any]:
    return {field.name: _plain_value(getattr(value, field.name)) for field in fields(value)}


@lru_cache(maxsize=1)
def _frozen_stats_acceptance_report() -> Dict[str, Any]:
    stats_acceptance_asset = hala_resource_root(
        __file__,
        "hala-stats",
        "acceptance_reports",
        "stats_foundation_freeze_regression.json",
    )
    with stats_acceptance_asset.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _coerce_dense_array(value: Any) -> np.ndarray:
    if getattr(value, "_is_sparse", False):
        raise TypeError("sparse inputs must use describe_sparse()")

    if isinstance(value, np.ndarray):
        return value

    data = getattr(value, "data", None)
    if isinstance(data, np.ndarray):
        return data

    array = np.asarray(value)
    if array.dtype == object and not isinstance(value, (list, tuple)):
        raise TypeError("unable to normalize the input as a dense array")
    return array


def _storage_order(array: np.ndarray) -> StorageOrder:
    if array.ndim == 0:
        return StorageOrder.SCALAR
    if array.flags.c_contiguous:
        return StorageOrder.ROW_MAJOR
    if array.flags.f_contiguous:
        return StorageOrder.COLUMN_MAJOR
    return StorageOrder.STRIDED


def _describe_contiguous_warning(name: Optional[str], shape: Tuple[int, ...]) -> DiagnosticRecord:
    label = name or "array"
    return DiagnosticRecord(
        code="HALA_CONTAINER_STRIDED_VIEW",
        severity=DiagnosticSeverity.INFO,
        message=f"{label} uses a non-contiguous strided layout",
        context={"shape": list(shape)},
    )


def describe_dense(
    value: Any,
    *,
    name: Optional[str] = None,
    device_kind: DeviceKind | str = DeviceKind.CPU,
    device_id: int = 0,
) -> DenseDescriptor:
    array = _coerce_dense_array(value)
    order = _storage_order(array)
    diagnostics = []

    if array.size == 0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_CONTAINER_EMPTY",
                severity=DiagnosticSeverity.INFO,
                message=f"{name or 'array'} is empty",
                context={"shape": list(array.shape)},
            )
        )
    if order == StorageOrder.STRIDED:
        diagnostics.append(_describe_contiguous_warning(name, tuple(int(dim) for dim in array.shape)))

    return DenseDescriptor(
        name=name,
        shape=tuple(int(dim) for dim in array.shape),
        ndim=int(array.ndim),
        size=int(array.size),
        dtype=str(array.dtype),
        strides=tuple(int(stride) for stride in array.strides),
        itemsize=int(array.itemsize),
        nbytes=int(array.nbytes),
        storage_order=order,
        contiguous=bool(array.flags.c_contiguous or array.flags.f_contiguous),
        writeable=bool(array.flags.writeable),
        device_kind=DeviceKind(device_kind),
        device_id=int(device_id),
        diagnostics=tuple(diagnostics),
    )


def _infer_sparse_format(value: Any) -> str:
    name = type(value).__name__.lower()
    for prefix in ("csr", "csc", "coo", "dia", "dok", "lil"):
        if name.startswith(prefix):
            return prefix
    return name.replace("matrix", "")


def _infer_index_dtype(value: Any) -> Optional[str]:
    for attr in ("indices", "indptr", "row", "col", "offsets"):
        candidate = getattr(value, attr, None)
        if isinstance(candidate, np.ndarray):
            return str(candidate.dtype)
    return None


def _estimate_sparse_nbytes(value: Any) -> int:
    total = 0
    for attr in ("data", "indices", "indptr", "row", "col", "offsets"):
        candidate = getattr(value, attr, None)
        if isinstance(candidate, np.ndarray):
            total += int(candidate.nbytes)
        elif isinstance(candidate, list):
            for item in candidate:
                total += int(np.asarray(item).nbytes)
    return total


def _sparse_storage_mutable(value: Any) -> bool:
    checks = []
    for attr in ("data", "indices", "indptr", "row", "col", "offsets"):
        candidate = getattr(value, attr, None)
        if isinstance(candidate, np.ndarray):
            checks.append(bool(candidate.flags.writeable))
        elif isinstance(candidate, list):
            for item in candidate:
                if isinstance(item, np.ndarray):
                    checks.append(bool(item.flags.writeable))
    return all(checks) if checks else True


def describe_sparse(
    value: Any,
    *,
    name: Optional[str] = None,
    device_kind: DeviceKind | str = DeviceKind.CPU,
    device_id: int = 0,
) -> SparseDescriptor:
    if not getattr(value, "_is_sparse", False):
        raise TypeError("describe_sparse() expects a HaLa sparse matrix object")

    rows, cols = value.shape
    nnz = int(value.nnz)
    total_slots = rows * cols
    density = 0.0 if total_slots == 0 else float(nnz / total_slots)
    diagnostics = []

    if nnz == 0:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_SPARSE_EMPTY",
                severity=DiagnosticSeverity.INFO,
                message=f"{name or 'sparse'} contains no stored non-zero values",
                context={"shape": [rows, cols]},
            )
        )
    if density >= 0.5:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_SPARSE_DENSE_LIKE",
                severity=DiagnosticSeverity.WARNING,
                message=f"{name or 'sparse'} is dense-like and may deserve densification",
                context={"density": density},
            )
        )

    data_array = getattr(value, "data", None)
    dtype = str(np.asarray(data_array).dtype) if data_array is not None else "unknown"

    return SparseDescriptor(
        name=name,
        shape=(int(rows), int(cols)),
        dtype=dtype,
        nnz=nnz,
        density=density,
        format=_infer_sparse_format(value),
        index_dtype=_infer_index_dtype(value),
        nbytes=_estimate_sparse_nbytes(value),
        device_kind=DeviceKind(device_kind),
        device_id=int(device_id),
        diagnostics=tuple(diagnostics),
    )


def describe_view(base: Any, view: Any, *, name: Optional[str] = None) -> ViewDescriptor:
    base_array = _coerce_dense_array(base)
    view_array = _coerce_dense_array(view)
    shares_memory = bool(np.shares_memory(base_array, view_array))
    byte_offset = 0
    if shares_memory:
        base_ptr = int(base_array.__array_interface__["data"][0])
        view_ptr = int(view_array.__array_interface__["data"][0])
        byte_offset = view_ptr - base_ptr

    diagnostics = []
    if not shares_memory:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_VIEW_COPY",
                severity=DiagnosticSeverity.WARNING,
                message=f"{name or 'view'} does not share memory with its base object",
                context={},
            )
        )
    if _storage_order(view_array) == StorageOrder.STRIDED:
        diagnostics.append(_describe_contiguous_warning(name, tuple(int(dim) for dim in view_array.shape)))

    return ViewDescriptor(
        name=name,
        base_shape=tuple(int(dim) for dim in base_array.shape),
        shape=tuple(int(dim) for dim in view_array.shape),
        dtype=str(view_array.dtype),
        strides=tuple(int(stride) for stride in view_array.strides),
        byte_offset=int(byte_offset),
        shares_memory=shares_memory,
        contiguous=bool(view_array.flags.c_contiguous or view_array.flags.f_contiguous),
        writeable=bool(view_array.flags.writeable),
        storage_order=_storage_order(view_array),
        diagnostics=tuple(diagnostics),
    )


def describe_device_buffer(
    value: Any,
    *,
    name: Optional[str] = None,
    device_kind: DeviceKind | str = DeviceKind.CPU,
    device_id: int = 0,
    owner: str = "python",
) -> DeviceBufferHandle:
    if isinstance(value, NativeDeviceBuffer):
        return value.describe(name=name, owner=owner)

    if getattr(value, "_is_sparse", False):
        descriptor = describe_sparse(value, name=name, device_kind=device_kind, device_id=device_id)
        handle_id = f"{DeviceKind(device_kind).value}:{device_id}:sparse:{id(value)}"
        mutable = _sparse_storage_mutable(value)
        storage_kind = "sparse"
        nbytes = descriptor.nbytes
    else:
        array = _coerce_dense_array(value)
        descriptor = describe_dense(array, name=name, device_kind=device_kind, device_id=device_id)
        pointer = int(array.__array_interface__["data"][0])
        handle_id = f"{DeviceKind(device_kind).value}:{device_id}:dense:{pointer}"
        mutable = bool(array.flags.writeable)
        storage_kind = "dense"
        nbytes = descriptor.nbytes

    return DeviceBufferHandle(
        name=name,
        handle_id=handle_id,
        storage_kind=storage_kind,
        device_kind=DeviceKind(device_kind),
        device_id=int(device_id),
        nbytes=int(nbytes),
        mutable=mutable,
        owner=owner,
    )


def describe_batch_layout(value: Any, *, batch_dims: int = 1, name: Optional[str] = None) -> BatchLayout:
    array = _coerce_dense_array(value)
    if batch_dims < 0 or batch_dims > array.ndim:
        raise ValueError(f"batch_dims must be between 0 and {array.ndim}")

    batch_shape = tuple(int(dim) for dim in array.shape[:batch_dims])
    sample_shape = tuple(int(dim) for dim in array.shape[batch_dims:])
    sample_count = int(np.prod(batch_shape, dtype=np.int64)) if batch_shape else 1
    diagnostics = []

    if not batch_shape:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_BATCH_SCALAR",
                severity=DiagnosticSeverity.INFO,
                message=f"{name or 'batch'} has no explicit batch axis",
                context={},
            )
        )
    if _storage_order(array) == StorageOrder.STRIDED:
        diagnostics.append(_describe_contiguous_warning(name, tuple(int(dim) for dim in array.shape)))

    return BatchLayout(
        name=name,
        shape=tuple(int(dim) for dim in array.shape),
        batch_shape=batch_shape,
        sample_shape=sample_shape,
        sample_count=sample_count,
        sample_ndim=len(sample_shape),
        storage_order=_storage_order(array),
        contiguous=bool(array.flags.c_contiguous or array.flags.f_contiguous),
        diagnostics=tuple(diagnostics),
    )


def create_native_device_buffer(
    size: int,
    *,
    device_kind: DeviceKind | str = DeviceKind.CPU,
    device_id: int = 0,
) -> NativeDeviceBuffer:
    return NativeDeviceBuffer.allocate(size, device_kind=device_kind, device_id=device_id)


def create_native_device_buffer_from_array(
    value: Any,
    *,
    device_kind: DeviceKind | str = DeviceKind.CPU,
    device_id: int = 0,
) -> NativeDeviceBuffer:
    array = _coerce_dense_array(value)
    lib = _native_device_buffer_lib()
    if lib is None:
        raise RuntimeError("native device-buffer ABI is unavailable in this workspace")

    bridge = getattr(lib, "hala_array_to_device_buffer", None)
    if bridge is None:
        payload = np.ascontiguousarray(array)
        buffer = NativeDeviceBuffer.allocate(
            int(payload.nbytes),
            device_kind=device_kind,
            device_id=device_id,
        )
        buffer.upload(payload)
        return buffer

    metadata = _native_dense_array_view(array)
    handle = bridge(
        _ct.byref(metadata),
        _ct.c_int32(_device_kind_to_native(device_kind)),
        _ct.c_int32(int(device_id)),
    )
    if not bool(handle.ptr):
        raise RuntimeError("hala_array_to_device_buffer returned a null handle")
    return NativeDeviceBuffer(handle)


def create_dense_array_from_device_buffer(
    buffer: NativeDeviceBuffer,
    *,
    shape: Tuple[int, ...],
    dtype: Any = np.float64,
) -> np.ndarray:
    if not isinstance(buffer, NativeDeviceBuffer):
        raise TypeError("create_dense_array_from_device_buffer expects a NativeDeviceBuffer")
    shape_tuple = tuple(int(dim) for dim in shape)
    dtype_obj = np.dtype(dtype)
    expected_bytes = int(np.empty(shape_tuple, dtype=dtype_obj).nbytes)
    actual_bytes = int(buffer.nbytes)
    if expected_bytes != actual_bytes:
        raise ValueError(
            "create_dense_array_from_device_buffer requires shape and dtype to exactly match the buffer capacity"
        )
    lib = buffer._require_open()
    bridge = getattr(lib, "hala_array_from_device_buffer", None)

    if bridge is not None:
        try:
            hala_dtype = _numpy_to_hala_dtype(dtype_obj)
        except TypeError:
            hala_dtype = None

        if hala_dtype is not None:
            shape_values = list(shape_tuple) or [0]
            native_shape = (_ct.c_int64 * len(shape_values))(*shape_values)
            array_handle = bridge(
                _ct.byref(buffer._handle),
                _ct.c_int32(len(shape_tuple)),
                native_shape,
                _ct.c_int32(hala_dtype),
            )
            if not bool(array_handle):
                raise RuntimeError("hala_array_from_device_buffer returned a null array handle")

            try:
                raw = array_handle.contents
                itemsize = int(dtype_obj.itemsize)
                if raw.size < 0:
                    raise RuntimeError("native array bridge returned a negative size")
                if raw.size == 0:
                    return np.empty(shape_tuple, dtype=dtype_obj)
                if not bool(raw.data):
                    raise RuntimeError("native array bridge returned a null data pointer")

                payload = _ct.string_at(raw.data, int(raw.size) * itemsize)
                restored = np.frombuffer(payload, dtype=dtype_obj, count=int(raw.size))
                return restored.reshape(shape_tuple).copy()
            finally:
                lib.hala_array_decref(array_handle)

    return buffer.to_dense_array(shape=shape_tuple, dtype=dtype_obj)


def native_device_buffer_from_dense(
    value: Any,
    *,
    device_kind: DeviceKind | str = DeviceKind.CPU,
    device_id: int = 0,
) -> NativeDeviceBuffer:
    return create_native_device_buffer_from_array(
        value,
        device_kind=device_kind,
        device_id=device_id,
    )


def dense_array_from_native_device_buffer(
    buffer: NativeDeviceBuffer,
    *,
    dtype: Any = np.float64,
    shape: Optional[Tuple[int, ...]] = None,
) -> np.ndarray:
    if not isinstance(buffer, NativeDeviceBuffer):
        raise TypeError("dense_array_from_native_device_buffer expects a NativeDeviceBuffer")
    if shape is None:
        raise ValueError("dense_array_from_native_device_buffer requires an explicit shape")
    return create_dense_array_from_device_buffer(buffer, shape=shape, dtype=dtype)


def native_device_buffer_to_array(
    buffer: NativeDeviceBuffer,
    *,
    dtype: Any = np.float64,
    shape: Optional[Tuple[int, ...]] = None,
) -> np.ndarray:
    if not isinstance(buffer, NativeDeviceBuffer):
        raise TypeError("native_device_buffer_to_array expects a NativeDeviceBuffer")
    if shape is None:
        raise ValueError("native_device_buffer_to_array requires an explicit shape")
    return create_dense_array_from_device_buffer(buffer, shape=shape, dtype=dtype)


@lru_cache(maxsize=1)
def _cached_foundation_manifest() -> Dict[str, Any]:
    from hala.core.data_directory_database import (
        build_data_directory_database_manifest,
    )
    from hala.core.master_application_integration import (
        build_master_application_integration_entry,
    )
    from hala.core.project_engineering_space import (
        build_project_engineering_space_manifest,
    )
    from hala.core.publish_offline_delivery import (
        build_publish_offline_delivery_entry,
    )

    from hala._bindings import available_backends
    from hala.bioinformatics import bio_sequence_foundation_manifest
    from hala.circuit import hala_circuit_foundation_packet, hala_circuit_workspace_entry
    from hala.control import (
        classic_control_foundation_packet,
        classic_control_foundation_workspace_entry,
    )
    from hala.fft import fft_foundation_manifest
    from hala.geometry import (
        crs_asset_manifest,
        crs_foundation_packet_record,
        crs_freeze_readiness_report,
        crs_workspace_entry_record,
        geometry_foundation_manifest,
    )
    from hala.fem import hala_fem_foundation_manifest
    from hala.finance import hala_finance_market_data_foundation_packet
    from hala.graph import hala_graph_foundation_packet
    from hala.image import image_foundation_manifest
    from hala.ml import hala_ml_autodiff_foundation_packet, hala_ml_autodiff_workspace_entry
    from hala.notebook import (
        hala_notebook_asset_manifest,
        hala_notebook_foundation_freeze_readiness_report,
        hala_notebook_foundation_packet,
        hala_notebook_workspace_bundle_names,
        hala_notebook_workspace_entry,
    )
    from hala.linalg import dense_linalg_foundation_packet
    from hala.numeric.error_propagation import error_propagation_foundation_packet
    from hala.numeric.diff_foundation import diff_foundation_packet
    from hala.numeric.float_model import float_model_foundation_packet
    from hala.numeric.interval_foundation import interval_foundation_packet
    from hala.numeric.matfunc_foundation import matfunc_foundation_packet
    from hala.numeric.multiprecision_foundation import multiprecision_foundation_packet
    from hala.numeric.random_foundation import random_foundation_packet
    from hala.numeric.series_foundation import series_foundation_packet
    from hala.numeric.rootfind_foundation import rootfind_foundation_packet
    from hala.numeric.quadrature_foundation import quadrature_foundation_packet
    from hala.numeric.units_foundation import units_foundation_packet
    from hala.numeric.packet import numeric_dense_core_packet
    from hala.ode import (
        hala_ode_builtin_acceptance_report,
        hala_ode_workspace_entry,
    )
    from hala.optim import hala_lp_foundation_bundle
    from hala.parallel import (
        hala_parallel_scheduler_asset_manifest,
        hala_parallel_scheduler_formal_objects,
        hala_parallel_scheduler_foundation_manifest,
        hala_parallel_scheduler_foundation_packet,
        hala_parallel_scheduler_runtime_archives,
        hala_parallel_scheduler_workflow_bundle,
        hala_parallel_scheduler_workflow_bundle_names,
    )
    from hala.physics import finite_volume_foundation_packet
    from hala.quantum import hala_quantum_foundation_packet, hala_quantum_workspace_entry
    from hala.robotics import (
        hala_robotics_kinematics_foundation_packet,
        hala_robotics_kinematics_foundation_workspace_entry,
    )
    from hala.signal import signal_workspace_entry
    from hala.simulate import hala_blockdiagram_foundation_workspace_entry, hala_blockdiagram_foundation_packet
    from hala.stats import hala_stats_foundation_packet
    from hala.symbolic import (
        HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET,
        HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET,
        HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET,
        HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET,
        HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET,
        HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET,
        HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET,
        HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET,
        hala_symbolic_foundation_packet,
    )
    from hala.text import hala_text_foundation_workspace_entry
    from hala.visualization import (
        hala_visualization_2d_asset,
        hala_visualization_2d_foundation_packet,
    )

    project_root = hala_project_root(__file__)
    smoke_dir = project_root / "build_numeric_smoke"
    smoke_tests = sorted(path.name for path in smoke_dir.glob("test_*") if path.is_file())

    diagnostics = []
    native_backends = available_backends()
    circuit_workspace = hala_circuit_workspace_entry()
    control_packet = classic_control_foundation_packet()
    control_workspace = classic_control_foundation_workspace_entry()
    fem_foundation = hala_fem_foundation_manifest()
    crs_packet = crs_foundation_packet_record()
    crs_workspace = crs_workspace_entry_record()
    crs_readiness = crs_freeze_readiness_report()
    geometry_foundation = geometry_foundation_manifest()
    image_foundation = image_foundation_manifest()
    ml_autodiff_packet = hala_ml_autodiff_foundation_packet()
    ml_autodiff_workspace = hala_ml_autodiff_workspace_entry()
    optim_lp_bundle = hala_lp_foundation_bundle()
    notebook_asset_manifest = hala_notebook_asset_manifest()
    notebook_freeze_readiness = hala_notebook_foundation_freeze_readiness_report()
    notebook_packet = hala_notebook_foundation_packet()
    notebook_workspace = hala_notebook_workspace_entry()
    numeric_core_packet = numeric_dense_core_packet()
    notebook_asset_paths = [
        f"rsrc/hala-notebook/{relative_path}"
        for relative_path in notebook_asset_manifest.values()
    ]
    ode_workspace = hala_ode_workspace_entry()
    ode_acceptance_report = hala_ode_builtin_acceptance_report()
    quantum_workspace = hala_quantum_workspace_entry()
    robotics_workspace = hala_robotics_kinematics_foundation_workspace_entry()
    signal_workspace = signal_workspace_entry()
    simulate_workspace = hala_blockdiagram_foundation_workspace_entry()
    text_workspace = hala_text_foundation_workspace_entry()
    visualization_packet = hala_visualization_2d_foundation_packet()
    visualization_workspace_templates = hala_visualization_2d_asset(
        "visualization_2d_workspace_templates"
    )
    parallel_packet = hala_parallel_scheduler_foundation_packet()
    parallel_freeze_manifest = hala_parallel_scheduler_foundation_manifest()
    parallel_workflow_bundles = {
        workflow_name: hala_parallel_scheduler_workflow_bundle(workflow_name)
        for workflow_name in hala_parallel_scheduler_workflow_bundle_names()
    }
    parallel_runtime_archives = hala_parallel_scheduler_runtime_archives()

    if not any(native_backends.values()):
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_NATIVE_BACKENDS_UNAVAILABLE",
                severity=DiagnosticSeverity.WARNING,
                message="no native backend is currently importable from the Python surface",
                context={},
            )
        )
    if not smoke_tests:
        diagnostics.append(
            DiagnosticRecord(
                code="HALA_NUMERIC_SMOKE_MISSING",
                severity=DiagnosticSeverity.WARNING,
                message="no prebuilt numeric smoke binaries were found",
                context={"expected_dir": str(smoke_dir)},
            )
        )

    manifest = {
        "phase": "phase1",
        "runtime_abi_contracts": {
            "packet": PHASE1_RUNTIME_ABI_PACKET,
            "python_surface": "hala.core.backend",
            "python_contract_surface": "hala.core.runtime",
            "snapshot_contract": {
                "coverage_boundary": "partial_header_subset",
                "exact_match_claim_allowed": False,
                "header_symbol_gaps": {},
                "header_symbol_gates": {
                    header: list(symbols)
                    for header, symbols in PHASE1_RUNTIME_ABI_HEADER_GATED_SYMBOLS.items()
                },
                "view_slice_safety_gaps": _plain_value(PHASE1_RUNTIME_VIEW_SLICE_GAPS),
            },
            "rust_surface": [
                "hala_runtime",
                "hala-common",
            ],
            "c_surface": [
                "csrc/include/hala.h",
                "csrc/include/hala_platform.h",
                "csrc/include/hala_runtime.h",
                "csrc/include/hala_abi.h",
                "csrc/include/hala_memory.h",
                "csrc/include/hala_mempool.h",
                "csrc/include/hala_array.h",
                "csrc/include/hala_ops.h",
                "csrc/include/hala_linalg.h",
            ],
            "assets": {
                "error_code_family": True,
                "allocator_contracts": True,
                "execution_contracts": True,
                "config_contracts": True,
                "feature_contracts": True,
                "identity_contracts": True,
                "lifecycle_contracts": True,
                "version_contracts": True,
                "warning_contracts": True,
                "crash_evidence_contracts": True,
                "diagnostic_snapshot_contracts": True,
                "c_array_abi": True,
                "rust_ffi_fallback_snapshot": True,
            },
            "source_docs": {
                "phase1_runtime_abi_contracts": "docs/phase1/runtime_abi_contracts.md",
                "python_runtime_gateway": "src/hala/core/backend.py",
                "python_runtime_contracts": "src/hala/core/runtime.py",
                "asset_contracts": {
                    "error_code_family": "rsrc/hala_runtime/src/error.rs",
                    "allocator_contracts": "rsrc/hala_runtime/src/alloc.rs",
                    "execution_contracts": "rsrc/hala_runtime/src/exec.rs",
                    "config_contracts": "rsrc/hala_runtime/src/config.rs",
                    "feature_contracts": "rsrc/hala_runtime/src/feature.rs",
                    "identity_contracts": "rsrc/hala_runtime/src/identity.rs",
                    "lifecycle_contracts": "rsrc/hala_runtime/src/lifecycle.rs",
                    "version_contracts": "rsrc/hala_runtime/src/version.rs",
                    "warning_contracts": "rsrc/hala_runtime/src/diagnostics.rs",
                    "crash_evidence_contracts": "rsrc/hala_runtime/src/diagnostics.rs",
                    "diagnostic_snapshot_contracts": "rsrc/hala_runtime/src/diagnostics.rs",
                    "c_array_abi": "csrc/include/hala_array.h",
                    "rust_ffi_fallback_snapshot": "rsrc/hala-common/src/ffi.rs",
                },
                "review_gate": {
                    "runtime_boundary_assets": {
                        "error_code_family": {
                            "doc_symbols": [
                                "`hala_runtime::ErrorCode`",
                                "`hala_runtime::RuntimeError`",
                            ],
                            "source_symbols": [
                                "pub enum ErrorCode",
                                "pub struct RuntimeError",
                            ],
                        },
                        "allocator_contracts": {
                            "doc_symbols": [
                                "`hala_runtime::AllocRequest`",
                                "`Allocation`",
                                "`Allocator`",
                            ],
                            "source_symbols": [
                                "pub struct AllocRequest",
                                "pub struct Allocation",
                                "pub trait Allocator",
                            ],
                        },
                        "execution_contracts": {
                            "doc_symbols": [
                                "`hala_runtime::CancellationToken`",
                                "`TaskOutcome`",
                            ],
                            "source_symbols": [
                                "pub struct CancellationToken",
                                "pub enum TaskOutcome",
                            ],
                        },
                        "config_contracts": {
                            "doc_symbols": [
                                "`hala_runtime::LayeredConfig`",
                                "`ConfigLayer`",
                                "`ConfigLayerKind`",
                            ],
                            "source_symbols": [
                                "pub struct LayeredConfig",
                                "pub struct ConfigLayer",
                                "pub enum ConfigLayerKind",
                            ],
                        },
                        "feature_contracts": {
                            "doc_symbols": [
                                "`hala_runtime::FeatureRegistry`",
                                "`FeatureGate`",
                                "`FeatureDecision`",
                            ],
                            "source_symbols": [
                                "pub struct FeatureRegistry",
                                "pub struct FeatureGate",
                                "pub struct FeatureDecision",
                            ],
                        },
                        "identity_contracts": {
                            "doc_symbols": [
                                "`hala_runtime::ObjectId`",
                                "`StableRef`",
                            ],
                            "source_symbols": [
                                "pub struct ObjectId",
                                "pub struct StableRef",
                            ],
                        },
                        "lifecycle_contracts": {
                            "doc_symbols": [
                                "`hala_runtime::LifecycleMachine`",
                                "`LifecycleState`",
                            ],
                            "source_symbols": [
                                "pub struct LifecycleMachine",
                                "pub enum LifecycleState",
                            ],
                        },
                        "version_contracts": {
                            "doc_symbols": [
                                "`hala_runtime::SemanticVersion`",
                                "`CompatibilityWindow`",
                            ],
                            "source_symbols": [
                                "pub struct SemanticVersion",
                                "pub struct CompatibilityWindow",
                                "pub struct MigrationTag",
                            ],
                        },
                        "warning_contracts": {
                            "doc_symbols": [
                                "`hala_runtime::WarningSetSnapshot`",
                                "`WarningEntry`",
                                "`WarningLevel`",
                            ],
                            "source_symbols": [
                                "pub struct WarningSetSnapshot",
                                "pub struct WarningEntry",
                                "pub enum WarningLevel",
                            ],
                        },
                        "crash_evidence_contracts": {
                            "doc_symbols": [
                                "`hala_runtime::CrashEvidence`",
                            ],
                            "source_symbols": [
                                "pub struct CrashEvidence",
                            ],
                        },
                        "diagnostic_snapshot_contracts": {
                            "doc_symbols": [
                                "`hala_runtime::DiagnosticSnapshot`",
                            ],
                            "source_symbols": [
                                "pub struct DiagnosticSnapshot",
                            ],
                        },
                    }
                },
                "rust_surface": {
                    "hala_runtime": [
                        "rsrc/hala_runtime/src/lib.rs",
                        "rsrc/hala_runtime/src/error.rs",
                        "rsrc/hala_runtime/src/alloc.rs",
                        "rsrc/hala_runtime/src/exec.rs",
                        "rsrc/hala_runtime/src/config.rs",
                        "rsrc/hala_runtime/src/feature.rs",
                        "rsrc/hala_runtime/src/identity.rs",
                        "rsrc/hala_runtime/src/lifecycle.rs",
                        "rsrc/hala_runtime/src/diagnostics.rs",
                        "rsrc/hala_runtime/src/version.rs",
                    ],
                    "hala-common": [
                        "rsrc/hala-common/src/lib.rs",
                        "rsrc/hala-common/src/ffi.rs",
                        "rsrc/hala-common/src/array.rs",
                        "rsrc/hala-common/src/abi.rs",
                        "rsrc/hala-common/src/memory.rs",
                    ],
                },
                "native_surface": [
                    "csrc/include/hala.h",
                    "csrc/include/hala_runtime.h",
                    "csrc/include/hala_abi.h",
                    "csrc/include/hala_memory.h",
                    "csrc/include/hala_mempool.h",
                    "csrc/tests/test_runtime.c",
                    "csrc/tests/test_abi.c",
                    "csrc/tests/test_mempool.c",
                    "CMakeLists.txt",
                ],
                "cross_packet_docs": {
                    "container_descriptor_bridge": {
                        "packet": PHASE1_CONTAINER_PACKET,
                        "doc_anchor": PHASE1_CONTAINER_PACKET,
                        "included_in_runtime_packet": False,
                        "coverage_note": (
                            "hala_containers remains in the container and descriptor packets; "
                            "runtime ABI review only references those docs and sources for "
                            "shape/layout/view boundary alignment and does not expand the "
                            "runtime packet boundary."
                        ),
                        "docs": {
                            "phase1_container_contracts": "docs/phase1/container_contracts.md",
                            "phase1_descriptor_contracts": "docs/phase1/descriptor_contracts.md",
                        },
                        "rust_surface": {
                            "hala_containers": [
                                "rsrc/hala_containers/src/lib.rs",
                                "rsrc/hala_containers/src/shape.rs",
                                "rsrc/hala_containers/src/layout.rs",
                                "rsrc/hala_containers/src/view.rs",
                            ],
                        },
                    }
                },
            },
        },
        "memory_contracts": {
            "packet": PHASE1_MEMORY_CONTRACT_PACKET,
            "doc_anchor": PHASE1_MEMORY_CONTRACT_PACKET,
            "stage": "foundation_freeze",
            "version_tag": "hala.core.memory.topic03.v1",
            "python_surface": "hala.core.memory",
            "assets": {
                "allocator_stats": True,
                "pool_snapshot": True,
                "arena_snapshot": True,
                "page_pool": True,
                "object_pool": True,
                "device_lease": True,
                "leak_tracker": True,
                "fragmentation_stats": True,
                "global_snapshot": True,
            },
            "public_objects": [
                "hala.core.AllocatorStats",
                "hala.core.PoolSnapshot",
                "hala.core.ArenaSnapshot",
                "hala.core.PagePoolConfig",
                "hala.core.ObjectPoolConfig",
                "hala.core.DeviceLease",
                "hala.core.LeakEntry",
                "hala.core.FragmentationStats",
            ],
            "source_docs": {
                "phase1_memory_contracts": "docs/phase1/memory_contracts.md",
                "python_surface": [
                    "src/hala/core/memory.py",
                    "src/hala/core/__init__.py",
                ],
                "ctypes_surface": [
                    "src/hala/backends/_native_types.py",
                    "src/hala/backends/_clib.py",
                ],
                "rust_surface": [
                    "rsrc/hala-common/src/lib.rs",
                    "rsrc/hala-common/src/ffi.rs",
                    "rsrc/hala-common/src/memory.rs",
                ],
                "native_surface": [
                    "csrc/include/hala_memory.h",
                    "csrc/core/hala_memory.c",
                    "csrc/include/hala_mempool.h",
                    "csrc/core/hala_mempool.c",
                    "csrc/tests/test_mempool.c",
                    "csrc/tests/test_hala_header_surface.c",
                ],
                "validation_surface": [
                    "tests/test_runtime_memory_contracts.py",
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                ],
            },
        },
        "descriptor_contracts": {
            "packet": PHASE1_DESCRIPTOR_PACKET,
            "python_surface": "hala.core.foundation",
            "rust_surface": [
                "hala_containers::Shape",
                "hala_containers::StridedLayout",
                "hala_containers::ArrayView",
                "hala_containers::ArrayViewMut",
            ],
            "assets": {
                "shape_contract": True,
                "layout_contract": True,
                "view_contract": True,
                "dense_descriptor": True,
                "sparse_descriptor": True,
                "view_descriptor": True,
                "device_buffer_handle": True,
                "batch_layout": True,
            },
            "public_objects": [
                "hala.core.DenseDescriptor",
                "hala.core.SparseDescriptor",
                "hala.core.ViewDescriptor",
                "hala.core.DeviceBufferHandle",
                "hala.core.NativeDeviceBuffer",
                "hala.core.create_native_device_buffer",
                "hala.core.create_native_device_buffer_from_array",
                "hala.core.create_dense_array_from_device_buffer",
                "hala.core.native_device_buffer_to_array",
                "hala.core.BatchLayout",
                "hala.numeric.Matrix",
                "hala.sparse.SparseMatrix",
            ],
            "source_docs": {
                "phase1_descriptor_contracts": "docs/phase1/descriptor_contracts.md",
                "phase1_container_contracts": "docs/phase1/container_contracts.md",
            },
        },
        "shared_foundations": {
            "统一运行时与错误模型": "partial",
            "数组张量与稀疏容器": "available",
            "数值与特殊函数核心": "partial",
            "线性代数与稀疏求解": "partial",
        },
        "container_contracts": {
            "packet": PHASE1_CONTAINER_PACKET,
            "doc_anchor": PHASE1_CONTAINER_PACKET,
            "python_surface": "hala.core.foundation",
            "rust_surface": [
                "hala_containers::Shape",
                "hala_containers::StridedLayout",
                "hala_containers::ArrayView",
                "hala_containers::ArrayViewMut",
                "hala_containers::ShapeCodec",
                "hala_containers::LayoutCodec",
                "hala_containers::ViewCodec",
                "hala_containers::RingQueue",
                "hala_containers::SlotKey",
                "hala_containers::StableSlotMap",
                "hala_containers::SmallBuffer",
            ],
            "assets": {
                "rust_container_surface": True,
                "shape_codec": True,
                "layout_codec": True,
                "view_codec": True,
                "dense_descriptor": True,
                "sparse_descriptor": True,
                "view_descriptor": True,
                "device_buffer_handle": True,
                "batch_layout": True,
                "matrix_object_methods": True,
                "sparse_object_methods": True,
            },
            "public_objects": [
                "hala.core.NativeDeviceBuffer",
                "hala.core.create_native_device_buffer",
                "hala.core.create_native_device_buffer_from_array",
                "hala.core.create_dense_array_from_device_buffer",
                "hala.core.native_device_buffer_to_array",
                "hala.numeric.Matrix",
                "hala.sparse.SparseMatrix",
            ],
            "source_docs": {
                "phase1_container_contracts": "docs/phase1/container_contracts.md",
                "phase1_descriptor_contracts": "docs/phase1/descriptor_contracts.md",
                "python_surface": [
                    "src/hala/core/foundation.py",
                    "src/hala/core/__init__.py",
                    "src/hala/numeric/matrix.py",
                    "src/hala/sparse/formats.py",
                ],
                "rust_surface": [
                    "rsrc/hala_containers/Cargo.toml",
                    "rsrc/hala_containers/src/lib.rs",
                    "rsrc/hala_containers/src/shape.rs",
                    "rsrc/hala_containers/src/layout.rs",
                    "rsrc/hala_containers/src/view.rs",
                    "rsrc/hala_containers/src/ring_queue.rs",
                    "rsrc/hala_containers/src/slot_map.rs",
                    "rsrc/hala_containers/src/small_buffer.rs",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "tests/phase1/containers/test_shape_layout.rs",
                    "rsrc/hala_containers/tests/codec_contract.rs",
                    "rsrc/hala_containers/tests/downstream_import.rs",
                ],
                "asset_contracts": {
                    "rust_container_surface": [
                        "rsrc/hala_containers/src/lib.rs",
                        "rsrc/hala_containers/src/shape.rs",
                        "rsrc/hala_containers/src/layout.rs",
                        "rsrc/hala_containers/src/view.rs",
                        "rsrc/hala_containers/src/ring_queue.rs",
                        "rsrc/hala_containers/src/slot_map.rs",
                        "rsrc/hala_containers/src/small_buffer.rs",
                    ],
                    "shape_codec": "rsrc/hala_containers/src/shape.rs",
                    "layout_codec": "rsrc/hala_containers/src/layout.rs",
                    "view_codec": "rsrc/hala_containers/src/view.rs",
                },
            },
        },
        "memory_pool_foundation": {
            **memory_pool_foundation_packet().to_dict(),
            "source_docs": {
                "phase1_memory_pool_contracts": "docs/phase1/memory_pool_contracts.md",
                "python_surface": [
                    "src/hala/core/runtime.py",
                    "src/hala/core/__init__.py",
                ],
                "rust_surface": [
                    "rsrc/hala_runtime/src/lib.rs",
                    "rsrc/hala_runtime/src/memory.rs",
                    "rsrc/hala_runtime/tests/memory_contract.rs",
                    "rsrc/hala_runtime/tests/runtime_surface_contract.rs",
                ],
                "native_surface": [
                    "csrc/include/hala_memory.h",
                    "csrc/core/hala_memory.c",
                    "csrc/include/hala_mempool.h",
                    "csrc/core/hala_mempool.c",
                    "csrc/tests/test_mempool.c",
                ],
                "asset_surface": [
                    "rsrc/hala_runtime/assets/memory_pool_foundation_packet.json",
                    "rsrc/hala_runtime/documentation/memory_pool_contract.json",
                    "rsrc/hala_runtime/templates/memory_pool_diagnostic_template.json",
                    "rsrc/hala_runtime/public_samples/memory_pool_public_sample.json",
                    "rsrc/hala_runtime/workspace_entry/memory_pool_workspace_entry.json",
                    "rsrc/hala_runtime/acceptance_reports/memory_pool_foundation_acceptance.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_runtime_memory_contracts.py",
                    "rsrc/hala_runtime/tests/memory_contract.rs",
                    "csrc/tests/test_mempool.c",
                ],
            },
        },
        "result_contracts": {
            "python_surface": [
                "hala.linalg",
                "hala.signal",
                "hala.sparse",
            ],
            "assets": {
                "tensor_object_diagnostics": True,
                "tensor_decomposition_result_objects": True,
                "tensor_completion_result_objects": True,
                "signal_result_diagnostics": True,
                "direct_solver_result": True,
                "least_squares_result": True,
                "iterative_solver_result": True,
                "factorization_result_objects": True,
                "spectral_result_objects": True,
            },
            "public_objects": [
                "hala.linalg.Tensor",
                "hala.linalg.CPTensor",
                "hala.linalg.TuckerTensor",
                "hala.linalg.TTTensor",
                "hala.linalg.CPDecompositionResult",
                "hala.linalg.DirectSolveResult",
                "hala.linalg.LeastSquaresResult",
                "hala.linalg.TensorCompletionResult",
                "hala.linalg.TTDecompositionResult",
                "hala.linalg.TuckerDecompositionResult",
                "hala.signal.AdaptiveFilterResult",
                "hala.signal.KalmanResult",
                "hala.signal.FilterCoefficients",
                "hala.signal.ZPKCoefficients",
                "hala.signal.SOSCoefficients",
                "hala.signal.FilterAnalysis",
                "hala.signal.CWTResult",
                "hala.signal.DWTResult",
                "hala.signal.WaveletDecomposition",
                "hala.signal.WaveletPacketNode",
                "hala.sparse.DirectSolveResult",
                "hala.sparse.IterativeSolveResult",
                "hala.sparse.LUFactorizationResult",
                "hala.sparse.QRFactorizationResult",
                "hala.sparse.CholeskyFactorizationResult",
                "hala.sparse.EigenSolveResult",
                "hala.sparse.TruncatedSVDResult",
            ],
        },
        "signal_foundation": {
            **signal_workspace.foundation_packet.to_dict(),
            "acceptance_report": signal_workspace.acceptance_report.to_dict(),
            "workspace_entry_id": signal_workspace.entry_id,
            "source_docs": {
                "python_surface": [
                    "src/hala/signal/_foundation.py",
                    "src/hala/signal/__init__.py",
                ],
                "asset_surface": [
                    "rsrc/hala-signal/assets/discrete_signal_foundation_freeze.json",
                    "rsrc/hala-signal/foundation_freeze.json",
                    "rsrc/hala-signal/workspace_entry/signal_workspace_entry.json",
                    "rsrc/hala-signal/regression_samples/signal_acceptance_report.json",
                ],
                "validation_surface": [
                    "tests/test_signal.py",
                    "tests/test_hala_python.py",
                ],
            },
        },
        "numeric_float_model": {
            **float_model_foundation_packet().to_dict(),
            "source_docs": {
                "python_surface": [
                    "src/hala/numeric/float_model.py",
                    "src/hala/numeric/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_float_model.h",
                    "csrc/numeric/float_model.c",
                    "csrc/numeric/hala_numeric_float_model_test.c",
                ],
                "internal_native_surface": [
                    "csrc/numeric/float_model_bridge.h",
                ],
                "rust_surface": [
                    "rsrc/hala-numeric/Cargo.toml",
                    "rsrc/hala-numeric/src/lib.rs",
                    "rsrc/hala-numeric/src/float_model.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-numeric/assets/float_model_foundation_freeze.json",
                    "rsrc/hala-numeric/packages/float_model_result_object_pack.json",
                    "rsrc/hala-numeric/packages/float_model_diagnostic_cache_pack.json",
                    "rsrc/hala-numeric/documentation/float_model_foundation_contract.json",
                    "rsrc/hala-numeric/templates/float_model_workflow_templates.json",
                    "rsrc/hala-numeric/public_samples/float_model_public_samples.json",
                    "rsrc/hala-numeric/public_samples/reference_compare_batch_validation.json",
                    "rsrc/hala-numeric/performance_profiles/float_model_hardware_promotion_evaluation.json",
                    "rsrc/hala-numeric/bridge_plans/float_model_external_bridge_plan.json",
                    "rsrc/hala-numeric/workspace_entry/float_model_workspace_entry.json",
                    "rsrc/hala-numeric/acceptance_reports/float_model_foundation_freeze_regression.json",
                ],
                "validation_surface": [
                    "tests/numeric/test_native_foundations.py",
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                ],
            },
        },
        "numeric_multiprecision": {
            **multiprecision_foundation_packet().to_dict(),
            "source_docs": {
                "python_surface": [
                    "src/hala/numeric/multiprecision_foundation.py",
                    "src/hala/numeric/native_foundations.py",
                    "src/hala/numeric/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_multiprecision.h",
                    "csrc/numeric/multiprecision.c",
                    "csrc/numeric/hala_numeric_multiprecision_test.c",
                ],
                "rust_surface": [
                    "rsrc/hala-numeric/Cargo.toml",
                    "rsrc/hala-numeric/src/lib.rs",
                    "rsrc/hala-numeric/src/multiprecision.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-numeric/assets/multiprecision_foundation_freeze.json",
                    "rsrc/hala-numeric/packages/multiprecision_result_object_pack.json",
                    "rsrc/hala-numeric/packages/multiprecision_project_engineering_package.json",
                    "rsrc/hala-numeric/documentation/multiprecision_foundation_contract.json",
                    "rsrc/hala-numeric/templates/multiprecision_workflow_templates.json",
                    "rsrc/hala-numeric/public_samples/multiprecision_public_samples.json",
                    "rsrc/hala-numeric/workspace_entry/multiprecision_workspace_entry.json",
                    "rsrc/hala-numeric/acceptance_reports/multiprecision_foundation_freeze_regression.json",
                    "rsrc/hala-numeric/reports/multiprecision_report_archive.json",
                ],
                "validation_surface": [
                    "tests/numeric/test_native_foundations.py",
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                ],
            },
        },
        "numeric_units": {
            **units_foundation_packet().to_dict(),
            "source_docs": {
                "python_surface": [
                    "src/hala/numeric/units_foundation.py",
                    "src/hala/numeric/native_foundations.py",
                    "src/hala/numeric/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_units.h",
                    "csrc/numeric/units.c",
                    "csrc/numeric/hala_numeric_units_test.c",
                ],
                "rust_surface": [
                    "rsrc/hala-numeric/Cargo.toml",
                    "rsrc/hala-numeric/src/lib.rs",
                    "rsrc/hala-numeric/src/units.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-numeric/assets/units_foundation_freeze.json",
                    "rsrc/hala-numeric/packages/units_result_object_pack.json",
                    "rsrc/hala-numeric/templates/units_help_template_bundle.json",
                    "rsrc/hala-numeric/distribution/units_offline_distribution_manifest.json",
                    "rsrc/hala-numeric/documentation/units_foundation_contract.json",
                    "rsrc/hala-numeric/public_samples/units_public_samples.json",
                    "rsrc/hala-numeric/workspace_entry/units_workspace_entry.json",
                    "rsrc/hala-numeric/acceptance_reports/units_foundation_freeze_regression.json",
                ],
                "validation_surface": [
                    "tests/numeric/test_native_foundations.py",
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                ],
            },
        },
        "numeric_quadrature": {
            **quadrature_foundation_packet().to_dict(),
            "source_docs": {
                "python_surface": [
                    "src/hala/numeric/quadrature_foundation.py",
                    "src/hala/numeric/integrate.py",
                    "src/hala/numeric/algorithms/integrate_core.py",
                    "src/hala/numeric/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_quadrature.h",
                    "csrc/numeric/quadrature.c",
                    "csrc/numeric/hala_numeric_quadrature_test.c",
                ],
                "rust_surface": [
                    "rsrc/hala-numeric/Cargo.toml",
                    "rsrc/hala-numeric/src/lib.rs",
                    "rsrc/hala-numeric/src/quadrature.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-numeric/assets/quadrature_foundation_freeze.json",
                    "rsrc/hala-numeric/packages/quadrature_result_object_pack.json",
                    "rsrc/hala-numeric/packages/quadrature_diagnostic_cache_pack.json",
                    "rsrc/hala-numeric/templates/quadrature_template_bundle.json",
                    "rsrc/hala-numeric/documentation/quadrature_foundation_contract.json",
                    "rsrc/hala-numeric/public_samples/quadrature_public_samples.json",
                    "rsrc/hala-numeric/workspace_entry/quadrature_workspace_entry.json",
                    "rsrc/hala-numeric/acceptance_reports/quadrature_foundation_freeze_regression.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                ],
            },
        },
        "numeric_error_propagation": {
            **error_propagation_foundation_packet().to_dict(),
            "source_docs": {
                "python_surface": [
                    "src/hala/numeric/error_propagation.py",
                    "src/hala/numeric/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_error_propagation.h",
                    "csrc/numeric/error_propagation.c",
                    "csrc/numeric/hala_numeric_error_propagation_test.c",
                ],
                "rust_surface": [
                    "rsrc/hala-numeric/src/error_propagation.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-numeric/assets/error_propagation_foundation_freeze.json",
                    "rsrc/hala-numeric/documentation/error_propagation_foundation_contract.json",
                    "rsrc/hala-numeric/packages/error_propagation_result_object_pack.json",
                    "rsrc/hala-numeric/packages/error_propagation_diagnostic_cache_pack.json",
                    "rsrc/hala-numeric/templates/error_propagation_workflow_templates.json",
                    "rsrc/hala-numeric/public_samples/error_propagation_public_samples.json",
                    "rsrc/hala-numeric/workspace_entry/error_propagation_workspace_entry.json",
                    "rsrc/hala-numeric/acceptance_reports/error_propagation_foundation_freeze_regression.json",
                ],
                "validation_surface": [
                    "tests/test_hala_python.py",
                    "tests/test_phase1_foundation.py",
                ],
            },
        },
        "numeric_interval": {
            **interval_foundation_packet().to_dict(),
            "source_docs": {
                "python_surface": [
                    "src/hala/numeric/interval_foundation.py",
                    "src/hala/numeric/native_foundations.py",
                    "src/hala/numeric/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_interval.h",
                    "csrc/numeric/interval.c",
                    "csrc/numeric/hala_numeric_interval_test.c",
                ],
                "rust_surface": [
                    "rsrc/hala-numeric/Cargo.toml",
                    "rsrc/hala-numeric/src/lib.rs",
                    "rsrc/hala-numeric/src/interval.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-numeric/assets/interval_foundation_freeze.json",
                    "rsrc/hala-numeric/packages/interval_result_object_pack.json",
                    "rsrc/hala-numeric/documentation/interval_foundation_contract.json",
                    "rsrc/hala-numeric/public_samples/interval_public_samples.json",
                    "rsrc/hala-numeric/workspace_entry/interval_workspace_entry.json",
                    "rsrc/hala-numeric/acceptance_reports/interval_foundation_freeze_regression.json",
                ],
                "validation_surface": [
                    "tests/numeric/test_native_foundations.py",
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                ],
            },
        },
        "numeric_diff": {
            **diff_foundation_packet().to_dict(),
            "source_docs": {
                "python_surface": [
                    "src/hala/numeric/diff_foundation.py",
                    "src/hala/numeric/diff/diff_core.py",
                    "src/hala/numeric/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_diff.h",
                    "csrc/numeric/diff.c",
                    "csrc/numeric/hala_numeric_diff_test.c",
                ],
                "rust_surface": [
                    "rsrc/hala-numeric/Cargo.toml",
                    "rsrc/hala-numeric/src/lib.rs",
                    "rsrc/hala-numeric/src/diff.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-numeric/assets/diff_foundation_freeze.json",
                    "rsrc/hala-numeric/packages/diff_result_object_pack.json",
                    "rsrc/hala-numeric/packages/diff_diagnostic_cache_pack.json",
                    "rsrc/hala-numeric/templates/diff_template_bundle.json",
                    "rsrc/hala-numeric/documentation/diff_foundation_contract.json",
                    "rsrc/hala-numeric/public_samples/diff_public_samples.json",
                    "rsrc/hala-numeric/workspace_entry/diff_workspace_entry.json",
                    "rsrc/hala-numeric/acceptance_reports/diff_foundation_freeze_regression.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                ],
            },
        },
        "numeric_random": {
            **random_foundation_packet().to_dict(),
            "source_docs": {
                "python_surface": [
                    "src/hala/numeric/random_foundation.py",
                    "src/hala/numeric/random/random_core.py",
                    "src/hala/numeric/native_foundations.py",
                    "src/hala/numeric/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_random.h",
                    "csrc/numeric/random.c",
                    "csrc/numeric/hala_numeric_random_test.c",
                ],
                "rust_surface": [
                    "rsrc/hala-numeric/Cargo.toml",
                    "rsrc/hala-numeric/src/lib.rs",
                    "rsrc/hala-numeric/src/random.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-numeric/assets/random_foundation_freeze.json",
                    "rsrc/hala-numeric/packages/random_result_object_pack.json",
                    "rsrc/hala-numeric/packages/random_project_engineering_package.json",
                    "rsrc/hala-numeric/reports/random_report_archive.json",
                    "rsrc/hala-numeric/templates/random_template_bundle.json",
                    "rsrc/hala-numeric/documentation/random_foundation_contract.json",
                    "rsrc/hala-numeric/public_samples/random_public_samples.json",
                    "rsrc/hala-numeric/workspace_entry/random_workspace_entry.json",
                    "rsrc/hala-numeric/acceptance_reports/random_foundation_freeze_regression.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "csrc/numeric/hala_numeric_random_test.c",
                ],
            },
        },
        "numeric_series": {
            **series_foundation_packet().to_dict(),
            "source_docs": {
                "python_surface": [
                    "src/hala/numeric/series_foundation.py",
                    "src/hala/numeric/series_foundation_impl.py",
                    "src/hala/numeric/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_series.h",
                    "csrc/numeric/series.c",
                    "csrc/numeric/hala_numeric_series_test.c",
                ],
                "rust_surface": [
                    "rsrc/hala-numeric/Cargo.toml",
                    "rsrc/hala-numeric/src/lib.rs",
                    "rsrc/hala-numeric/src/series.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-numeric/assets/series_foundation_freeze.json",
                    "rsrc/hala-numeric/packages/series_result_object_pack.json",
                    "rsrc/hala-numeric/packages/series_project_engineering_package.json",
                    "rsrc/hala-numeric/reports/series_report_archive.json",
                    "rsrc/hala-numeric/scans/series_parameter_scan_snapshot.json",
                    "rsrc/hala-numeric/templates/series_template_bundle.json",
                    "rsrc/hala-numeric/documentation/series_foundation_contract.json",
                    "rsrc/hala-numeric/public_samples/series_public_samples.json",
                    "rsrc/hala-numeric/workspace_entry/series_workspace_entry.json",
                    "rsrc/hala-numeric/acceptance_reports/series_foundation_freeze_regression.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "csrc/numeric/hala_numeric_series_test.c",
                ],
            },
        },
        "numeric_matfunc": {
            **matfunc_foundation_packet().to_dict(),
            "source_docs": {
                "python_surface": [
                    "src/hala/numeric/matfunc_foundation.py",
                    "src/hala/numeric/linalg.py",
                    "src/hala/linalg/__init__.py",
                    "src/hala/numeric/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_matfunc.h",
                    "csrc/numeric/matfunc.c",
                    "csrc/numeric/hala_numeric_matfunc_test.c",
                ],
                "rust_surface": [
                    "rsrc/hala-numeric/Cargo.toml",
                    "rsrc/hala-numeric/src/lib.rs",
                    "rsrc/hala-numeric/src/matfunc.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-numeric/assets/matfunc_foundation_freeze.json",
                    "rsrc/hala-numeric/packages/matfunc_project_engineering_package.json",
                    "rsrc/hala-numeric/reports/matfunc_report_archive.json",
                    "rsrc/hala-numeric/scans/matfunc_parameter_scan_snapshot.json",
                    "rsrc/hala-numeric/packages/matfunc_benchmark_reference_pack.json",
                    "rsrc/hala-numeric/templates/matfunc_help_template_bundle.json",
                    "rsrc/hala-numeric/documentation/matfunc_foundation_contract.json",
                    "rsrc/hala-numeric/public_samples/matfunc_public_samples.json",
                    "rsrc/hala-numeric/workspace_entry/matfunc_workspace_entry.json",
                    "rsrc/hala-numeric/acceptance_reports/matfunc_foundation_freeze_regression.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "tests/test_linalg_api.py",
                    "csrc/numeric/hala_numeric_matfunc_test.c",
                ],
            },
        },
        "numeric_dense_core": {
            **numeric_core_packet.to_dict(),
            "benchmark_targets": list(getattr(numeric_core_packet, "benchmark_targets", ())),
            "acceptance_entrypoints": list(
                getattr(numeric_core_packet, "acceptance_entrypoints", ())
            ),
            "optional_validation_lanes": list(
                getattr(numeric_core_packet, "optional_validation_lanes", ())
            ),
            "source_docs": {
                "python_surface": [
                    "src/hala/numeric/packet.py",
                    "src/hala/numeric/__init__.py",
                    "src/hala/numeric/matrix.py",
                ],
                "asset_surface": [
                    "docs/phase1/numeric_kernel_packet_dense_core.md",
                    "docs/phase1/benchmark_reference_baseline.md",
                ],
                "phase1_numeric_kernel_packet": "docs/phase1/numeric_kernel_packet_dense_core.md",
                "native_surface": [
                    "csrc/numeric/reduction.cpp",
                    "csrc/numeric/blas1.cpp",
                    "csrc/numeric/simd/dispatch.cpp",
                ],
                "validation_surface": [
                    "tests/numeric/test_reduction.cpp",
                    "tests/numeric/test_blas1.cpp",
                    "tests/numeric/test_dispatch.cpp",
                    "tests/numeric/benchmark_dense_core.cpp",
                    "tests/numeric/test_trusted_blas_parity.cpp",
                ],
                "ops_surface": [
                    "ops/scripts/run_phase1_smoke.ps1",
                    "ops/scripts/run_phase1_reference_benchmark.ps1",
                ],
            },
        },
        "numeric_rootfind": {
            **rootfind_foundation_packet().to_dict(),
            "source_docs": {
                "python_surface": [
                    "src/hala/numeric/rootfind_foundation.py",
                    "src/hala/numeric/native_foundations.py",
                    "src/hala/numeric/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_rootfind.h",
                    "csrc/numeric/rootfind.c",
                    "csrc/numeric/hala_numeric_rootfind_test.c",
                ],
                "rust_surface": [
                    "rsrc/hala-numeric/Cargo.toml",
                    "rsrc/hala-numeric/src/lib.rs",
                    "rsrc/hala-numeric/src/rootfind.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-numeric/assets/rootfind_foundation_freeze.json",
                    "rsrc/hala-numeric/packages/rootfind_result_object_pack.json",
                    "rsrc/hala-numeric/packages/rootfind_benchmark_reference_package.json",
                    "rsrc/hala-numeric/templates/rootfind_template_bundle.json",
                    "rsrc/hala-numeric/documentation/rootfind_foundation_contract.json",
                    "rsrc/hala-numeric/public_samples/rootfind_public_samples.json",
                    "rsrc/hala-numeric/workspace_entry/rootfind_workspace_entry.json",
                    "rsrc/hala-numeric/acceptance_reports/rootfind_foundation_freeze_regression.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "csrc/numeric/hala_numeric_rootfind_test.c",
                ],
            },
        },
        "fft_foundation": {
            **fft_foundation_manifest(),
            "source_docs": {
                "python_surface": [
                    "src/hala/fft/__init__.py",
                    "src/hala/fft/foundation.py",
                    "src/hala/numeric/fft.py",
                    "src/hala/numeric/algorithms/fft_core.py",
                ],
                "native_surface": [
                    "csrc/include/hala_fft.h",
                    "csrc/fft/cooley_tukey.cpp",
                    "csrc/fft/rfft.cpp",
                    "csrc/fft/fft_nd.cpp",
                ],
                "rust_surface": [
                    "rsrc/hala-common/src/ffi.rs",
                    "rsrc/hala-numeric/Cargo.toml",
                    "rsrc/hala-numeric/src/lib.rs",
                    "rsrc/hala-py/src/py_numeric.rs",
                ],
                "asset_surface": [
                    "src/hala/fft/assets/fft_foundation_packet.json",
                    "src/hala/fft/assets/fft_foundation_freeze_manifest.json",
                    "src/hala/fft/assets/fft_workspace_entry.json",
                    "src/hala/fft/assets/fft_impulse_response_sample.json",
                    "src/hala/fft/assets/fft_roundtrip_reference_sample.json",
                    "src/hala/fft/assets/fft_single_tone_power_spectrum_sample.json",
                ],
                "validation_surface": [
                    "tests/test_fft.py",
                    "tests/test_hala_python.py",
                    "tests/test_phase1_foundation.py",
                    "csrc/tests/test_fft.cpp",
                ],
            },
        },
        "geometry_foundation": {
            **geometry_foundation,
            "source_docs": {
                "python_surface": [
                    "src/hala/geometry/__init__.py",
                    "src/hala/geometry/foundation.py",
                    "src/hala/geometry/algorithms.py",
                    "src/hala/geometry/primitives.py",
                ],
                "native_surface": [
                    "csrc/include/hala_algorithms.h",
                    "csrc/legacy/hala_domains.c",
                    "csrc/legacy/hala_geometry.c",
                ],
                "rust_surface": [
                    "rsrc/hala-geometry/Cargo.toml",
                    "rsrc/hala-geometry/src/lib.rs",
                    "rsrc/hala-py/src/py_geometry.rs",
                ],
                "asset_surface": [
                    "src/hala/geometry/assets/geometry_foundation_packet.json",
                    "src/hala/geometry/assets/geometry_foundation_freeze_manifest.json",
                    "src/hala/geometry/assets/geometry_workspace_entry.json",
                    "src/hala/geometry/assets/geometry_convex_hull_reference_sample.json",
                    "src/hala/geometry/assets/geometry_point_in_polygon_reference_sample.json",
                    "src/hala/geometry/assets/geometry_line_intersection_reference_sample.json",
                ],
                "validation_surface": [
                    "tests/test_geometry.py",
                    "tests/test_hala_python.py",
                    "tests/test_phase1_foundation.py",
                ],
            },
        },
        "crs_foundation": {
            **crs_packet.to_dict(),
            "workspace_entry": crs_workspace.to_dict(),
            "workspace_entry_id": crs_workspace.entry_id,
            "asset_manifest": crs_asset_manifest(),
            "freeze_readiness": crs_readiness.to_dict(),
            "source_docs": {
                "python_surface": [
                    "src/hala/geometry/crs_foundation.py",
                    "src/hala/geometry/__init__.py",
                ],
                "native_surface": [
                    "csrc/legacy/gis/hala_gis_crs.h",
                    "csrc/legacy/gis/hala_gis_crs.c",
                ],
                "asset_surface": list(crs_packet.asset_paths),
                "validation_surface": [
                    "tests/test_geometry.py",
                    "tests/test_hala_python.py",
                    "tests/test_phase1_foundation.py",
                    "csrc/legacy/gis/test_hala_gis_crs.c",
                ],
            },
        },
        "ode_foundation": {
            **ode_workspace.foundation_packet.to_dict(),
            "acceptance_report": ode_acceptance_report.to_dict(),
            "workspace_entry_id": ode_workspace.entry_id,
            "asset_paths": [
                "rsrc/hala-ode/foundation_packet.json",
                "rsrc/hala-ode/workspace_entry.json",
                "rsrc/hala-ode/teaching_samples/ivp_teaching_sample.json",
                "rsrc/hala-ode/research_samples/bvp_shooting_method_reproduction.json",
                "rsrc/hala-ode/regression_samples/industrial_operating_condition_regression_pack.json",
                "rsrc/hala-ode/performance_profiles/foundation_frozen_cpu_baseline.json",
                "rsrc/hala-ode/performance_profiles/hardware_promotion_evaluation.json",
            ],
            "source_docs": {
                "python_surface": [
                    "src/hala/ode/_foundation.py",
                    "src/hala/ode/assets.py",
                    "src/hala/ode/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_ode_system.h",
                    "csrc/ode/ode_system.c",
                    "csrc/numeric/hala_ode_foundation.c",
                    "csrc/numeric/hala_numeric_ode_foundation_test.c",
                ],
                "asset_surface": [
                    "rsrc/hala-ode/foundation_packet.json",
                    "rsrc/hala-ode/workspace_entry.json",
                    "rsrc/hala-ode/teaching_samples/ivp_teaching_sample.json",
                    "rsrc/hala-ode/research_samples/bvp_shooting_method_reproduction.json",
                    "rsrc/hala-ode/regression_samples/industrial_operating_condition_regression_pack.json",
                    "rsrc/hala-ode/performance_profiles/foundation_frozen_cpu_baseline.json",
                    "rsrc/hala-ode/performance_profiles/hardware_promotion_evaluation.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "tests/test_integrate.py",
                ],
            },
        },
        "dense_linalg_foundation": {
            **dense_linalg_foundation_packet().to_dict(),
            "source_docs": {
                "python_surface": [
                    "src/hala/linalg/foundation.py",
                    "src/hala/linalg/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_linalg_foundation.h",
                    "csrc/linalg/foundation.cpp",
                ],
                "rust_surface": [
                    "rsrc/hala-linalg/Cargo.toml",
                    "rsrc/hala-linalg/src/lib.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-linalg/assets/dense_linalg_foundation_freeze.json",
                    "rsrc/hala-linalg/assets/dense_linalg_task_sheet.jsonl",
                ],
                "validation_surface": [
                    "tests/test_linalg_api.py",
                ],
            },
        },
        "bio_sequence_foundation": {
            **bio_sequence_foundation_manifest(),
            "source_docs": {
                "python_surface": [
                    "src/hala/bioinformatics/__init__.py",
                    "src/hala/bioinformatics/bio_assets.py",
                    "src/hala/bioinformatics/foundation.py",
                ],
                "asset_surface": [
                    "src/hala/bioinformatics/assets/bio_sequence_acceptance_gates.json",
                    "src/hala/bioinformatics/assets/bio_sequence_acceptance_samples.json",
                    "src/hala/bioinformatics/assets/bio_sequence_workspace_templates.json",
                    "src/hala/bioinformatics/assets/bio_sequence_foundation_freeze_manifest.json",
                ],
                "validation_surface": [
                    "tests/test_bioinformatics_foundation.py",
                ],
            },
        },
        "fem_foundation": {
            **fem_foundation,
            "workspace_entry_id": str(fem_foundation["workspace_entry"]["entry_id"]),
            "source_docs": {
                "python_surface": [
                    "src/hala/fem/foundation.py",
                    "src/hala/fem/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_fem.h",
                    "csrc/include/hala_fem_variational_freeze.h",
                    "csrc/legacy/fem/hala_fem_variational_freeze.h",
                    "csrc/legacy/fem/hala_fem_variational_freeze.c",
                    "csrc/legacy/fem/test_hala_fem_variational_freeze.c",
                ],
                "rust_surface": [
                    "rsrc/hala-fem/Cargo.toml",
                    "rsrc/hala-fem/src/lib.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-fem/assets/variational_foundation_freeze.json",
                    "rsrc/hala-fem/assets/variational_task_sheet.jsonl",
                    "rsrc/hala-fem/workspace_entry/variational_workspace_entry.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "tests/test_fem_foundation.py",
                ],
            },
        },
        "graph_foundation": {
            **hala_graph_foundation_packet().to_dict(),
            "source_docs": {
                "python_surface": [
                    "src/hala/graph/foundation.py",
                    "src/hala/graph/__init__.py",
                ],
                "native_surface": [
                    "csrc/legacy/graph/hala_graph_freeze.h",
                    "csrc/legacy/graph/hala_graph_freeze.c",
                    "csrc/legacy/graph/test_hala_graph_freeze.c",
                ],
                "rust_surface": [
                    "rsrc/hala-graph/Cargo.toml",
                    "rsrc/hala-graph/src/lib.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-graph/assets/graph_foundation_freeze.json",
                    "rsrc/hala-graph/assets/graph_template_bundle.json",
                    "rsrc/hala-graph/assets/graph_public_samples.json",
                    "rsrc/hala-graph/assets/graph_acceptance_manifest.json",
                ],
                "validation_surface": [
                    "tests/test_hala_python.py",
                    "tests/test_phase1_foundation.py",
                ],
            },
        },
        "stats_foundation": {
            **hala_stats_foundation_packet().to_dict(),
            "acceptance_report": _frozen_stats_acceptance_report(),
            "asset_paths": [
                "rsrc/hala-stats/assets/stats_foundation_freeze.json",
                "rsrc/hala-stats/workspace_entry/stats_workspace_entry.json",
            ],
            "source_docs": {
                "python_surface": [
                    "src/hala/stats/_foundation.py",
                    "src/hala/stats/descriptive.py",
                    "src/hala/stats/__init__.py",
                ],
                "rust_surface": [
                    "rsrc/hala-stats/Cargo.toml",
                    "rsrc/hala-stats/src/lib.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-stats/assets/stats_foundation_freeze.json",
                    "rsrc/hala-stats/acceptance_reports/stats_foundation_freeze_regression.json",
                    "rsrc/hala-stats/workspace_entry/stats_workspace_entry.json",
                ],
                "validation_surface": [
                    "tests/test_stats.py",
                    "tests/test_phase1_foundation.py",
                ],
            },
        },
        "finance_market_data_foundation": {
            **hala_finance_market_data_foundation_packet().to_dict(),
            "asset_paths": [
                "rsrc/hala-finance/assets/market_data_foundation_freeze.json",
            ],
            "source_docs": {
                "python_surface": [
                    "src/hala/finance/market_data.py",
                    "src/hala/finance/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_finance.h",
                    "csrc/include/hala_finance_market_data.h",
                    "csrc/legacy/finance/hala_finance_market_data.h",
                    "csrc/legacy/finance/hala_finance_market_data.c",
                    "csrc/legacy/finance/test_hala_finance_market_data.c",
                ],
                "rust_surface": [
                    "rsrc/hala-finance/Cargo.toml",
                    "rsrc/hala-finance/src/lib.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-finance/assets/market_data_foundation_freeze.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                ],
            },
        },
        "image_foundation": {
            **image_foundation,
            "source_docs": {
                "python_surface": [
                    "src/hala/image/foundation.py",
                    "src/hala/image/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_image.h",
                    "csrc/include/hala_image_io.h",
                    "csrc/image/pixel.c",
                    "csrc/image/image_io_core.c",
                ],
                "rust_surface": [
                    "rsrc/hala-image/Cargo.toml",
                    "rsrc/hala-image/src/lib.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-image/foundation_packet.json",
                    "rsrc/hala-image/workspace_entry.json",
                    "rsrc/hala-image/acceptance/acceptance_report.json",
                    "rsrc/hala-image/object_packs/visual_result_object_package.json",
                    "rsrc/hala-image/cache_packs/processing_cache_package.json",
                    "rsrc/hala-image/regression_samples/public_regression_samples.json",
                    "rsrc/hala-image/teaching_samples/pixel_and_colorspace_teaching_sample.json",
                    "rsrc/hala-image/research_samples/image_io_metadata_reproducibility_sample.json",
                    "rsrc/hala-image/performance_profiles/foundation_frozen_scalar_baseline.json",
                    "rsrc/hala-image/performance_profiles/hardware_promotion_evaluation.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "tests/test_image_advanced.py",
                ],
            },
        },
        "ml_autodiff_foundation": {
            **ml_autodiff_packet.to_dict(),
            "acceptance_evaluation": ml_autodiff_workspace.acceptance_evaluation.to_dict(),
            "workspace_entry_id": ml_autodiff_workspace.entry_id,
            "asset_paths": [
                "rsrc/hala-ml/foundation_packet.json",
                "rsrc/hala-ml/workspace_entry.json",
                "rsrc/hala-ml/assets/tensor_autodiff_foundation_freeze.json",
                "rsrc/hala-ml/foundation_docs/tensor_autodiff_foundation_freeze.json",
                "rsrc/hala-ml/packages/model_training_result_object_pack/gradient_object.json",
                "rsrc/hala-ml/packages/gradient_execution_cache_pack/backpropagation_trace.json",
                "rsrc/hala-ml/packages/model_governance_regression_sample_pack/derivative_consistency_report.json",
                "rsrc/hala-ml/packages/model_training_result_object_pack/computation_graph_snapshot.json",
                "rsrc/hala-ml/regression_reports/acceptance_evaluation.json",
                "rsrc/hala-ml/teaching_samples/autodiff_teaching_sample.json",
                "rsrc/hala-ml/research_samples/computation_graph_execution_graph_reproduction.json",
                "rsrc/hala-ml/performance_profiles/hardware_promotion_evaluation.json",
            ],
            "source_docs": {
                "python_surface": [
                    "src/hala/ml/autodiff.py",
                    "src/hala/ml/__init__.py",
                ],
                "native_surface": [
                    "csrc/ml/hala_ml.h",
                    "csrc/ml/hala_ml.c",
                ],
                "rust_surface": [
                    "rsrc/hala-ml/Cargo.toml",
                    "rsrc/hala-ml/src/lib.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-ml/foundation_packet.json",
                    "rsrc/hala-ml/workspace_entry.json",
                    "rsrc/hala-ml/assets/tensor_autodiff_foundation_freeze.json",
                    "rsrc/hala-ml/foundation_docs/tensor_autodiff_foundation_freeze.json",
                    "rsrc/hala-ml/packages/model_training_result_object_pack/gradient_object.json",
                    "rsrc/hala-ml/packages/gradient_execution_cache_pack/backpropagation_trace.json",
                    "rsrc/hala-ml/packages/model_governance_regression_sample_pack/derivative_consistency_report.json",
                    "rsrc/hala-ml/packages/model_training_result_object_pack/computation_graph_snapshot.json",
                    "rsrc/hala-ml/regression_reports/acceptance_evaluation.json",
                    "rsrc/hala-ml/teaching_samples/autodiff_teaching_sample.json",
                    "rsrc/hala-ml/research_samples/computation_graph_execution_graph_reproduction.json",
                    "rsrc/hala-ml/performance_profiles/hardware_promotion_evaluation.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "tests/test_ml_autodiff_foundation.py",
                ],
            },
        },
        "notebook_foundation": {
            **notebook_packet.to_dict(),
            "foundation_freeze_readiness_report": notebook_freeze_readiness.to_dict(),
            "asset_manifest": notebook_asset_manifest,
            "asset_paths": notebook_asset_paths,
            "workspace_bundle_names": list(hala_notebook_workspace_bundle_names()),
            "workspace_entry_id": notebook_workspace.entry_id,
            "source_docs": {
                "python_surface": [
                    "src/hala/notebook/_foundation.py",
                    "src/hala/notebook/__init__.py",
                    "src/hala/notebook/display.py",
                    "src/hala/notebook/export.py",
                    "src/hala/notebook/widgets.py",
                ],
                "native_surface": [
                    "csrc/include/hala/shell/types.h",
                    "csrc/include/hala/shell/event.h",
                    "csrc/include/hala/shell/active_context.h",
                    "csrc/include/hala/shell/panel_layout.h",
                    "csrc/include/hala/shell/workspace_session.h",
                    "csrc/include/hala/shell/result_dock.h",
                    "csrc/include/hala/shell/recent_projects.h",
                    "csrc/include/hala/shell/crash_recovery.h",
                    "csrc/shell/types.cpp",
                    "csrc/shell/event/event_bus.cpp",
                    "csrc/shell/context/active_context.cpp",
                    "csrc/shell/workspace/panel_layout.cpp",
                    "csrc/shell/workspace/workspace_session.cpp",
                    "csrc/shell/result_dock/result_dock.cpp",
                    "csrc/shell/recent/recent_projects.cpp",
                    "csrc/shell/recovery/crash_recovery.cpp",
                ],
                "rust_surface": [
                    "rsrc/hala-notebook/Cargo.toml",
                    "rsrc/hala-notebook/src/lib.rs",
                    "rsrc/hala-notebook/src/foundation.rs",
                    "rsrc/hala-py/src/py_notebook.rs",
                ],
                "asset_surface": notebook_asset_paths,
                "validation_surface": [
                    "CMakeLists.txt",
                    "csrc/tests/CMakeLists.txt",
                    "csrc/tests/test_shell_workspace.cpp",
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "tests/test_notebook.py",
                ],
            },
        },
        "optim_lp_foundation": {
            **optim_lp_bundle.foundation_packet.to_dict(),
            "acceptance_report": optim_lp_bundle.acceptance_report.to_dict(),
            "workspace_entry": optim_lp_bundle.workspace_entry.to_dict(),
            "workspace_entry_id": optim_lp_bundle.workspace_entry.entry_id,
            "formal_objects": _plain_value(optim_lp_bundle.formal_objects),
            "workflow_contracts": _plain_value(optim_lp_bundle.workflow_contracts),
            "acceptance_cases": _plain_value(optim_lp_bundle.acceptance_cases),
            "regression_samples": _plain_value(optim_lp_bundle.regression_samples),
            "asset_records": _plain_value(optim_lp_bundle.asset_records),
            "asset_paths": [
                "rsrc/hala-optim/assets/lp.freeze.v1/foundation_packet.json",
                "rsrc/hala-optim/assets/lp.freeze.v1/formal_objects.json",
                "rsrc/hala-optim/assets/lp.freeze.v1/workflow_contracts.json",
                "rsrc/hala-optim/assets/lp.freeze.v1/acceptance_gates.json",
                "rsrc/hala-optim/assets/lp.freeze.v1/acceptance_report.json",
                "rsrc/hala-optim/assets/lp.freeze.v1/template_assets.json",
                "rsrc/hala-optim/assets/lp.freeze.v1/template_bundles.json",
                "rsrc/hala-optim/assets/lp.freeze.v1/stage_deliverables.json",
                "rsrc/hala-optim/assets/lp.freeze.v1/promotion_rules.json",
                "rsrc/hala-optim/assets/lp.freeze.v1/workspace_routes.json",
                "rsrc/hala-optim/assets/lp.freeze.v1/asset_catalog.json",
                "rsrc/hala-optim/assets/lp.freeze.v1/workspace_entry.json",
                "rsrc/hala-optim/assets/lp.freeze.v1/foundation_bundle.json",
                "rsrc/hala-optim/assets/lp.freeze.v1/lp_teaching_sample/sample.json",
                "rsrc/hala-optim/assets/lp.freeze.v1/lp_dense_regression_sample/sample.json",
                "rsrc/hala-optim/assets/lp.freeze.v1/lp_factory_mix_regression_sample/sample.json",
            ],
            "source_docs": {
                "python_surface": [
                    "src/hala/optim/lp_packet.py",
                    "src/hala/optim/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_lp.h",
                    "csrc/include/hala_optim.h",
                    "csrc/optim/lp_model.c",
                    "csrc/optim/lp_freeze_impl.c",
                    "csrc/optim/lp_dual_simplex.c",
                ],
                "rust_surface": [
                    "rsrc/hala-optim/Cargo.toml",
                    "rsrc/hala-optim/src/lib.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-optim/assets/lp.freeze.v1/foundation_packet.json",
                    "rsrc/hala-optim/assets/lp.freeze.v1/formal_objects.json",
                    "rsrc/hala-optim/assets/lp.freeze.v1/workflow_contracts.json",
                    "rsrc/hala-optim/assets/lp.freeze.v1/acceptance_gates.json",
                    "rsrc/hala-optim/assets/lp.freeze.v1/acceptance_report.json",
                    "rsrc/hala-optim/assets/lp.freeze.v1/template_assets.json",
                    "rsrc/hala-optim/assets/lp.freeze.v1/template_bundles.json",
                    "rsrc/hala-optim/assets/lp.freeze.v1/stage_deliverables.json",
                    "rsrc/hala-optim/assets/lp.freeze.v1/promotion_rules.json",
                    "rsrc/hala-optim/assets/lp.freeze.v1/workspace_routes.json",
                    "rsrc/hala-optim/assets/lp.freeze.v1/asset_catalog.json",
                    "rsrc/hala-optim/assets/lp.freeze.v1/workspace_entry.json",
                    "rsrc/hala-optim/assets/lp.freeze.v1/foundation_bundle.json",
                    "rsrc/hala-optim/assets/lp.freeze.v1/lp_teaching_sample/sample.json",
                    "rsrc/hala-optim/assets/lp.freeze.v1/lp_dense_regression_sample/sample.json",
                    "rsrc/hala-optim/assets/lp.freeze.v1/lp_factory_mix_regression_sample/sample.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "tests/test_optimize.py",
                ],
            },
        },
        "classic_control_foundation": {
            **_plain_value(control_packet),
            "workspace_entry_id": control_workspace.entry_id,
            "source_docs": {
                "python_surface": [
                    "src/hala/control/foundation.py",
                    "src/hala/control/__init__.py",
                ],
                "native_surface": [
                    "csrc/legacy/control/hala_control_classic_freeze.h",
                    "csrc/legacy/control/hala_control_classic_freeze.c",
                ],
                "asset_surface": list(control_packet.asset_paths),
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "tests/test_control.py",
                ],
            },
        },
        "circuit_foundation": {
            **hala_circuit_foundation_packet().to_dict(),
            "acceptance_evaluation": circuit_workspace.acceptance_evaluation.to_dict(),
            "workspace_entry_id": circuit_workspace.entry_id,
            "source_docs": {
                "python_surface": [
                    "src/hala/circuit/foundation.py",
                    "src/hala/circuit/assets.py",
                    "src/hala/circuit/__init__.py",
                ],
                "native_surface": [
                    "csrc/legacy/circuit/hala_circuit_schematic.h",
                    "csrc/legacy/circuit/hala_circuit_schematic.c",
                ],
                "rust_surface": [
                    "rsrc/hala-circuit/Cargo.toml",
                    "rsrc/hala-circuit/src/lib.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-circuit/assets/schematic_modeling_foundation_freeze.json",
                    "rsrc/hala-circuit/workspace-entry/schematic_modeling_workspace_entry.json",
                    "rsrc/hala-circuit/freeze-stage/teaching_voltage_divider.json",
                    "rsrc/hala-circuit/freeze-stage/device_library_rc_filter_repro.json",
                    "rsrc/hala-circuit/templates/schematic_boundary_confirmation_contract.json",
                    "rsrc/hala-circuit/templates/device_library_loading_contract.json",
                    "rsrc/hala-circuit/templates/solver_condition_setup_contract.json",
                    "rsrc/hala-circuit/bridge-plans/external_reference_exit.json",
                    "rsrc/hala-circuit/performance-profiles/hardware_promotion_evaluation.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                ],
            },
        },
        "text_foundation": {
            **text_workspace.foundation_packet.to_dict(),
            "acceptance_report": text_workspace.acceptance_evaluation.to_dict(),
            "workspace_entry_id": text_workspace.entry_id,
            "source_docs": {
                "python_surface": [
                    "src/hala/text/foundation.py",
                    "src/hala/text/__init__.py",
                ],
                "native_surface": [
                    "csrc/legacy/text/hala_text_intake.h",
                    "csrc/legacy/text/hala_text_intake.c",
                ],
                "rust_surface": [
                    "rsrc/hala-text/Cargo.toml",
                    "rsrc/hala-text/src/lib.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-text/assets/text_foundation_freeze.json",
                    "rsrc/hala-text/assets/text_corpus_catalog.jsonl",
                    "rsrc/hala-text/assets/literature_parsing_tasks.jsonl",
                    "rsrc/hala-text/assets/term_glossary_aliases.jsonl",
                    "rsrc/hala-text/assets/entity_relation_samples.jsonl",
                    "rsrc/hala-text/assets/rule_lexical_trace_samples.jsonl",
                    "rsrc/hala-text/corpora/research_review_utf8.txt",
                    "rsrc/hala-text/corpora/enterprise_kb.csv",
                    "rsrc/hala-text/corpora/paper_sections.jsonl",
                    "rsrc/hala-text/corpora/jats_metadata.xml",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                ],
            },
        },
        "parallel_scheduler_foundation": {
            **parallel_packet,
            "packet": str(parallel_packet["packet_id"]),
            "freeze_manifest": parallel_freeze_manifest,
            "asset_manifest": hala_parallel_scheduler_asset_manifest(),
            "formal_objects": hala_parallel_scheduler_formal_objects(),
            "runtime_archives": {
                archive_name: {
                    "object_type": str(archive["object_type"]),
                    "entry_count": int(archive["entry_count"]),
                }
                for archive_name, archive in parallel_runtime_archives.items()
            },
            "workflow_bundles": {
                workflow_name: {
                    "acceptance_profile": bundle["workflow_runtime"]["acceptance_profile"],
                    "acceptance_evidence": bundle["workflow_runtime"]["acceptance_evidence"],
                    "formal_object_count": len(bundle["formal_objects"]),
                }
                for workflow_name, bundle in parallel_workflow_bundles.items()
            },
            "source_docs": {
                "python_surface": [
                    "src/hala/parallel/__init__.py",
                    "src/hala/parallel/async_compute.py",
                    "src/hala/parallel/mapreduce.py",
                    "src/hala/parallel/scheduler_assets.py",
                ],
                "native_surface": [
                    "csrc/accel/task_scheduler.h",
                    "csrc/accel/task_scheduler.c",
                ],
                "rust_surface": [
                    "rsrc/hala-common/src/scheduler_assets.rs",
                ],
                "asset_surface": [
                    "src/hala/parallel/assets/task_graph_definition_spec.json",
                    "src/hala/parallel/assets/thread_pool_config_templates.json",
                    "src/hala/parallel/assets/device_capability_catalog_template.json",
                    "src/hala/parallel/assets/gpu_job_ticket_template.json",
                    "src/hala/parallel/assets/scheduler_acceptance_gates.json",
                    "src/hala/parallel/assets/scheduler_acceptance_samples.json",
                    "src/hala/parallel/assets/scheduler_foundation_freeze_manifest.json",
                    "src/hala/parallel/assets/scheduler_foundation_packet.json",
                ],
                "validation_surface": [
                    "CMakeLists.txt",
                    "csrc/tests/CMakeLists.txt",
                    "csrc/tests/test_task_scheduler.c",
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "tests/test_parallel_advanced.py",
                ],
            },
        },
        "quantum_foundation": {
            **hala_quantum_foundation_packet().to_dict(),
            "workspace_entry_id": quantum_workspace.entry_id,
            "source_docs": {
                "python_surface": [
                    "src/hala/quantum/foundation.py",
                    "src/hala/quantum/__init__.py",
                ],
                "native_surface": [
                    "csrc/legacy/quantum/hala_quantum_state.h",
                    "csrc/legacy/quantum/hala_quantum_state.c",
                ],
                "rust_surface": [
                    "rsrc/hala-common/Cargo.toml",
                    "rsrc/hala-common/src/quantum_assets.rs",
                ],
                "asset_surface": [
                    "src/hala/quantum/assets/quantum_foundation_freeze_manifest.json",
                    "src/hala/quantum/assets/quantum_acceptance_samples.json",
                    "src/hala/quantum/assets/quantum_noise_model_templates.json",
                    "src/hala/quantum/assets/quantum_circuit_engineering_package_template.json",
                    "src/hala/quantum/assets/quantum_public_examples.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                ],
            },
        },
        "physics_finite_volume_foundation": {
            **finite_volume_foundation_packet().to_dict(),
            "source_docs": {
                "python_surface": [
                    "src/hala/physics/finite_volume.py",
                    "src/hala/physics/finite_volume_assets.py",
                    "src/hala/physics/__init__.py",
                ],
                "native_surface": [
                    "csrc/legacy/physics/hala_physics_finite_volume.h",
                    "csrc/legacy/physics/hala_physics_finite_volume.c",
                ],
                "asset_surface": [
                    "rsrc/hala-physics/assets/control_volume_finite_volume_foundation_freeze.json",
                    "rsrc/hala-physics/foundation_packet.json",
                    "rsrc/hala-physics/workspace_entry.json",
                ],
                "validation_surface": [
                    "tests/test_physics_finite_volume.py",
                ],
            },
        },
        "robotics_kinematics_foundation": {
            **robotics_workspace.foundation_packet.to_dict(),
            "workspace_entry_id": robotics_workspace.entry_id,
            "source_docs": {
                "python_surface": [
                    "src/hala/robotics/foundation.py",
                    "src/hala/robotics/__init__.py",
                ],
                "native_surface": [
                    "csrc/legacy/robotics/hala_robotics_kinematics.h",
                    "csrc/legacy/robotics/hala_robotics_kinematics.c",
                    "csrc/legacy/robotics/test_hala_robotics_kinematics.c",
                ],
                "rust_surface": [
                    "rsrc/hala-robotics/Cargo.toml",
                    "rsrc/hala-robotics/src/lib.rs",
                    "rsrc/hala-robotics/src/foundation.rs",
                ],
                "asset_surface": [
                    "rsrc/hala-robotics/assets/robotics_kinematics_foundation_freeze.json",
                    "rsrc/hala-robotics/assets/robotics_kinematics_workspace_entry.json",
                    "rsrc/hala-robotics/freeze-stage/teaching_planar_2r.json",
                    "rsrc/hala-robotics/freeze-stage/dynamics_replay_3r.json",
                    "rsrc/hala-robotics/freeze-stage/sensor_mount_rp.json",
                    "rsrc/hala-robotics/templates/robotics_kinematics_teaching_template.json",
                    "rsrc/hala-robotics/templates/robotics_kinematics_sensor_loading_template.json",
                    "rsrc/hala-robotics/templates/robotics_kinematics_dynamics_replay_template.json",
                    "rsrc/hala-robotics/performance-profiles/foundation_frozen_cpu_baseline.json",
                    "rsrc/hala-robotics/performance-profiles/hardware_promotion_evaluation.json",
                    "rsrc/hala-robotics/bridge-plans/external_reference_exit.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "tests/test_robotics_kinematics_foundation.py",
                ],
            },
        },
        "simulate_blockdiagram_foundation": {
            **hala_blockdiagram_foundation_packet().to_dict(),
            "workspace_entry_id": simulate_workspace.entry_id,
            "source_docs": {
                "python_surface": [
                    "src/hala/simulate/foundation.py",
                    "src/hala/simulate/__init__.py",
                ],
                "native_surface": [
                    "csrc/include/hala_simulate.h",
                    "csrc/include/hala_simulate_blockdiag_freeze.h",
                    "csrc/legacy/simulate/hala_simulate_blockdiag_freeze.h",
                    "csrc/legacy/simulate/hala_simulate_blockdiag_freeze.c",
                    "csrc/legacy/simulate/test_hala_simulate_blockdiag_freeze.c",
                ],
                "asset_surface": [
                    "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_freeze.json",
                    "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_packet.json",
                    "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_workspace_entry.json",
                    "rsrc/hala-simulate/freeze-stage/blockdiagram_foundation_manifest.json",
                    "rsrc/hala-simulate/freeze-stage/blockdiagram_acceptance_evaluation.json",
                    "rsrc/hala-simulate/freeze-stage/blockdiagram_teaching_sample.json",
                    "rsrc/hala-simulate/freeze-stage/blockdiagram_research_sample.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "tests/test_simulate.py",
                ],
            },
        },
        "visualization_2d_foundation": {
            **visualization_packet.to_dict(),
            "workspace_entry_id": str(
                visualization_workspace_templates.get(
                    "workspace_entry_id",
                    "workspace_entry.visualization_2d_foundation",
                )
            ),
            "asset_paths": list(visualization_packet.asset_paths),
            "source_docs": {
                "python_surface": [
                    "src/hala/visualization/_foundation.py",
                    "src/hala/visualization/__init__.py",
                    "src/hala/visualization/visualization_assets.py",
                ],
                "asset_surface": [
                    "src/hala/visualization/assets/visualization_2d_foundation_freeze_manifest.json",
                    "src/hala/visualization/assets/visualization_2d_acceptance_gates.json",
                    "src/hala/visualization/assets/visualization_2d_acceptance_samples.json",
                    "src/hala/visualization/assets/visualization_2d_workspace_templates.json",
                ],
                "validation_surface": [
                    "tests/test_phase1_foundation.py",
                    "tests/test_hala_python.py",
                    "tests/test_visualization.py",
                ],
            },
        },
        "symbolic_foundation": {
            **hala_symbolic_foundation_packet().to_dict(),
            "asset_paths": [
                f"rsrc/hala-symbolic/{HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET}",
                f"rsrc/hala-symbolic/{HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET}",
                f"rsrc/hala-symbolic/{HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET}",
                f"rsrc/hala-symbolic/{HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET}",
                f"rsrc/hala-symbolic/{HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET}",
                f"rsrc/hala-symbolic/{HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET}",
                f"rsrc/hala-symbolic/{HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET}",
                f"rsrc/hala-symbolic/{HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET}",
            ],
            "source_docs": {
                "python_surface": [
                    "src/hala/symbolic/__init__.py",
                    "src/hala/symbolic/_foundation.py",
                    "src/hala/symbolic/assets.py",
                ],
                "native_surface": [
                    "csrc/symbolic/hala_symbolic_expr.h",
                    "csrc/symbolic/hala_symbolic_expr.c",
                    "csrc/symbolic/hala_symbolic_foundation.c",
                ],
                "asset_surface": [
                    f"rsrc/hala-symbolic/{HALA_SYMBOLIC_FOUNDATION_PACKET_ASSET}",
                    f"rsrc/hala-symbolic/{HALA_SYMBOLIC_WORKSPACE_ENTRY_ASSET}",
                    f"rsrc/hala-symbolic/{HALA_SYMBOLIC_RESULT_OBJECT_PACKAGE_ASSET}",
                    f"rsrc/hala-symbolic/{HALA_SYMBOLIC_RULE_REWRITE_CACHE_ASSET}",
                    f"rsrc/hala-symbolic/{HALA_SYMBOLIC_HYBRID_SAMPLE_ASSET}",
                    f"rsrc/hala-symbolic/{HALA_SYMBOLIC_TEACHING_SAMPLE_ASSET}",
                    f"rsrc/hala-symbolic/{HALA_SYMBOLIC_RESEARCH_SAMPLE_ASSET}",
                    f"rsrc/hala-symbolic/{HALA_SYMBOLIC_HARDWARE_PROFILE_ASSET}",
                ],
                "validation_surface": [
                    "CMakeLists.txt",
                    "tests/test_symbolic.py",
                    "csrc/tests/test_symbolic_expr.c",
                    "csrc/tests/test_symbolic_foundation.c",
                ],
            },
        },
        "native_backends": native_backends,
        "diagnostics": [_plain_value(item) for item in diagnostics],
    }
    manifest["project_engineering_space"] = build_project_engineering_space_manifest(manifest)
    manifest["data_directory_database"] = build_data_directory_database_manifest(manifest)
    manifest["publish_offline_delivery"] = build_publish_offline_delivery_entry()
    manifest["master_application_integration"] = build_master_application_integration_entry(
        manifest
    )
    return manifest


def foundation_manifest() -> Dict[str, Any]:
    # The cached manifest is assembled from immutable/frozen packet data.
    # Returning a shallow shell copy avoids multi-second deep-copy overhead
    # during contract replays while still preventing top-level replacement.
    return copy.copy(_cached_foundation_manifest())


__all__ = [
    "BatchLayout",
    "DenseDescriptor",
    "DeviceBufferHandle",
    "DeviceKind",
    "DiagnosticRecord",
    "DiagnosticSeverity",
    "NativeDeviceBuffer",
    "SparseDescriptor",
    "StorageOrder",
    "ViewDescriptor",
    "create_native_device_buffer",
    "create_native_device_buffer_from_array",
    "create_dense_array_from_device_buffer",
    "native_device_buffer_to_array",
    "describe_batch_layout",
    "describe_dense",
    "describe_device_buffer",
    "describe_sparse",
    "describe_view",
    "foundation_manifest",
]
