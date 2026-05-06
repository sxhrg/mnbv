"""Shared runtime contracts mirrored on the Python surface."""

from __future__ import annotations

import os
import threading
import time
from dataclasses import dataclass, field, replace
from enum import Enum, IntEnum
from itertools import count
from typing import Any, Callable, Dict, Generic, Mapping, MutableMapping, Optional, Sequence, TypeVar, Union


ABI_REQUIRED_ALIGNMENT = 64
ABI_HANDLE_MAGIC = 0x48614C61
_OBJECT_COUNTER = count(1)
T = TypeVar("T")


class ErrorCategory(str, Enum):
    INVALID_INPUT = "invalid_input"
    RESOURCE = "resource"
    EXECUTION = "execution"
    INTERNAL = "internal"


class ErrorCode(IntEnum):
    INVALID_ARGUMENT = 1000
    INVALID_STATE = 1001
    UNSUPPORTED_OPERATION = 1002
    OUT_OF_MEMORY = 2000
    UNSUPPORTED_ALIGNMENT = 2001
    CANCELLED = 3000
    RUNTIME_FAULT = 3001
    INTERNAL = 9000

    @property
    def category(self) -> ErrorCategory:
        if self in (
            ErrorCode.INVALID_ARGUMENT,
            ErrorCode.INVALID_STATE,
            ErrorCode.UNSUPPORTED_OPERATION,
        ):
            return ErrorCategory.INVALID_INPUT
        if self in (ErrorCode.OUT_OF_MEMORY, ErrorCode.UNSUPPORTED_ALIGNMENT):
            return ErrorCategory.RESOURCE
        if self in (ErrorCode.CANCELLED, ErrorCode.RUNTIME_FAULT):
            return ErrorCategory.EXECUTION
        return ErrorCategory.INTERNAL

    def as_u16(self) -> int:
        return int(self)


class RuntimeError(Exception):
    """Structured runtime exception aligned with ``hala_runtime::RuntimeError``."""

    def __init__(
        self,
        code: Union[ErrorCode, int],
        message: str,
        *,
        context: Optional[Mapping[str, str]] = None,
        cause: Optional[BaseException] = None,
    ) -> None:
        self._code = ErrorCode(code)
        self._message = str(message)
        self._context = {str(key): str(value) for key, value in dict(context or {}).items()}
        self._cause = cause
        super().__init__(self.__str__())
        if cause is not None:
            self.__cause__ = cause

    @property
    def code(self) -> ErrorCode:
        return self._code

    @property
    def category(self) -> ErrorCategory:
        return self._code.category

    @property
    def message(self) -> str:
        return self._message

    @property
    def context(self) -> Dict[str, str]:
        return dict(self._context)

    @property
    def cause(self) -> Optional[BaseException]:
        return self._cause

    def with_context(self, key: str, value: Any) -> "RuntimeError":
        updated = dict(self._context)
        updated[str(key)] = str(value)
        return RuntimeError(self._code, self._message, context=updated, cause=self._cause)

    def with_cause(self, cause: BaseException) -> "RuntimeError":
        return RuntimeError(self._code, self._message, context=self._context, cause=cause)

    def __str__(self) -> str:
        text = f"{self._code.as_u16()} ({self._code.name}): {self._message}"
        if self._context:
            details = ", ".join(f"{key}={value}" for key, value in self._context.items())
            text = f"{text} [{details}]"
        return text


def normalize_exception(payload: BaseException) -> RuntimeError:
    message = str(payload) or payload.__class__.__name__
    return RuntimeError(
        ErrorCode.RUNTIME_FAULT,
        f"panic normalized at execution boundary: {message}",
        context={"boundary": "execution"},
        cause=payload,
    )


@dataclass(frozen=True)
class AllocRequest:
    size: int
    align: int
    zeroed_requested: bool = False

    def __post_init__(self) -> None:
        if int(self.size) <= 0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "allocation size must be greater than zero",
                context={"size": str(self.size)},
            )
        if int(self.align) <= 0 or int(self.align) & (int(self.align) - 1):
            raise RuntimeError(
                ErrorCode.UNSUPPORTED_ALIGNMENT,
                "alignment must be a non-zero power of two",
                context={"align": str(self.align)},
            )
        if int(self.align) != ABI_REQUIRED_ALIGNMENT:
            raise RuntimeError(
                ErrorCode.UNSUPPORTED_ALIGNMENT,
                "alignment must match the Phase 1 ABI requirement",
                context={"align": str(self.align), "required_align": str(ABI_REQUIRED_ALIGNMENT)},
            )

    @classmethod
    def zeroed(cls, size: int, align: int) -> "AllocRequest":
        return cls(size=size, align=align, zeroed_requested=True)


class AllocationOwnership(str, Enum):
    OWNED = "owned"
    BORROWED = "borrowed"


@dataclass
class Allocation:
    size: int
    align: int
    ownership: AllocationOwnership
    buffer: Optional[bytearray] = None

    @classmethod
    def new_owned(cls, size: int, align: int, buffer: Optional[bytearray] = None) -> "Allocation":
        return cls(size=int(size), align=int(align), ownership=AllocationOwnership.OWNED, buffer=buffer)

    @classmethod
    def new_borrowed(
        cls,
        size: int,
        align: int,
        buffer: Optional[bytearray] = None,
    ) -> "Allocation":
        return cls(size=int(size), align=int(align), ownership=AllocationOwnership.BORROWED, buffer=buffer)


class Allocator:
    def allocate(self, request: AllocRequest) -> Allocation:
        raise NotImplementedError

    def allocate_zeroed(self, request: AllocRequest) -> Allocation:
        raise NotImplementedError

    def reallocate(self, allocation: Allocation, new_size: int) -> None:
        raise NotImplementedError

    def deallocate(self, allocation: Allocation) -> None:
        raise NotImplementedError


class SystemAllocator(Allocator):
    """Contract mirror for the native system allocator."""

    def allocate(self, request: AllocRequest) -> Allocation:
        return Allocation.new_owned(request.size, request.align, bytearray(request.size))

    def allocate_zeroed(self, request: AllocRequest) -> Allocation:
        normalized = request if request.zeroed_requested else AllocRequest.zeroed(request.size, request.align)
        return Allocation.new_owned(normalized.size, normalized.align, bytearray(normalized.size))

    def reallocate(self, allocation: Allocation, new_size: int) -> None:
        if allocation.ownership != AllocationOwnership.OWNED:
            raise RuntimeError(ErrorCode.INVALID_STATE, "cannot reallocate borrowed allocation")
        if int(new_size) <= 0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "reallocation size must be greater than zero",
                context={"new_size": str(new_size)},
            )
        old = allocation.buffer if allocation.buffer is not None else bytearray()
        resized = bytearray(int(new_size))
        copy_size = min(len(old), int(new_size))
        resized[:copy_size] = old[:copy_size]
        allocation.buffer = resized
        allocation.size = int(new_size)

    def deallocate(self, allocation: Allocation) -> None:
        if allocation.ownership != AllocationOwnership.OWNED:
            raise RuntimeError(ErrorCode.INVALID_STATE, "cannot deallocate borrowed allocation")
        allocation.buffer = None


class DeviceMemoryType(str, Enum):
    HOST = "host"
    PINNED = "pinned"
    DEVICE = "device"
    MANAGED = "managed"
    STAGING = "staging"


