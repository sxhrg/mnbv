"""Phase 1 Topic 03 memory contracts mirrored on the Python surface."""

from __future__ import annotations

import ctypes as _ct
from dataclasses import asdict, dataclass
from enum import IntEnum
from typing import Any, Dict

from hala.backends._clib import get_lib
from hala.backends._native_types import (
    HalaFragStats,
    HalaMemStats,
    HalaObjPoolConfig,
    HalaPagePoolConfig,
    HalaPool,
    HalaPoolBlock,
)
from hala.core.runtime import (
    AllocatorStats as RuntimeAllocatorStats,
    ArenaSnapshot as RuntimeArenaSnapshot,
    FragmentationStats as RuntimeFragmentationStats,
    ObjectPoolConfig as RuntimeObjectPoolConfig,
    PagePoolConfig as RuntimePagePoolConfig,
    PoolSnapshot as RuntimePoolSnapshot,
)


MEMORY_CONTRACT_PACKET = "P1-MEMORY-CONTRACTS-001"
MEMORY_CONTRACT_STAGE = "foundation_freeze"
MEMORY_CONTRACT_VERSION_TAG = "hala.core.memory.topic03.v1"

_DEFAULT_PAGE_SIZE = 2 * 1024 * 1024
_DEFAULT_PAGE_CACHE_LIMIT = 256
_DEFAULT_OBJECT_ALIGNMENT = 64
_DEFAULT_OBJECT_SLAB_CAPACITY = 256

_TOPIC03_REQUIRED_EXPORTS = (
    "hala_pool_create",
    "hala_pool_destroy",
    "hala_pool_reset",
    "hala_pool_alloc",
    "hala_arena_create",
    "hala_arena_destroy",
    "hala_arena_reset",
    "hala_arena_alloc",
    "hala_alloc",
    "hala_calloc",
    "hala_realloc",
    "hala_free",
    "hala_page_pool_config_default",
    "hala_page_pool_create",
    "hala_page_pool_destroy",
    "hala_page_pool_acquire",
    "hala_page_pool_release",
    "hala_obj_pool_create",
    "hala_obj_pool_destroy",
    "hala_obj_pool_alloc",
    "hala_obj_pool_free",
    "hala_lease_mgr_create",
    "hala_lease_mgr_destroy",
    "hala_leak_tracker_create",
    "hala_leak_tracker_destroy",
    "hala_mempool_capture_global_stats",
    "hala_mem_get_stats",
    "hala_mem_reset_stats",
)


class DeviceMemoryType(IntEnum):
    HOST = 0
    PINNED = 1
    DEVICE = 2
    MANAGED = 3
    STAGING = 4


AllocatorStats = RuntimeAllocatorStats
PoolSnapshot = RuntimePoolSnapshot
ArenaSnapshot = RuntimeArenaSnapshot


@dataclass(frozen=True)
class PagePoolConfig:
    page_size: int
    max_pages: int
    initial_pages: int = 0
    use_large_pages: bool = False
    zero_on_alloc: bool = False

    @classmethod
    def from_native(cls, native: HalaPagePoolConfig) -> "PagePoolConfig":
        return cls(
            page_size=int(native.page_size),
            max_pages=int(native.max_pages),
            initial_pages=int(native.initial_pages),
            use_large_pages=bool(native.use_large_pages),
            zero_on_alloc=bool(native.zero_on_alloc),
        )

    def to_dict(self) -> Dict[str, Any]:
        return asdict(self)


@dataclass(frozen=True)
class ObjectPoolConfig:
    object_size: int
    alignment: int = _DEFAULT_OBJECT_ALIGNMENT
    slab_capacity: int = _DEFAULT_OBJECT_SLAB_CAPACITY
    max_slabs: int = 0
    zero_on_alloc: bool = False
    name: str = ""

    @classmethod
    def from_native(cls, native: HalaObjPoolConfig) -> "ObjectPoolConfig":
        name = native.name.decode("utf-8") if native.name else ""
        return cls(
            object_size=int(native.object_size),
            alignment=int(native.alignment),
            slab_capacity=int(native.slab_capacity),
            max_slabs=int(native.max_slabs),
            zero_on_alloc=bool(native.zero_on_alloc),
            name=name,
        )

    def to_dict(self) -> Dict[str, Any]:
        return asdict(self)


