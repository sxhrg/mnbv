# Phase 1 Memory Pool Contracts

Packet: `P1-MEMPOOL-FOUNDATION-001`

This packet freezes Topic 03 of the self-hosted algorithm-library plan: page pools, fixed-size object pools, device leases, leak tracking, and fragmentation snapshots. The goal is to stop runtime code, native kernels, and higher-level direction packets from inventing private allocators, private cache metadata, or private leak formats.

## Public Python contracts

- `PagePoolConfig`
- `PagePoolStats`
- `ObjectPoolConfig`
- `ObjectPoolStats`
- `DeviceMemoryType`
- `DeviceLeaseRecord`
- `LeakRecord`
- `FragmentationStats`
- `memory_pool_foundation_packet()`

## Rust contracts

- `hala_runtime::PagePoolConfig`
- `hala_runtime::PagePoolStats`
- `hala_runtime::ObjectPoolConfig`
- `hala_runtime::ObjectPoolStats`
- `hala_runtime::DeviceLeaseRecord`
- `hala_runtime::LeakRecord`
- `hala_runtime::FragmentationStats`

## Native C contracts

- `csrc/include/hala_memory.h`
- `csrc/include/hala_mempool.h`
- `csrc/core/hala_memory.c`
- `csrc/core/hala_mempool.c`
- `csrc/tests/test_mempool.c`

## Shared invariants

1. Page-pool stats must keep `active_pages + cached_pages <= total_pages`.
2. Object-pool stats must keep `active_objects <= total_objects`.
3. Device leases use non-zero `lease_id` values while active.
4. Leak records must preserve source location and thread identity.
5. Fragmentation summaries must keep utilization and fragmentation ratios within `[0, 1]`.
6. Runtime-facing diagnostic code must reuse these formal objects instead of inventing ad-hoc dict payloads.

## Example hand-off

```python
from hala.core.runtime import (
    DeviceLeaseRecord,
    DeviceMemoryType,
    FragmentationStats,
    ObjectPoolStats,
    PagePoolStats,
)

page_pool = PagePoolStats(page_size=4096, total_pages=2, active_pages=1, cached_pages=1)
object_pool = ObjectPoolStats(name="topic03.registry", object_size=32, total_objects=4, active_objects=1)
lease = DeviceLeaseRecord(lease_id=7, size=512, mem_type=DeviceMemoryType.STAGING, device_id=1, acquire_time_us=1234)

stats = FragmentationStats.from_components(
    page_pool=page_pool,
    object_pools=[object_pool],
    leases=[lease],
    global_alloc_count=4,
    global_free_count=3,
    global_bytes_current=96,
    global_peak_bytes=192,
)
assert stats.lease_active_count == 1
```

## Boundary discipline

- Page pools and object pools are allocator-layer concepts, not matrix or tensor objects.
- Device leases are tracking contracts; actual accelerator allocation remains in the device backend.
- Leak records are diagnostics contracts; they do not authorize private ownership models.
- Fragmentation snapshots summarize memory state; they do not replace runtime ABI or descriptor packets.