@dataclass(frozen=True)
class PagePoolConfig:
    page_size: int = 2 * 1024 * 1024
    max_pages: int = 256
    initial_pages: int = 0
    use_large_pages: bool = False
    zero_on_alloc: bool = False

    def __post_init__(self) -> None:
        if int(self.page_size) <= 0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "page size must be greater than zero",
                context={"component": "memory", "asset": "page_pool"},
            )

    @classmethod
    def from_native(cls, native: Any) -> "PagePoolConfig":
        return cls(
            page_size=int(native.page_size),
            max_pages=int(native.max_pages),
            initial_pages=int(native.initial_pages),
            use_large_pages=bool(native.use_large_pages),
            zero_on_alloc=bool(native.zero_on_alloc),
        )

    def to_dict(self) -> Dict[str, Any]:
        return {
            "page_size": int(self.page_size),
            "max_pages": int(self.max_pages),
            "initial_pages": int(self.initial_pages),
            "use_large_pages": bool(self.use_large_pages),
            "zero_on_alloc": bool(self.zero_on_alloc),
        }
        if int(self.max_pages) < 0 or int(self.initial_pages) < 0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "page counts must be non-negative",
                context={"component": "memory", "asset": "page_pool"},
            )
        if int(self.max_pages) > 0 and int(self.initial_pages) > int(self.max_pages):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "initial page count must not exceed max pages",
                context={
                    "component": "memory",
                    "asset": "page_pool",
                    "initial_pages": str(self.initial_pages),
                    "max_pages": str(self.max_pages),
                },
            )


@dataclass(frozen=True)
class PagePoolStats:
    page_size: int
    total_pages: int
    active_pages: int
    cached_pages: int

    def __post_init__(self) -> None:
        if int(self.page_size) <= 0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "page size must be greater than zero",
                context={"component": "memory", "asset": "page_pool"},
            )
        if min(int(self.total_pages), int(self.active_pages), int(self.cached_pages)) < 0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "page counts must be non-negative",
                context={"component": "memory", "asset": "page_pool"},
            )
        if int(self.active_pages) + int(self.cached_pages) > int(self.total_pages):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "active plus cached pages must not exceed total pages",
                context={
                    "component": "memory",
                    "asset": "page_pool",
                    "total_pages": str(self.total_pages),
                    "active_pages": str(self.active_pages),
                    "cached_pages": str(self.cached_pages),
                },
            )

    @property
    def total_bytes(self) -> int:
        return int(self.page_size) * int(self.total_pages)

    @property
    def active_bytes(self) -> int:
        return int(self.page_size) * int(self.active_pages)


@dataclass(frozen=True)
class ObjectPoolConfig:
    object_size: int
    alignment: int = ABI_REQUIRED_ALIGNMENT
    slab_capacity: int = 256
    max_slabs: int = 0
    zero_on_alloc: bool = False
    name: str = "topic03.object_pool"

    def __post_init__(self) -> None:
        if int(self.object_size) <= 0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "object size must be greater than zero",
                context={"component": "memory", "asset": "object_pool"},
            )

    @classmethod
    def from_native(cls, native: Any) -> "ObjectPoolConfig":
        name = native.name.decode("utf-8") if getattr(native, "name", None) else ""
        return cls(
            object_size=int(native.object_size),
            alignment=int(native.alignment),
            slab_capacity=int(native.slab_capacity),
            max_slabs=int(native.max_slabs),
            zero_on_alloc=bool(native.zero_on_alloc),
            name=name,
        )

    def to_dict(self) -> Dict[str, Any]:
        return {
            "object_size": int(self.object_size),
            "alignment": int(self.alignment),
            "slab_capacity": int(self.slab_capacity),
            "max_slabs": int(self.max_slabs),
            "zero_on_alloc": bool(self.zero_on_alloc),
            "name": self.name,
        }
        if int(self.alignment) <= 0 or int(self.alignment) & (int(self.alignment) - 1):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "alignment must be a non-zero power of two",
                context={"component": "memory", "asset": "object_pool", "alignment": str(self.alignment)},
            )
        if int(self.slab_capacity) <= 0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "slab capacity must be greater than zero",
                context={"component": "memory", "asset": "object_pool"},
            )
        if int(self.max_slabs) < 0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "max slabs must be non-negative",
                context={"component": "memory", "asset": "object_pool"},
            )
        if not self.name.strip():
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "object pool name must not be empty",
                context={"component": "memory", "asset": "object_pool"},
            )


@dataclass(frozen=True)
class ObjectPoolStats:
    name: str
    object_size: int
    total_objects: int
    active_objects: int

    def __post_init__(self) -> None:
        if not self.name.strip():
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "object pool stats name must not be empty",
                context={"component": "memory", "asset": "object_pool"},
            )
        if int(self.object_size) <= 0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "object size must be greater than zero",
                context={"component": "memory", "asset": "object_pool"},
            )
        if min(int(self.total_objects), int(self.active_objects)) < 0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "object counts must be non-negative",
                context={"component": "memory", "asset": "object_pool"},
            )
        if int(self.active_objects) > int(self.total_objects):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "active objects must not exceed total objects",
                context={
                    "component": "memory",
                    "asset": "object_pool",
                    "total_objects": str(self.total_objects),
                    "active_objects": str(self.active_objects),
                },
            )

    @property
    def total_bytes(self) -> int:
        return int(self.object_size) * int(self.total_objects)

    @property
    def active_bytes(self) -> int:
        return int(self.object_size) * int(self.active_objects)

    @property
    def utilization(self) -> float:
        return 0.0 if int(self.total_objects) == 0 else int(self.active_objects) / int(self.total_objects)


@dataclass(frozen=True)
class DeviceLeaseRecord:
    lease_id: int
    size: int
    mem_type: DeviceMemoryType
    device_id: int
    acquire_time_us: int
    active: bool = True

    def __post_init__(self) -> None:
        if int(self.size) <= 0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "lease size must be greater than zero",
                context={"component": "memory", "asset": "device_lease"},
            )

    @classmethod
    def from_native(cls, native: Any) -> "DeviceLeaseRecord":
        raw_mem_type = int(native.mem_type)
        mem_type = {
            0: DeviceMemoryType.HOST,
            1: DeviceMemoryType.PINNED,
            2: DeviceMemoryType.DEVICE,
            3: DeviceMemoryType.MANAGED,
            4: DeviceMemoryType.STAGING,
        }.get(raw_mem_type, DeviceMemoryType.HOST)
        return cls(
            lease_id=int(native.lease_id),
            size=int(native.size),
            mem_type=mem_type,
            device_id=int(native.device_id),
            acquire_time_us=int(native.acquire_time),
            active=bool(native.is_active),
        )

    def to_dict(self) -> Dict[str, Any]:
        return {
            "lease_id": int(self.lease_id),
            "size": int(self.size),
            "mem_type": self.mem_type.value,
            "device_id": int(self.device_id),
            "acquire_time_us": int(self.acquire_time_us),
            "active": bool(self.active),
        }
        if self.active and int(self.lease_id) <= 0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "active leases must use a non-zero lease id",
                context={"component": "memory", "asset": "device_lease", "lease_id": str(self.lease_id)},
            )


@dataclass(frozen=True)
class LeakRecord:
    size: int
    file: str
    line: int
    func: str
    timestamp_us: int
    thread_id: int
    pointer_label: Optional[str] = None

    def __post_init__(self) -> None:
        if int(self.size) <= 0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "leak record size must be greater than zero",
                context={"component": "memory", "asset": "leak_tracker"},
            )
        if not self.file.strip() or not self.func.strip():
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "leak record must include file and function",
                context={"component": "memory", "asset": "leak_tracker"},
            )

    @classmethod
    def from_native(cls, native: Any) -> "LeakRecord":
        file = native.file.decode("utf-8") if isinstance(native.file, (bytes, bytearray)) else str(native.file)
        func = native.func.decode("utf-8") if isinstance(native.func, (bytes, bytearray)) else str(native.func)
        return cls(
            size=int(native.size),
            file=file,
            line=int(native.line),
            func=func,
            timestamp_us=int(native.timestamp_us),
            thread_id=int(native.thread_id),
            pointer_label=hex(int(native.ptr)) if getattr(native, "ptr", None) is not None else None,
        )

    def to_dict(self) -> Dict[str, Any]:
        return {
            "size": int(self.size),
            "file": self.file,
            "line": int(self.line),
            "func": self.func,
            "timestamp_us": int(self.timestamp_us),
            "thread_id": int(self.thread_id),
            "pointer_label": self.pointer_label,
        }