@dataclass(frozen=True)
class DeviceLease:
    pointer: int
    size: int
    mem_type: DeviceMemoryType
    device_id: int
    lease_id: int
    acquire_time_us: int
    is_active: bool

    def to_dict(self) -> Dict[str, Any]:
        return {
            "pointer": self.pointer,
            "size": self.size,
            "mem_type": self.mem_type.name.lower(),
            "device_id": self.device_id,
            "lease_id": self.lease_id,
            "acquire_time_us": self.acquire_time_us,
            "is_active": self.is_active,
        }


@dataclass(frozen=True)
class LeakEntry:
    pointer: int
    size: int
    file: str
    line: int
    function: str
    timestamp_us: int
    thread_id: int

    def to_dict(self) -> Dict[str, Any]:
        return asdict(self)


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

    @classmethod
    def empty(cls, *, source: str = "unavailable") -> "FragmentationStats":
        return cls(
            page_pool_total_pages=0,
            page_pool_active_pages=0,
            page_pool_cached_pages=0,
            page_pool_total_bytes=0,
            obj_pool_count=0,
            obj_pool_total_objects=0,
            obj_pool_active_objects=0,
            obj_pool_total_bytes=0,
            obj_pool_utilization=0.0,
            lease_active_count=0,
            lease_total_bytes=0,
            leak_count=0,
            leak_bytes=0,
            global_alloc_count=0,
            global_free_count=0,
            global_bytes_current=0,
            global_peak_bytes=0,
            fragmentation_ratio=0.0,
            source=source,
        )

    @classmethod
    def from_native(cls, native: HalaFragStats, *, source: str = "native") -> "FragmentationStats":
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

    def to_dict(self) -> Dict[str, Any]:
        return asdict(self)


def _memory_lib():
    return get_lib()


def native_memory_available() -> bool:
    lib = _memory_lib()
    return lib is not None and all(hasattr(lib, symbol) for symbol in _TOPIC03_REQUIRED_EXPORTS)


def page_pool_default_config() -> PagePoolConfig:
    lib = _memory_lib()
    if lib is not None and hasattr(lib, "hala_page_pool_config_default"):
        return RuntimePagePoolConfig.from_native(lib.hala_page_pool_config_default())
    return RuntimePagePoolConfig(
        page_size=_DEFAULT_PAGE_SIZE,
        max_pages=_DEFAULT_PAGE_CACHE_LIMIT,
        initial_pages=0,
        use_large_pages=False,
        zero_on_alloc=False,
    )


def capture_global_fragmentation_stats() -> FragmentationStats:
    lib = _memory_lib()
    if lib is None or not hasattr(lib, "hala_mempool_capture_global_stats"):
        return RuntimeFragmentationStats.empty(source="unavailable")

    native = HalaFragStats()
    lib.hala_mempool_capture_global_stats(_ct.byref(native))
    return RuntimeFragmentationStats.from_native(native, source="native")


def capture_allocator_stats() -> AllocatorStats:
    lib = _memory_lib()
    if lib is None or not hasattr(lib, "hala_mem_get_stats"):
        return RuntimeAllocatorStats.empty(source="unavailable")

    native = lib.hala_mem_get_stats()
    if isinstance(native, HalaMemStats):
        return RuntimeAllocatorStats.from_native(native, source="native")
    return RuntimeAllocatorStats.empty(source="unavailable")


def reset_allocator_stats() -> bool:
    lib = _memory_lib()
    if lib is None or not hasattr(lib, "hala_mem_reset_stats"):
        return False
    lib.hala_mem_reset_stats()
    return True


def _pool_block_chain_metrics(head: Any) -> tuple[int, int]:
    count = 0
    largest_block_size = 0
    visited: set[int] = set()
    current = head

    while bool(current) and count < 4096:
        try:
            block = current.contents
        except (ValueError, AttributeError):
            break
        address = _ct.addressof(block)
        if address in visited:
            break
        visited.add(address)
        count += 1
        largest_block_size = max(largest_block_size, int(block.size))
        current = block.next

    return count, largest_block_size


def pool_snapshot_from_native(native: HalaPool, *, source: str = "native") -> PoolSnapshot:
    block_count, largest_block_size = _pool_block_chain_metrics(native.head)
    return RuntimePoolSnapshot(
        block_count=block_count,
        block_size=int(native.block_size),
        total_alloc=int(native.total_alloc),
        total_used=int(native.total_used),
        largest_block_size=largest_block_size,
        head_present=bool(native.head),
        source=source,
    )


