# Phase 1 Container Contracts

Packet: `P1-CONTAINERS-001`

`hala_containers` provides the smallest domain-neutral container contract layer for Phase 1. The crate separates shape metadata, row-major strided layout metadata, and non-owning typed views so downstream numeric code can depend on stable indexing and validation semantics without introducing ownership or math-domain assumptions, while a minimal set of support containers keeps runtime and ABI plumbing on the same frozen Rust surface.

## Components

- `Shape`: rank and per-axis extents with validated element-count computation.
- `StridedLayout`: row-major-compatible strided metadata plus storage-reach and sublayout derivation.
- `ArrayView` / `ArrayViewMut`: typed non-owning views over caller-managed storage.
- `ShapeCodec` / `LayoutCodec`: explicit metadata round-trip hooks for packet-boundary serialization.
- `ViewCodec`: explicit metadata-only encode hook over a view layout plus caller-supplied element storage; generic decode is outside this packet because reconstructing a view requires downstream ownership and borrow context.
- `RingQueue`: bounded FIFO queue with explicit overflow diagnostics for runtime/workspace hand-off paths.
- `SlotKey` / `StableSlotMap`: generational stable-handle storage for cache, registry, and cross-boundary object bookkeeping.
- `SmallBuffer`: inline-first tiny-sequence container for hot runtime and ABI helper paths that keeps the first `INLINE_CAP` items in-struct before spilling to heap-backed storage.

## Invariants

1. Shape extents must be non-zero for non-scalar shapes.
2. Shape element count must fit in `usize`.
3. Layout stride count must match shape rank.
4. Non-scalar strides must be non-zero.
5. Layout storage reach (`required_len`) must fit in `usize`.
6. View constructors reject buffers shorter than the layout reach.
7. Indexing checks rank and per-axis bounds before computing a linear offset.
8. Sublayout creation preserves parent strides while validating the requested sub-range.
9. Runtime validation failures reuse `hala_runtime::RuntimeError` with canonical `ErrorCode::InvalidArgument`.
10. Codec hooks may describe shape, layout, or view metadata, but they must not introduce format-specific behavior into `hala_containers`.
11. `ViewCodec` is intentionally encode-only in Phase 1. Reconstructing a view from encoded metadata is a downstream concern that must supply storage and borrow context outside `hala_containers`.
12. `RingQueue` capacity must be non-zero, and enqueue attempts against a full queue must fail with a diagnostic instead of silently changing queue semantics.
13. `StableSlotMap` keys are generational: removing a slot invalidates prior keys before the slot can be reused.
14. `SmallBuffer` preserves insertion order and slice semantics across the inline-to-spill transition; spilling must not reorder or drop elements.

## Row-major layout rules

`StridedLayout::row_major(shape)` derives strides from the trailing axis inward. For extents `[d0, d1, ..., dn]`, the last stride is `1`, and each preceding stride is the product of the extents to its right.

Example:

```rust
use hala_containers::{Shape, StridedLayout};

let shape = Shape::new(vec![2, 3, 4]).unwrap();
let layout = StridedLayout::row_major(shape).unwrap();
assert_eq!(layout.strides(), &[12, 4, 1]);
assert!(layout.is_contiguous_row_major());
```

## Immutable and mutable views

```rust
use hala_containers::{ArrayView, ArrayViewMut, Shape};

let data = [0, 1, 2, 3, 4, 5];
let view = ArrayView::row_major(&data, Shape::new(vec![2, 3]).unwrap()).unwrap();
assert_eq!(*view.get(&[1, 2]).unwrap(), 5);

let mut owned = [0, 1, 2, 3, 4, 5];
let mut view_mut = ArrayViewMut::row_major(&mut owned, Shape::new(vec![2, 3]).unwrap()).unwrap();
*view_mut.get_mut(&[0, 1]).unwrap() = 9;
assert_eq!(*view_mut.get(&[0, 1]).unwrap(), 9);
```

## Codec boundary hooks

`ShapeCodec` and `LayoutCodec` are the symmetric metadata round-trip seams in this packet. `ViewCodec` is the corresponding metadata-only seam for view state: callers may encode a layout together with the element storage snapshot they choose to surface, but `hala_containers` does not define a generic decode contract because it does not own storage or borrow context.

## Support containers

`RingQueue`, `StableSlotMap`, and `SmallBuffer` are Phase 1 support utilities that stay inside the same crate so runtime scheduling, object registries, and ABI-facing helper code can reuse the same error vocabulary and frozen Rust packaging boundary as the descriptor types. `RingQueue` is intentionally bounded, `StableSlotMap` intentionally invalidates stale keys through generational reuse, and `SmallBuffer` keeps tiny helper payloads inline until they outgrow the frozen inline capacity chosen by the caller.

Example hand-off path:

```rust
use hala_containers::{RingQueue, StableSlotMap};

let mut ready = RingQueue::with_capacity(2).unwrap();
let mut registry = StableSlotMap::new();

let task = registry.insert("runtime.asset/main");
ready.push_back(task).unwrap();

let handed_off = ready.pop_front().unwrap();
assert_eq!(registry.get(handed_off).unwrap(), &"runtime.asset/main");
```

## Source and bridge evidence

- codec seam source
  `rsrc/hala_containers/src/shape.rs`, `rsrc/hala_containers/src/layout.rs`, `rsrc/hala_containers/src/view.rs`
- support container source
  `rsrc/hala_containers/src/ring_queue.rs`, `rsrc/hala_containers/src/slot_map.rs`, `rsrc/hala_containers/src/small_buffer.rs`
- codec contract tests
  `rsrc/hala_containers/tests/codec_contract.rs`, `tests/phase1/containers/test_shape_layout.rs`
- container -> ffi bridge evidence
  `rsrc/hala-csrc-ffi/src/validation.rs`, `rsrc/hala-csrc-ffi/tests/contract_validation.rs`

## Boundary discipline

- Storage ownership remains outside `hala_containers`.
- Layout and shape are reusable metadata types and do not encode matrix/vector semantics.
- Codec traits define explicit serialization seams while keeping binary/text formats out of the core container crate.
- `ViewCodec` documents how view metadata crosses the packet boundary; downstream crates own any decode/rebuild logic that needs concrete buffers.