@dataclass(frozen=True)
class AllocatorStats:
    alloc_count: int
    free_count: int
    bytes_allocated: int
    peak_bytes: int
    source: str = "native"

    def __post_init__(self) -> None:
        integer_fields = (
            self.alloc_count,
            self.free_count,
            self.bytes_allocated,
            self.peak_bytes,
        )
        if any(int(value) < 0 for value in integer_fields):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "allocator stats integer fields must be non-negative",
                context={"component": "memory", "asset": "allocator_stats"},
            )
        if int(self.free_count) > int(self.alloc_count):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "allocator stats free count cannot exceed alloc count",
                context={"component": "memory", "asset": "allocator_stats"},
            )
        if int(self.bytes_allocated) > int(self.peak_bytes):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "allocator stats live bytes cannot exceed peak bytes",
                context={"component": "memory", "asset": "allocator_stats"},
            )

    @property
    def outstanding_allocations(self) -> int:
        return int(self.alloc_count) - int(self.free_count)

    @classmethod
    def empty(cls, *, source: str = "unavailable") -> "AllocatorStats":
        return cls(
            alloc_count=0,
            free_count=0,
            bytes_allocated=0,
            peak_bytes=0,
            source=source,
        )

    @classmethod
    def from_native(cls, native: Any, *, source: str = "native") -> "AllocatorStats":
        return cls(
            alloc_count=int(native.alloc_count),
            free_count=int(native.free_count),
            bytes_allocated=int(native.bytes_allocated),
            peak_bytes=int(native.peak_bytes),
            source=source,
        )

    def to_dict(self) -> Dict[str, Any]:
        return {
            "alloc_count": int(self.alloc_count),
            "free_count": int(self.free_count),
            "bytes_allocated": int(self.bytes_allocated),
            "peak_bytes": int(self.peak_bytes),
            "outstanding_allocations": int(self.outstanding_allocations),
            "source": self.source,
        }


@dataclass(frozen=True)
class PoolSnapshot:
    block_count: int
    block_size: int
    total_alloc: int
    total_used: int
    largest_block_size: int
    head_present: bool
    source: str = "native"

    def __post_init__(self) -> None:
        integer_fields = (
            self.block_count,
            self.block_size,
            self.total_alloc,
            self.total_used,
            self.largest_block_size,
        )
        if any(int(value) < 0 for value in integer_fields):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "pool snapshot integer fields must be non-negative",
                context={"component": "memory", "asset": "pool_snapshot"},
            )
        if int(self.total_used) > int(self.total_alloc):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "pool snapshot used bytes cannot exceed total allocated bytes",
                context={"component": "memory", "asset": "pool_snapshot"},
            )

    @classmethod
    def empty(cls, *, source: str = "unavailable") -> "PoolSnapshot":
        return cls(
            block_count=0,
            block_size=0,
            total_alloc=0,
            total_used=0,
            largest_block_size=0,
            head_present=False,
            source=source,
        )

    def to_dict(self) -> Dict[str, Any]:
        return {
            "block_count": int(self.block_count),
            "block_size": int(self.block_size),
            "total_alloc": int(self.total_alloc),
            "total_used": int(self.total_used),
            "largest_block_size": int(self.largest_block_size),
            "head_present": bool(self.head_present),
            "source": self.source,
        }


@dataclass(frozen=True)
class ArenaSnapshot:
    block_count: int
    block_size: int
    total_alloc: int
    total_used: int
    largest_block_size: int
    head_present: bool
    source: str = "native"

    def __post_init__(self) -> None:
        integer_fields = (
            self.block_count,
            self.block_size,
            self.total_alloc,
            self.total_used,
            self.largest_block_size,
        )
        if any(int(value) < 0 for value in integer_fields):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "arena snapshot integer fields must be non-negative",
                context={"component": "memory", "asset": "arena_snapshot"},
            )
        if int(self.total_used) > int(self.total_alloc):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "arena snapshot used bytes cannot exceed total allocated bytes",
                context={"component": "memory", "asset": "arena_snapshot"},
            )

    @classmethod
    def empty(cls, *, source: str = "unavailable") -> "ArenaSnapshot":
        return cls(
            block_count=0,
            block_size=0,
            total_alloc=0,
            total_used=0,
            largest_block_size=0,
            head_present=False,
            source=source,
        )

    def to_dict(self) -> Dict[str, Any]:
        return {
            "block_count": int(self.block_count),
            "block_size": int(self.block_size),
            "total_alloc": int(self.total_alloc),
            "total_used": int(self.total_used),
            "largest_block_size": int(self.largest_block_size),
            "head_present": bool(self.head_present),
            "source": self.source,
        }