def arena_snapshot_from_native(native: HalaPool, *, source: str = "native") -> ArenaSnapshot:
    block_count, largest_block_size = _pool_block_chain_metrics(native.head)
    return RuntimeArenaSnapshot(
        block_count=block_count,
        block_size=int(native.block_size),
        total_alloc=int(native.total_alloc),
        total_used=int(native.total_used),
        largest_block_size=largest_block_size,
        head_present=bool(native.head),
        source=source,
    )


def _coerce_pool_pointer(value: Any) -> _ct.POINTER(HalaPool) | None:
    if value is None:
        return None
    if isinstance(value, int):
        if value == 0:
            return None
        return _ct.cast(_ct.c_void_p(value), _ct.POINTER(HalaPool))
    if isinstance(value, _ct.c_void_p):
        if not value.value:
            return None
        return _ct.cast(value, _ct.POINTER(HalaPool))
    if isinstance(value, _ct.POINTER(HalaPool)):
        return value if bool(value) else None
    return None


def pool_snapshot_from_pointer(pool_ptr: Any, *, source: str = "native") -> PoolSnapshot:
    pointer = _coerce_pool_pointer(pool_ptr)
    if pointer is None:
        return RuntimePoolSnapshot.empty(source="unavailable")
    return pool_snapshot_from_native(pointer.contents, source=source)


def arena_snapshot_from_pointer(arena_ptr: Any, *, source: str = "native") -> ArenaSnapshot:
    pointer = _coerce_pool_pointer(arena_ptr)
    if pointer is None:
        return RuntimeArenaSnapshot.empty(source="unavailable")
    return arena_snapshot_from_native(pointer.contents, source=source)


def format_fragmentation_stats(stats: FragmentationStats) -> str:
    return "\n".join(
        (
            f"source={stats.source}",
            f"page_pool_total_pages={stats.page_pool_total_pages}",
            f"page_pool_active_pages={stats.page_pool_active_pages}",
            f"page_pool_cached_pages={stats.page_pool_cached_pages}",
            f"page_pool_total_bytes={stats.page_pool_total_bytes}",
            f"obj_pool_count={stats.obj_pool_count}",
            f"obj_pool_total_objects={stats.obj_pool_total_objects}",
            f"obj_pool_active_objects={stats.obj_pool_active_objects}",
            f"obj_pool_total_bytes={stats.obj_pool_total_bytes}",
            f"obj_pool_utilization={stats.obj_pool_utilization:.6f}",
            f"lease_active_count={stats.lease_active_count}",
            f"lease_total_bytes={stats.lease_total_bytes}",
            f"leak_count={stats.leak_count}",
            f"leak_bytes={stats.leak_bytes}",
            f"global_alloc_count={stats.global_alloc_count}",
            f"global_free_count={stats.global_free_count}",
            f"global_bytes_current={stats.global_bytes_current}",
            f"global_peak_bytes={stats.global_peak_bytes}",
            f"fragmentation_ratio={stats.fragmentation_ratio:.6f}",
        )
    )


def memory_contract_packet() -> Dict[str, Any]:
    lib = _memory_lib()
    export_gates = {symbol: bool(lib is not None and hasattr(lib, symbol)) for symbol in _TOPIC03_REQUIRED_EXPORTS}
    return {
        "packet": MEMORY_CONTRACT_PACKET,
        "stage": MEMORY_CONTRACT_STAGE,
        "version_tag": MEMORY_CONTRACT_VERSION_TAG,
        "python_surface": "hala.core.memory",
        "native_available": native_memory_available(),
        "required_exports": export_gates,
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
        "allocator_stats_preview": capture_allocator_stats().to_dict(),
        "default_page_pool_config": page_pool_default_config().to_dict(),
        "snapshot_preview": capture_global_fragmentation_stats().to_dict(),
    }


__all__ = [
    "MEMORY_CONTRACT_PACKET",
    "MEMORY_CONTRACT_STAGE",
    "MEMORY_CONTRACT_VERSION_TAG",
    "AllocatorStats",
    "PoolSnapshot",
    "ArenaSnapshot",
    "DeviceMemoryType",
    "PagePoolConfig",
    "ObjectPoolConfig",
    "DeviceLease",
    "LeakEntry",
    "FragmentationStats",
    "capture_allocator_stats",
    "pool_snapshot_from_native",
    "arena_snapshot_from_native",
    "pool_snapshot_from_pointer",
    "arena_snapshot_from_pointer",
    "native_memory_available",
    "page_pool_default_config",
    "capture_global_fragmentation_stats",
    "format_fragmentation_stats",
    "memory_contract_packet",
    "reset_allocator_stats",
]
