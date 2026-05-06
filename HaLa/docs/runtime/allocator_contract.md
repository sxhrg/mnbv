# HaLa Runtime Allocator Contract

`hala_runtime::alloc` defines the shared Phase 1 allocator surface.

## Canonical Types

- `AllocRequest`
- `Allocation`
- `Allocator`
- `SystemAllocator`

## AllocRequest

`AllocRequest` makes allocation intent explicit:
- `size > 0`
- `align` must be a non-zero power of two
- zeroed allocation is represented explicitly through `AllocRequest::zeroed(...)`
- `layout()` exposes the derived `std::alloc::Layout`

Invalid requests return `RuntimeError` instead of silently adjusting inputs.

## Allocation Ownership Rules

`Allocation` stores:
- raw non-null pointer
- size
- alignment
- explicit ownership flag

Allocator implementations must only deallocate or reallocate owned allocations. Violations return `ErrorCode::InvalidState`.

## Allocator Trait Contract

Required operations:
- `allocate(request)`
- `allocate_zeroed(request)`
- `reallocate(&mut allocation, new_size)`
- `deallocate(allocation)`

Contract requirements:
- OOM must surface as `ErrorCode::OutOfMemory`
- alignment is preserved and externally visible
- zeroed allocation must produce zero-initialized bytes
- reallocation with `new_size == 0` is rejected explicitly
- failed reallocation must leave the caller's original allocation handle unchanged
- ownership is never implicit

## Reference Implementation

`SystemAllocator` wraps `std::alloc` and exists as a contract scaffold, not as a full object-pool strategy.