@dataclass(frozen=True)
class FragmentationStats:
    page_pool_total_pages: int
    page_pool_active_pages: int
    page_pool_cached_pages: int
    page_pool_total_bytes: int
    obj_pool_count: int
    obj_pool_total_objects: int
    obj_pool_active_objects: int
    obj_pool_total_bytes: int
    obj_pool_utilization: float
    lease_active_count: int
    lease_total_bytes: int
    leak_count: int
    leak_bytes: int
    global_alloc_count: int
    global_free_count: int
    global_bytes_current: int
    global_peak_bytes: int
    fragmentation_ratio: float
    source: str = "native"

    def __post_init__(self) -> None:
        integer_fields = (
            self.page_pool_total_pages,
            self.page_pool_active_pages,
            self.page_pool_cached_pages,
            self.page_pool_total_bytes,
            self.obj_pool_count,
            self.obj_pool_total_objects,
            self.obj_pool_active_objects,
            self.obj_pool_total_bytes,
            self.lease_active_count,
            self.lease_total_bytes,
            self.leak_count,
            self.leak_bytes,
            self.global_alloc_count,
            self.global_free_count,
            self.global_bytes_current,
            self.global_peak_bytes,
        )
        if any(int(value) < 0 for value in integer_fields):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "fragmentation stats integer fields must be non-negative",
                context={"component": "memory", "asset": "fragmentation_stats"},
            )
        if int(self.page_pool_active_pages) + int(self.page_pool_cached_pages) > int(self.page_pool_total_pages):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "page pool counts are inconsistent",
                context={"component": "memory", "asset": "fragmentation_stats"},
            )
        if int(self.obj_pool_active_objects) > int(self.obj_pool_total_objects):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "object pool counts are inconsistent",
                context={"component": "memory", "asset": "fragmentation_stats"},
            )
        if not 0.0 <= float(self.obj_pool_utilization) <= 1.0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "object pool utilization must stay within [0, 1]",
                context={"component": "memory", "asset": "fragmentation_stats"},
            )
        if not 0.0 <= float(self.fragmentation_ratio) <= 1.0:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "fragmentation ratio must stay within [0, 1]",
                context={"component": "memory", "asset": "fragmentation_stats"},
            )

    @classmethod
    def empty(cls, *, source: str = "unavailable") -> "FragmentationStats":
        return cls.from_components(
            global_alloc_count=0,
            global_free_count=0,
            global_bytes_current=0,
            global_peak_bytes=0,
            source=source,
        )

    @classmethod
    def from_native(cls, native: Any, *, source: str = "native") -> "FragmentationStats":
        return cls(
            page_pool_total_pages=int(native.page_pool_total_pages),
            page_pool_active_pages=int(native.page_pool_active_pages),
            page_pool_cached_pages=int(native.page_pool_cached_pages),
            page_pool_total_bytes=int(native.page_pool_total_bytes),
            obj_pool_count=int(native.obj_pool_count),
            obj_pool_total_objects=int(native.obj_pool_total_objects),
            obj_pool_active_objects=int(native.obj_pool_active_objects),
            obj_pool_total_bytes=int(native.obj_pool_total_bytes),
            obj_pool_utilization=float(native.obj_pool_utilization),
            lease_active_count=int(native.lease_active_count),
            lease_total_bytes=int(native.lease_total_bytes),
            leak_count=int(native.leak_count),
            leak_bytes=int(native.leak_bytes),
            global_alloc_count=int(native.global_alloc_count),
            global_free_count=int(native.global_free_count),
            global_bytes_current=int(native.global_bytes_current),
            global_peak_bytes=int(native.global_peak_bytes),
            fragmentation_ratio=float(native.fragmentation_ratio),
            source=source,
        )

    @classmethod
    def from_components(
        cls,
        *,
        page_pool: Optional[PagePoolStats] = None,
        object_pools: Sequence[ObjectPoolStats] = (),
        leases: Sequence[DeviceLeaseRecord] = (),
        leaks: Sequence[LeakRecord] = (),
        global_alloc_count: int = 0,
        global_free_count: int = 0,
        global_bytes_current: int = 0,
        global_peak_bytes: int = 0,
        source: str = "computed",
    ) -> "FragmentationStats":
        page_total_bytes = 0 if page_pool is None else page_pool.total_bytes
        page_active_bytes = 0 if page_pool is None else page_pool.active_bytes
        obj_total_objects = sum(int(pool.total_objects) for pool in object_pools)
        obj_active_objects = sum(int(pool.active_objects) for pool in object_pools)
        obj_total_bytes = sum(pool.total_bytes for pool in object_pools)
        obj_active_bytes = sum(pool.active_bytes for pool in object_pools)
        active_leases = [lease for lease in leases if lease.active]
        lease_total_bytes = sum(int(lease.size) for lease in active_leases)
        leak_bytes = sum(int(leak.size) for leak in leaks)
        total_capacity_bytes = int(page_total_bytes) + int(obj_total_bytes)
        stranded_bytes = (int(page_total_bytes) - int(page_active_bytes)) + (int(obj_total_bytes) - int(obj_active_bytes))
        fragmentation_ratio = 0.0 if total_capacity_bytes == 0 else stranded_bytes / total_capacity_bytes
        obj_utilization = 0.0 if obj_total_objects == 0 else obj_active_objects / obj_total_objects
        return cls(
            page_pool_total_pages=0 if page_pool is None else int(page_pool.total_pages),
            page_pool_active_pages=0 if page_pool is None else int(page_pool.active_pages),
            page_pool_cached_pages=0 if page_pool is None else int(page_pool.cached_pages),
            page_pool_total_bytes=int(page_total_bytes),
            obj_pool_count=len(object_pools),
            obj_pool_total_objects=obj_total_objects,
            obj_pool_active_objects=obj_active_objects,
            obj_pool_total_bytes=obj_total_bytes,
            obj_pool_utilization=obj_utilization,
            lease_active_count=len(active_leases),
            lease_total_bytes=lease_total_bytes,
            leak_count=len(leaks),
            leak_bytes=leak_bytes,
            global_alloc_count=int(global_alloc_count),
            global_free_count=int(global_free_count),
            global_bytes_current=int(global_bytes_current),
            global_peak_bytes=int(global_peak_bytes),
            fragmentation_ratio=fragmentation_ratio,
            source=source,
        )

    def to_dict(self) -> Dict[str, Any]:
        return {
            "page_pool_total_pages": int(self.page_pool_total_pages),
            "page_pool_active_pages": int(self.page_pool_active_pages),
            "page_pool_cached_pages": int(self.page_pool_cached_pages),
            "page_pool_total_bytes": int(self.page_pool_total_bytes),
            "obj_pool_count": int(self.obj_pool_count),
            "obj_pool_total_objects": int(self.obj_pool_total_objects),
            "obj_pool_active_objects": int(self.obj_pool_active_objects),
            "obj_pool_total_bytes": int(self.obj_pool_total_bytes),
            "obj_pool_utilization": float(self.obj_pool_utilization),
            "lease_active_count": int(self.lease_active_count),
            "lease_total_bytes": int(self.lease_total_bytes),
            "leak_count": int(self.leak_count),
            "leak_bytes": int(self.leak_bytes),
            "global_alloc_count": int(self.global_alloc_count),
            "global_free_count": int(self.global_free_count),
            "global_bytes_current": int(self.global_bytes_current),
            "global_peak_bytes": int(self.global_peak_bytes),
            "fragmentation_ratio": float(self.fragmentation_ratio),
            "source": self.source,
        }


class WarningLevel(IntEnum):
    INFO = 0
    LOW = 1
    MEDIUM = 2
    HIGH = 3
    CRITICAL = 4


@dataclass(frozen=True)
class WarningEntry:
    level: WarningLevel
    domain: str
    code: int
    message: str
    file: str
    line: int
    timestamp_us: int

    def __post_init__(self) -> None:
        if not self.domain.strip() or not self.message.strip() or not self.file.strip():
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "warning entry must include domain, message, and file",
                context={"component": "diagnostics"},
            )


@dataclass(frozen=True)
class WarningSetSnapshot:
    entries: tuple[WarningEntry, ...]
    total_count: int
    overflow_count: int
    min_level: WarningLevel = WarningLevel.INFO

    def __post_init__(self) -> None:
        if len(self.entries) > 64:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "warning snapshot cannot exceed ring capacity",
                context={"component": "diagnostics", "capacity": "64"},
            )
        if int(self.total_count) < len(self.entries):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "total warning count must cover stored entries",
                context={"component": "diagnostics"},
            )

    @property
    def stored_count(self) -> int:
        return len(self.entries)

    def warnings_by_level(self) -> tuple[int, int, int, int, int]:
        counts = [0, 0, 0, 0, 0]
        for entry in self.entries:
            counts[int(entry.level)] += 1
        return tuple(counts)

    def warning_count(self, level: WarningLevel) -> int:
        return self.warnings_by_level()[int(level)]


@dataclass(frozen=True)
class CrashEvidence:
    thread_id: int
    timestamp_us: int
    trigger_message: str
    stack_frames: tuple[int, ...]
    memory: FragmentationStats
    last_error_domain: str = "core"
    last_error_code: Optional[ErrorCode] = None
    last_error_message: str = ""

    def __post_init__(self) -> None:
        if not self.trigger_message.strip():
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "crash evidence requires a trigger message",
                context={"component": "diagnostics"},
            )
        if len(self.stack_frames) > 64:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "crash evidence stack exceeds maximum captured frames",
                context={"component": "diagnostics", "capacity": "64"},
            )

    @property
    def stack_depth(self) -> int:
        return len(self.stack_frames)


@dataclass(frozen=True)
class DiagnosticSnapshot:
    timestamp_us: int
    memory: FragmentationStats
    active_context_count: int
    total_contexts_created: int
    total_warnings: int
    warnings_by_level_counts: tuple[int, int, int, int, int]
    active_cancel_tokens: int
    cancelled_count: int
    uptime_us: int
    cpu_features: int

    def __post_init__(self) -> None:
        integer_fields = (
            self.timestamp_us,
            self.active_context_count,
            self.total_contexts_created,
            self.total_warnings,
            self.active_cancel_tokens,
            self.cancelled_count,
            self.uptime_us,
            self.cpu_features,
        )
        if any(int(value) < 0 for value in integer_fields):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "diagnostic snapshot counters must be non-negative",
                context={"component": "diagnostics"},
            )
        if len(self.warnings_by_level_counts) != 5:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "diagnostic snapshot must keep five warning-level counters",
                context={"component": "diagnostics"},
            )

    def warning_count(self, level: WarningLevel) -> int:
        return int(self.warnings_by_level_counts[int(level)])


@dataclass(frozen=True)
class MemoryPoolFoundationPacket:
    packet: str
    stage: str
    version_tag: str
    version_semantics: str
    workspace_entry_id: str
    plan_reference: str
    asset_paths: tuple[str, ...]
    formal_objects: tuple[str, ...]
    template_assets: tuple[str, ...]
    acceptance_cases: tuple[str, ...]
    route_contracts: tuple[str, ...]
    public_sample_packages: tuple[str, ...]

    def to_dict(self) -> Dict[str, Any]:
        return {
            "packet": self.packet,
            "stage": self.stage,
            "version_tag": self.version_tag,
            "version_semantics": self.version_semantics,
            "workspace_entry_id": self.workspace_entry_id,
            "plan_reference": self.plan_reference,
            "asset_paths": list(self.asset_paths),
            "formal_objects": list(self.formal_objects),
            "template_assets": list(self.template_assets),
            "acceptance_cases": list(self.acceptance_cases),
            "route_contracts": list(self.route_contracts),
            "public_sample_packages": list(self.public_sample_packages),
        }


