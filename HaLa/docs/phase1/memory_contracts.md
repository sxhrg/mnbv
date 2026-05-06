# Phase 1 Memory Contracts

Packet: `P1-MEMORY-CONTRACTS-001`

`hala_mempool` plus the shared allocator statistics surface from `hala_memory.h`
form the Topic 03 shared memory substrate for Phase 1. This packet freezes the
minimal memory-management objects that higher layers are allowed to depend on:
allocator stats, page pools, object pools, device leases, leak records, and
fragmentation snapshots. The Python surface only mirrors configuration and
diagnostics; the allocation hot path remains in native code.

## Components

- `PagePoolConfig`: default page-pool parameters mirrored from `hala_page_pool_config_t`.
- `ObjectPoolConfig`: fixed-size object-pool parameters mirrored from `hala_obj_pool_config_t`.
- `AllocatorStats`: read-only global allocator counters mirrored from `hala_mem_stats_t`.
- `PoolSnapshot`: read-only snapshot of `hala_pool_t` state and block-chain shape.
- `ArenaSnapshot`: read-only snapshot of `hala_arena_t` state using the same frozen layout as `hala_pool_t`.
- `DeviceLease`: read-only description of a lease returned by `hala_lease_acquire`.
- `LeakEntry`: read-only leak tracker entry mirrored from `hala_leak_entry_t`.
- `FragmentationStats`: process-wide Topic 03 snapshot mirrored from `hala_frag_stats_t`.
- `memory_contract_packet()`: Python-side packet summary showing required native exports and a snapshot preview.

## Invariants

1. Page-pool defaults come from `hala_page_pool_config_default()` when the native library is available, otherwise the Python mirror falls back to the documented Phase 1 defaults.
2. Python does not define a parallel allocator or pool implementation; it only mirrors and reports the native Topic 03 surface.
3. Global Topic 03 diagnostics must flow through `hala_mempool_capture_global_stats()` instead of private Python bookkeeping.
4. Global allocator counters must flow through `hala_mem_get_stats()` and remain readable without constructing a page or object pool.
5. `PoolSnapshot` and `ArenaSnapshot` are read-only mirrors of native state; they do not authorize Python or Rust common to become a second allocator control surface.
6. `FragmentationStats`, `AllocatorStats`, `PoolSnapshot`, and `ArenaSnapshot` are allowed to degrade to all-zero `"unavailable"` snapshots when the native library is missing, but they must preserve the frozen field layout.
7. `hala.h` umbrella consumers must be able to reach Topic 03 APIs without bypassing the shared include root.

## Runtime hand-off example

```python
from hala.core import (
    capture_allocator_stats,
    capture_global_fragmentation_stats,
    format_fragmentation_stats,
)

allocator = capture_allocator_stats()
snapshot = capture_global_fragmentation_stats()
text = format_fragmentation_stats(snapshot)
assert allocator.peak_bytes >= allocator.bytes_allocated
assert "fragmentation_ratio=" in text
```

## Source and bridge evidence

- Python mirror source
  `src/hala/core/memory.py`
- ctypes bridge source
  `src/hala/backends/_native_types.py`, `src/hala/backends/_clib.py`
- Rust read-only bridge source
  `rsrc/hala-common/src/ffi.rs`, `rsrc/hala-common/src/memory.rs`
- native contract source
  `csrc/include/hala_memory.h`, `csrc/core/hala_memory.c`,
  `csrc/include/hala_mempool.h`, `csrc/core/hala_mempool.c`
- native validation
  `csrc/tests/test_mempool.c`, `csrc/tests/test_hala_header_surface.c`

## Boundary discipline

- Page/object pool allocation algorithms remain native-only.
- Python mirrors configuration objects and diagnostics but does not claim ownership of raw native pool memory.
- Topic 03 packet drift requires updating this document, `foundation_manifest()["memory_contracts"]`, and the native/Python validation surfaces in the same milestone.