class HandleOwnership(IntEnum):
    OWNED = 0
    BORROWED = 1
    SHARED = 2


class HandleTypeTag(IntEnum):
    INVALID = 0x0000
    CONTEXT = 0x0001
    ERROR = 0x0002
    CANCEL = 0x0003
    WARNINGS = 0x0004
    POOL = 0x0005
    ARRAY = 0x0100
    SPARSE_MATRIX = 0x0101
    GRAPH = 0x0102
    MESH = 0x0103
    LINALG_RESULT = 0x0200
    ODE_SYSTEM = 0x0201
    OPTIM_PROBLEM = 0x0202
    FFT_PLAN = 0x0203
    FILE_READER = 0x0300
    FILE_WRITER = 0x0301
    CODEC = 0x0302
    DEVICE = 0x0400
    STREAM = 0x0401
    KERNEL = 0x0402
    PLUGIN = 0x0500
    USER = 0x0F00


@dataclass(frozen=True)
class AbiInfoSnapshot:
    magic: int
    abi_version: int
    struct_size: int
    build_id: str
    compiler: str
    pointer_size: int
    alignment: int

    @classmethod
    def from_native(cls, native: Any) -> "AbiInfoSnapshot":
        build_id = native.build_id.decode("utf-8") if getattr(native, "build_id", None) else ""
        compiler = native.compiler.decode("utf-8") if getattr(native, "compiler", None) else ""
        return cls(
            magic=int(native.magic),
            abi_version=int(native.abi_version),
            struct_size=int(native.struct_size),
            build_id=build_id,
            compiler=compiler,
            pointer_size=int(native.pointer_size),
            alignment=int(native.alignment),
        )

    def has_valid_magic(self) -> bool:
        return self.magic == ABI_HANDLE_MAGIC


@dataclass(frozen=True)
class HandleSnapshot:
    magic: int
    type_tag: int
    ownership: HandleOwnership
    flags: int
    generation: int
    pointer_label: str
    has_ref_count: bool

    @classmethod
    def from_native(cls, native: Any) -> "HandleSnapshot":
        pointer_value = int(getattr(native, "ptr", 0) or 0)
        return cls(
            magic=int(native.magic),
            type_tag=int(native.type_tag),
            ownership=HandleOwnership(int(native.ownership)),
            flags=int(native.flags),
            generation=int(native.generation),
            pointer_label=f"0x{pointer_value:016x}",
            has_ref_count=bool(getattr(native, "ref_count", None)),
        )

    def has_valid_magic(self) -> bool:
        return self.magic == ABI_HANDLE_MAGIC


@dataclass(frozen=True)
class FfiTypeDescriptor:
    type_id: int
    size: int
    alignment: int
    name: str
    c_type: str
    rust_type: str
    python_type: str

    @classmethod
    def from_native(cls, native: Any) -> "FfiTypeDescriptor":
        return cls(
            type_id=int(getattr(native, "type", 0)),
            size=int(native.size),
            alignment=int(native.alignment),
            name=native.name.decode("utf-8") if getattr(native, "name", None) else "",
            c_type=native.c_type.decode("utf-8") if getattr(native, "c_type", None) else "",
            rust_type=native.rust_type.decode("utf-8") if getattr(native, "rust_type", None) else "",
            python_type=native.python_type.decode("utf-8") if getattr(native, "python_type", None) else "",
        )


@dataclass(frozen=True)
class PluginDescriptorSnapshot:
    plugin_name: str
    plugin_version: str
    abi_info: AbiInfoSnapshot
    has_init: bool
    has_shutdown: bool

    @classmethod
    def from_native(cls, native: Any) -> "PluginDescriptorSnapshot":
        abi_ptr = getattr(native, "abi_info", None)
        if abi_ptr:
            abi_info = AbiInfoSnapshot.from_native(abi_ptr.contents)
        else:
            abi_info = AbiInfoSnapshot(
                magic=ABI_HANDLE_MAGIC,
                abi_version=0,
                struct_size=0,
                build_id="unavailable",
                compiler="unavailable",
                pointer_size=0,
                alignment=ABI_REQUIRED_ALIGNMENT,
            )
        return cls(
            plugin_name=native.plugin_name.decode("utf-8") if getattr(native, "plugin_name", None) else "",
            plugin_version=native.plugin_version.decode("utf-8") if getattr(native, "plugin_version", None) else "",
            abi_info=abi_info,
            has_init=bool(getattr(native, "init", None)),
            has_shutdown=bool(getattr(native, "shutdown", None)),
        )


_HANDLE_TYPE_NAMES = {
    int(HandleTypeTag.INVALID): "invalid",
    int(HandleTypeTag.CONTEXT): "context",
    int(HandleTypeTag.ERROR): "error",
    int(HandleTypeTag.CANCEL): "cancel_token",
    int(HandleTypeTag.WARNINGS): "warning_set",
    int(HandleTypeTag.POOL): "pool",
    int(HandleTypeTag.ARRAY): "array",
    int(HandleTypeTag.SPARSE_MATRIX): "sparse_matrix",
    int(HandleTypeTag.GRAPH): "graph",
    int(HandleTypeTag.MESH): "mesh",
    int(HandleTypeTag.LINALG_RESULT): "linalg_result",
    int(HandleTypeTag.ODE_SYSTEM): "ode_system",
    int(HandleTypeTag.OPTIM_PROBLEM): "optim_problem",
    int(HandleTypeTag.FFT_PLAN): "fft_plan",
    int(HandleTypeTag.FILE_READER): "file_reader",
    int(HandleTypeTag.FILE_WRITER): "file_writer",
    int(HandleTypeTag.CODEC): "codec",
    int(HandleTypeTag.DEVICE): "device",
    int(HandleTypeTag.STREAM): "stream",
    int(HandleTypeTag.KERNEL): "kernel",
    int(HandleTypeTag.PLUGIN): "plugin",
    int(HandleTypeTag.USER): "user",
}


def abi_info_snapshot() -> AbiInfoSnapshot:
    try:
        from hala.backends._clib import get_lib
    except Exception:
        lib = None
    else:
        lib = get_lib()

    if lib is None or not hasattr(lib, "hala_abi_info"):
        return AbiInfoSnapshot(
            magic=ABI_HANDLE_MAGIC,
            abi_version=0,
            struct_size=0,
            build_id="unavailable",
            compiler="unavailable",
            pointer_size=0,
            alignment=ABI_REQUIRED_ALIGNMENT,
        )

    native = lib.hala_abi_info()
    if not native:
        return AbiInfoSnapshot(
            magic=ABI_HANDLE_MAGIC,
            abi_version=0,
            struct_size=0,
            build_id="unavailable",
            compiler="unavailable",
            pointer_size=0,
            alignment=ABI_REQUIRED_ALIGNMENT,
        )
    return AbiInfoSnapshot.from_native(native.contents)


def ffi_type_descriptors() -> tuple[FfiTypeDescriptor, ...]:
    try:
        from hala.backends._clib import get_lib
    except Exception:
        return ()

    lib = get_lib()
    if lib is None or not hasattr(lib, "hala_ffi_type_count") or not hasattr(lib, "hala_ffi_type_info"):
        return ()

    count = int(lib.hala_ffi_type_count())
    descriptors: list[FfiTypeDescriptor] = []
    for index in range(max(count, 0)):
        native = lib.hala_ffi_type_info(index)
        if not native:
            continue
        descriptors.append(FfiTypeDescriptor.from_native(native.contents))
    return tuple(descriptors)


def handle_type_name(type_tag: int | HandleTypeTag) -> str:
    raw_tag = int(type_tag)
    try:
        from hala.backends._clib import get_lib
    except Exception:
        lib = None
    else:
        lib = get_lib()

    if lib is not None and hasattr(lib, "hala_handle_type_name"):
        native = lib.hala_handle_type_name(raw_tag)
        if native:
            return native.decode("utf-8")

    return _HANDLE_TYPE_NAMES.get(raw_tag, "unknown")


def runtime_version_text() -> str:
    try:
        from hala.backends._clib import get_lib
    except Exception:
        return "unavailable"

    lib = get_lib()
    if lib is None or not hasattr(lib, "hala_version"):
        return "unavailable"

    native = lib.hala_version()
    if not native:
        return "unavailable"
    return native.decode("utf-8")


def memory_pool_foundation_packet() -> MemoryPoolFoundationPacket:
    return MemoryPoolFoundationPacket(
        packet="P1-MEMPOOL-FOUNDATION-001",
        stage="foundation_freeze",
        version_tag="hala.core.memory_pool.foundation.v1",
        version_semantics="frozen_contract",
        workspace_entry_id="workspace_entry.memory_pool_foundation",
        plan_reference="02_HaLa_Self_Hosted_Algorithm_Library_Plan.md#专题 03：统一内存分配与对象池",
        asset_paths=(
            "rsrc/hala_runtime/assets/memory_pool_foundation_packet.json",
            "rsrc/hala_runtime/documentation/memory_pool_contract.json",
            "rsrc/hala_runtime/templates/memory_pool_diagnostic_template.json",
            "rsrc/hala_runtime/public_samples/memory_pool_public_sample.json",
            "rsrc/hala_runtime/workspace_entry/memory_pool_workspace_entry.json",
            "rsrc/hala_runtime/acceptance_reports/memory_pool_foundation_acceptance.json",
        ),
        formal_objects=(
            "hala.core.runtime.PagePoolConfig",
            "hala.core.runtime.PagePoolStats",
            "hala.core.runtime.ObjectPoolConfig",
            "hala.core.runtime.ObjectPoolStats",
            "hala.core.runtime.DeviceLeaseRecord",
            "hala.core.runtime.LeakRecord",
            "hala.core.runtime.FragmentationStats",
            "hala_runtime::PagePoolConfig",
            "hala_runtime::PagePoolStats",
            "hala_runtime::ObjectPoolConfig",
            "hala_runtime::ObjectPoolStats",
            "hala_runtime::DeviceLeaseRecord",
            "hala_runtime::LeakRecord",
            "hala_runtime::FragmentationStats",
        ),
        template_assets=("rsrc/hala_runtime/templates/memory_pool_diagnostic_template.json",),
        acceptance_cases=(
            "page_pool_total_bytes_consistency",
            "object_pool_utilization_consistency",
            "fragmentation_ratio_bounds",
            "lease_and_leak_bookkeeping",
        ),
        route_contracts=(
            "runtime.mempool.page_pool.surface",
            "runtime.mempool.object_pool.surface",
            "runtime.mempool.fragmentation.surface",
        ),
        public_sample_packages=("rsrc/hala_runtime/public_samples/memory_pool_public_sample.json",),
    )


def _cancelled_error(boundary: str) -> RuntimeError:
    return RuntimeError(
        ErrorCode.CANCELLED,
        "execution cancelled cooperatively",
        context={"boundary": boundary},
    )


class CancellationToken:
    def __init__(self) -> None:
        self._event = threading.Event()

    def cancel(self) -> None:
        self._event.set()

    def is_cancelled(self) -> bool:
        return self._event.is_set()

    def check_cancelled(self) -> None:
        if self.is_cancelled():
            raise _cancelled_error("token")

    def check(self) -> None:
        self.check_cancelled()


@dataclass(frozen=True)
class TaskOutcome(Generic[T]):
    kind: str
    value: Optional[T] = None
    error: Optional[RuntimeError] = None

    @classmethod
    def success(cls, value: T) -> "TaskOutcome[T]":
        return cls(kind="success", value=value)

    @classmethod
    def error_result(cls, error: RuntimeError) -> "TaskOutcome[T]":
        return cls(kind="error", error=error)

    @classmethod
    def cancelled(cls, error: RuntimeError) -> "TaskOutcome[T]":
        return cls(kind="cancelled", error=error)

    @classmethod
    def fault(cls, error: RuntimeError) -> "TaskOutcome[T]":
        return cls(kind="fault", error=error)

    def is_terminal(self) -> bool:
        return True

    def is_cancelled(self) -> bool:
        return self.kind == "cancelled"

    def is_fault(self) -> bool:
        return self.kind == "fault"

    def error_code(self) -> Optional[ErrorCode]:
        return None if self.error is None else self.error.code


def execute_task(token: CancellationToken, task: Callable[[CancellationToken], T]) -> TaskOutcome[T]:
    if token.is_cancelled():
        return TaskOutcome.cancelled(_cancelled_error("execute_task.preflight"))
    try:
        return TaskOutcome.success(task(token))
    except RuntimeError as exc:
        if exc.code == ErrorCode.CANCELLED:
            return TaskOutcome.cancelled(exc)
        return TaskOutcome.error_result(exc)
    except BaseException as exc:  # pragma: no cover - defensive runtime boundary
        return TaskOutcome.fault(normalize_exception(exc))


class ConfigLayerKind(IntEnum):
    DEFAULT = 0
    SYSTEM = 1
    PROJECT = 2
    SESSION = 3
    OVERRIDE = 4

    @property
    def precedence(self) -> int:
        return int(self.value)


@dataclass(frozen=True)
class ConfigValue:
    value: Union[bool, int, float, str]

    @classmethod
    def coerce(cls, value: Union["ConfigValue", bool, int, float, str]) -> "ConfigValue":
        if isinstance(value, cls):
            return value
        if isinstance(value, bool):
            return cls(value)
        if isinstance(value, int):
            return cls(int(value))
        if isinstance(value, float):
            return cls(float(value))
        if isinstance(value, str):
            return cls(value)
        raise RuntimeError(
            ErrorCode.INVALID_ARGUMENT,
            "unsupported config value type",
            context={"type": type(value).__name__},
        )

    def as_bool(self) -> Optional[bool]:
        return self.value if isinstance(self.value, bool) else None

    def as_integer(self) -> Optional[int]:
        return self.value if isinstance(self.value, int) and not isinstance(self.value, bool) else None

    def as_float(self) -> Optional[float]:
        return self.value if isinstance(self.value, float) else None

    def as_text(self) -> Optional[str]:
        return self.value if isinstance(self.value, str) else None


def _validate_config_key(key: str) -> None:
    if not key.strip():
        raise RuntimeError(ErrorCode.INVALID_ARGUMENT, "config key must not be empty", context={"component": "config"})
    if any(not segment.strip() for segment in key.split(".")):
        raise RuntimeError(
            ErrorCode.INVALID_ARGUMENT,
            "config key must not contain empty path segments",
            context={"component": "config", "key": key},
        )


@dataclass
class ConfigLayer:
    name: str
    kind: ConfigLayerKind
    values: MutableMapping[str, ConfigValue] = field(default_factory=dict)

    def __post_init__(self) -> None:
        if not self.name.strip():
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "config layer name must not be empty",
                context={"component": "config"},
            )

    def insert(self, key: str, value: Union[ConfigValue, bool, int, float, str]) -> None:
        _validate_config_key(key)
        self.values[str(key)] = ConfigValue.coerce(value)

    def remove(self, key: str) -> Optional[ConfigValue]:
        _validate_config_key(key)
        return self.values.pop(key, None)

    def get(self, key: str) -> Optional[ConfigValue]:
        _validate_config_key(key)
        return self.values.get(key)


@dataclass
class LayeredConfig:
    layers: list[ConfigLayer] = field(default_factory=list)

    def push_layer(self, layer: ConfigLayer) -> None:
        if any(existing.name == layer.name for existing in self.layers):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "duplicate config layer name",
                context={"component": "config", "layer": layer.name},
            )
        self.layers.append(layer)

    def resolve(self, key: str) -> Optional[ConfigValue]:
        _validate_config_key(key)
        selected: Optional[tuple[int, int, ConfigValue]] = None
        for ordinal, layer in enumerate(self.layers):
            value = layer.values.get(key)
            if value is None:
                continue
            candidate = (layer.kind.precedence, ordinal, value)
            if selected is None or candidate[:2] > selected[:2]:
                selected = candidate
        return None if selected is None else selected[2]

    def get_bool(self, key: str) -> Optional[bool]:
        value = self.resolve(key)
        return None if value is None else value.as_bool()

    def get_integer(self, key: str) -> Optional[int]:
        value = self.resolve(key)
        return None if value is None else value.as_integer()

    def get_float(self, key: str) -> Optional[float]:
        value = self.resolve(key)
        return None if value is None else value.as_float()

    def get_text(self, key: str) -> Optional[str]:
        value = self.resolve(key)
        return None if value is None else value.as_text()

    def merged_view(self) -> Dict[str, ConfigValue]:
        merged: Dict[str, ConfigValue] = {}
        ordered = sorted(
            (
                (layer.kind.precedence, ordinal, key, value)
                for ordinal, layer in enumerate(self.layers)
                for key, value in layer.values.items()
            ),
            key=lambda item: (item[0], item[1]),
        )
        for _, _, key, value in ordered:
            merged[key] = value
        return merged


class FeatureStage(str, Enum):
    EXPERIMENTAL = "experimental"
    PREVIEW = "preview"
    STABLE = "stable"
    DEPRECATED = "deprecated"


class FeatureDecisionSource(str, Enum):
    DEFAULT = "default"
    OVERRIDE = "override"


@dataclass(frozen=True)
class FeatureDecision:
    enabled: bool
    stage: FeatureStage
    source: FeatureDecisionSource
    reason: Optional[str] = None

    def is_enabled(self) -> bool:
        return self.enabled


@dataclass(frozen=True)
class FeatureGate:
    key: str
    stage: FeatureStage
    owner: str
    summary: str
    default_enabled: bool
    requires_explicit_opt_in: bool

    def __post_init__(self) -> None:
        if not self.key.strip():
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "feature key must not be empty",
                context={"component": "feature"},
            )
        if any(character.isspace() for character in self.key):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "feature key must not contain whitespace",
                context={"component": "feature", "key": self.key},
            )
        if not self.owner.strip():
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "feature owner must not be empty",
                context={"component": "feature", "key": self.key},
            )
        if not self.summary.strip():
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "feature summary must not be empty",
                context={"component": "feature", "key": self.key},
            )

    @classmethod
    def new(
        cls,
        key: str,
        stage: FeatureStage,
        owner: str,
        summary: str,
    ) -> "FeatureGate":
        defaults = {
            FeatureStage.EXPERIMENTAL: (False, True),
            FeatureStage.PREVIEW: (False, False),
            FeatureStage.STABLE: (True, False),
            FeatureStage.DEPRECATED: (True, False),
        }
        default_enabled, requires_explicit_opt_in = defaults[stage]
        return cls(
            key=key,
            stage=stage,
            owner=owner,
            summary=summary,
            default_enabled=default_enabled,
            requires_explicit_opt_in=requires_explicit_opt_in,
        )

    def with_default_enabled(self, default_enabled: bool) -> "FeatureGate":
        return replace(self, default_enabled=bool(default_enabled))

    def requiring_explicit_opt_in(self) -> "FeatureGate":
        return replace(self, requires_explicit_opt_in=True)


@dataclass
class FeatureRegistry:
    gates: MutableMapping[str, FeatureGate] = field(default_factory=dict)
    overrides: MutableMapping[str, bool] = field(default_factory=dict)

    def register(self, gate: FeatureGate) -> None:
        if gate.key in self.gates:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "feature gate already registered",
                context={"component": "feature", "key": gate.key},
            )
        self.gates[gate.key] = gate

    def gate(self, key: str) -> Optional[FeatureGate]:
        return self.gates.get(key)

    def set_override(self, key: str, enabled: bool) -> None:
        if key not in self.gates:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "cannot override an unknown feature gate",
                context={"component": "feature", "key": key},
            )
        self.overrides[key] = bool(enabled)

    def clear_override(self, key: str) -> None:
        self.overrides.pop(key, None)

    def evaluate(self, key: str) -> FeatureDecision:
        gate = self.gates.get(key)
        if gate is None:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "feature gate is not registered",
                context={"component": "feature", "key": key},
            )
        if key in self.overrides:
            return FeatureDecision(
                enabled=self.overrides[key],
                stage=gate.stage,
                source=FeatureDecisionSource.OVERRIDE,
                reason="explicit override",
            )
        if gate.requires_explicit_opt_in and not gate.default_enabled:
            return FeatureDecision(
                enabled=False,
                stage=gate.stage,
                source=FeatureDecisionSource.DEFAULT,
                reason="explicit opt-in required",
            )
        if gate.stage == FeatureStage.DEPRECATED:
            return FeatureDecision(
                enabled=gate.default_enabled,
                stage=gate.stage,
                source=FeatureDecisionSource.DEFAULT,
                reason="feature is deprecated",
            )
        return FeatureDecision(
            enabled=gate.default_enabled,
            stage=gate.stage,
            source=FeatureDecisionSource.DEFAULT,
        )

    def is_enabled(self, key: str) -> bool:
        return self.evaluate(key).enabled


class ObjectNamespace(IntEnum):
    CORE = 1
    PROJECT = 2
    ASSET = 3
    TASK = 4
    RESULT = 5
    PLUGIN = 6
    USER = 7

    def as_str(self) -> str:
        return self.name.lower()

    @classmethod
    def parse(cls, value: str) -> "ObjectNamespace":
        try:
            return {
                "core": cls.CORE,
                "project": cls.PROJECT,
                "asset": cls.ASSET,
                "task": cls.TASK,
                "result": cls.RESULT,
                "plugin": cls.PLUGIN,
                "user": cls.USER,
            }[value]
        except KeyError as exc:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "unknown object namespace",
                context={"component": "identity", "namespace": value},
            ) from exc

    def __str__(self) -> str:
        return self.as_str()


@dataclass(frozen=True, order=True)
class ObjectId:
    value: int

    @classmethod
    def new(cls, namespace: ObjectNamespace) -> "ObjectId":
        now_ns = time.time_ns()
        seconds = (now_ns // 1_000_000_000) & 0x0000FFFFFFFFFFFF
        nanos = now_ns % 1_000_000_000
        pid = os.getpid() & 0xFFFF
        counter_value = next(_OBJECT_COUNTER) & 0x00FFFFFF
        encoded = (
            (int(namespace) << 120)
            | (seconds << 72)
            | (nanos << 40)
            | (pid << 24)
            | counter_value
        )
        return cls(encoded)

    @classmethod
    def from_u128(cls, value: int) -> "ObjectId":
        return cls(int(value))

    def as_u128(self) -> int:
        return int(self.value)

    def namespace(self) -> ObjectNamespace:
        encoded = (self.value >> 120) & 0xFF
        try:
            return ObjectNamespace(encoded)
        except ValueError:
            return ObjectNamespace.USER

    def to_hex(self) -> str:
        return f"{self.value:032x}"

    @classmethod
    def parse(cls, value: str) -> "ObjectId":
        trimmed = value.strip()
        hex_value = trimmed[2:] if trimmed.startswith("0x") else trimmed
        if len(hex_value) != 32 or any(character.lower() not in "0123456789abcdef" for character in hex_value):
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "object id must be a 128-bit hexadecimal value",
                context={"component": "identity", "value": trimmed},
            )
        return cls(int(hex_value, 16))

    def stable_ref(self) -> "StableRef":
        return StableRef.new(self)

    def __str__(self) -> str:
        return self.to_hex()


@dataclass(frozen=True)
class StableRef:
    namespace: ObjectNamespace
    id: ObjectId
    generation: int = 0
    fragment: Optional[str] = None

    @classmethod
    def new(cls, object_id: ObjectId) -> "StableRef":
        return cls(namespace=object_id.namespace(), id=object_id)

    def with_generation(self, generation: int) -> "StableRef":
        return replace(self, generation=int(generation))

    def with_fragment(self, fragment: str) -> "StableRef":
        if not fragment.strip():
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "stable ref fragment must not be empty",
                context={"component": "identity"},
            )
        return replace(self, fragment=fragment)

    def to_uri(self) -> str:
        text = f"hala:{self.namespace}:{self.id}@{self.generation}"
        if self.fragment:
            text = f"{text}#{self.fragment}"
        return text

    @classmethod
    def parse(cls, value: str) -> "StableRef":
        if "#" in value:
            body, fragment = value.split("#", 1)
        else:
            body, fragment = value, None
        if "@" not in body:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "stable ref must include a generation suffix",
                context={"component": "identity", "value": value},
            )
        identity, generation_text = body.rsplit("@", 1)
        try:
            generation = int(generation_text)
        except ValueError as exc:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "stable ref generation must be an unsigned integer",
                context={"component": "identity", "generation": generation_text},
            ) from exc
        parts = identity.split(":")
        if len(parts) != 3 or parts[0] != "hala":
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "stable ref must use hala:<namespace>:<object-id>@<generation>",
                context={"component": "identity", "value": value},
            )
        namespace = ObjectNamespace.parse(parts[1])
        object_id = ObjectId.parse(parts[2])
        stable_ref = cls.new(object_id).with_generation(generation)
        if stable_ref.namespace != namespace:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "stable ref namespace does not match object id",
                context={
                    "component": "identity",
                    "expected": str(stable_ref.namespace),
                    "observed": str(namespace),
                },
            )
        if fragment is not None:
            stable_ref = stable_ref.with_fragment(fragment)
        return stable_ref

    def __str__(self) -> str:
        return self.to_uri()


class LifecycleState(str, Enum):
    CREATED = "created"
    INITIALIZING = "initializing"
    READY = "ready"
    SUSPENDED = "suspended"
    STOPPING = "stopping"
    STOPPED = "stopped"
    FAILED = "failed"


@dataclass
class LifecycleMachine:
    state: LifecycleState = LifecycleState.CREATED
    revision: int = 0
    last_failure: Optional[ErrorCode] = None

    def can_transition(self, next_state: LifecycleState) -> bool:
        if self.state == next_state:
            return True
        transitions = {
            LifecycleState.CREATED: {LifecycleState.INITIALIZING, LifecycleState.STOPPED},
            LifecycleState.INITIALIZING: {LifecycleState.READY, LifecycleState.STOPPING},
            LifecycleState.READY: {LifecycleState.SUSPENDED, LifecycleState.STOPPING},
            LifecycleState.SUSPENDED: {LifecycleState.READY, LifecycleState.STOPPING},
            LifecycleState.STOPPING: {LifecycleState.STOPPED},
            LifecycleState.STOPPED: {LifecycleState.INITIALIZING},
            LifecycleState.FAILED: {
                LifecycleState.INITIALIZING,
                LifecycleState.STOPPING,
                LifecycleState.STOPPED,
            },
        }
        if next_state == LifecycleState.FAILED:
            return self.state != LifecycleState.STOPPED
        return next_state in transitions.get(self.state, set())

    def transition(self, next_state: LifecycleState) -> None:
        if not self.can_transition(next_state):
            raise RuntimeError(
                ErrorCode.INVALID_STATE,
                "invalid lifecycle transition",
                context={"from": self.state.value, "to": next_state.value},
            )
        if self.state == next_state:
            return
        self.state = next_state
        self.revision += 1
        if next_state != LifecycleState.FAILED:
            self.last_failure = None

    def fail(self, code: ErrorCode) -> None:
        if not self.can_transition(LifecycleState.FAILED):
            raise RuntimeError(
                ErrorCode.INVALID_STATE,
                "invalid lifecycle transition",
                context={"from": self.state.value, "to": LifecycleState.FAILED.value},
            )
        if self.state != LifecycleState.FAILED:
            self.revision += 1
        self.state = LifecycleState.FAILED
        self.last_failure = ErrorCode(code)


@dataclass(frozen=True, order=True)
class SemanticVersion:
    major: int
    minor: int
    patch: int

    @classmethod
    def parse(cls, value: str) -> "SemanticVersion":
        parts = value.split(".")
        if len(parts) != 3:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "semantic version must have exactly three segments",
                context={"component": "version", "value": value},
            )
        try:
            return cls(*(int(part) for part in parts))
        except ValueError as exc:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "semantic version segments must be unsigned integers",
                context={"component": "version", "value": value},
            ) from exc

    def __str__(self) -> str:
        return f"{self.major}.{self.minor}.{self.patch}"


class CompatibilityLevel(str, Enum):
    EXACT = "exact"
    BACKWARD_COMPATIBLE = "backward_compatible"
    FORWARD_COMPATIBLE = "forward_compatible"
    BREAKING = "breaking"


@dataclass(frozen=True)
class CompatibilityWindow:
    current: SemanticVersion
    minimum_reader: SemanticVersion
    minimum_writer: SemanticVersion

    def __post_init__(self) -> None:
        if self.minimum_reader.major != self.current.major or self.minimum_writer.major != self.current.major:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "compatibility window must stay within a single major version",
                context={"component": "version", "current": str(self.current)},
            )
        if self.minimum_reader > self.current or self.minimum_writer > self.current:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "minimum reader/writer versions must not exceed current",
                context={"component": "version", "current": str(self.current)},
            )

    def classify_peer(self, peer: SemanticVersion) -> CompatibilityLevel:
        if peer == self.current:
            return CompatibilityLevel.EXACT
        if peer.major != self.current.major:
            return CompatibilityLevel.BREAKING
        if peer > self.current:
            return CompatibilityLevel.FORWARD_COMPATIBLE
        return CompatibilityLevel.BACKWARD_COMPATIBLE

    def allows_reader(self, reader: SemanticVersion) -> bool:
        return reader.major == self.current.major and reader >= self.minimum_reader

    def allows_writer(self, writer: SemanticVersion) -> bool:
        return writer.major == self.current.major and self.minimum_writer <= writer <= self.current


@dataclass(frozen=True)
class MigrationTag:
    name: str
    from_version: SemanticVersion
    to_version: SemanticVersion
    breaking: bool

    def __post_init__(self) -> None:
        if not self.name.strip():
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "migration tag name must not be empty",
                context={"component": "version"},
            )
        if self.from_version == self.to_version:
            raise RuntimeError(
                ErrorCode.INVALID_ARGUMENT,
                "migration tag must span at least one version",
                context={"component": "version", "version": str(self.from_version)},
            )

    def is_breaking(self) -> bool:
        return self.breaking


__all__ = [
    "ABI_HANDLE_MAGIC",
    "ABI_REQUIRED_ALIGNMENT",
    "AbiInfoSnapshot",
    "AllocRequest",
    "Allocation",
    "AllocationOwnership",
    "Allocator",
    "CancellationToken",
    "DeviceLeaseRecord",
    "DeviceMemoryType",
    "DiagnosticSnapshot",
    "FfiTypeDescriptor",
    "HandleOwnership",
    "HandleTypeTag",
    "HandleSnapshot",
    "CompatibilityLevel",
    "CompatibilityWindow",
    "ConfigLayer",
    "ConfigLayerKind",
    "ConfigValue",
    "ErrorCategory",
    "ErrorCode",
    "FeatureDecision",
    "FeatureDecisionSource",
    "FeatureGate",
    "FeatureRegistry",
    "FeatureStage",
    "AllocatorStats",
    "PoolSnapshot",
    "ArenaSnapshot",
    "FragmentationStats",
    "LayeredConfig",
    "LeakRecord",
    "LifecycleMachine",
    "LifecycleState",
    "MemoryPoolFoundationPacket",
    "MigrationTag",
    "ObjectPoolConfig",
    "ObjectPoolStats",
    "ObjectId",
    "ObjectNamespace",
    "PagePoolConfig",
    "PagePoolStats",
    "RuntimeError",
    "SemanticVersion",
    "StableRef",
    "SystemAllocator",
    "TaskOutcome",
    "WarningEntry",
    "WarningLevel",
    "WarningSetSnapshot",
    "CrashEvidence",
    "PluginDescriptorSnapshot",
    "abi_info_snapshot",
    "execute_task",
    "ffi_type_descriptors",
    "handle_type_name",
    "memory_pool_foundation_packet",
    "normalize_exception",
    "runtime_version_text",
]
