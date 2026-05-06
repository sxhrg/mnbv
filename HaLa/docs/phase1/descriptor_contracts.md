# Phase 1 Descriptor Contracts

Packet: `P1-DESCRIPTORS-001`

This packet freezes the shared descriptor layer for tasks 01 and 02. Python exposes the public descriptor objects, while Rust freezes the shape/layout/view substrate they map onto.

## Rust substrate

- `hala_containers::Shape`: validated extents and element-count semantics.
- `hala_containers::StridedLayout`: row-major-compatible stride metadata plus reachable-storage validation.
- `hala_containers::ArrayView` and `ArrayViewMut`: non-owning typed views over caller-managed storage.
- `hala_containers::ShapeCodec` and `LayoutCodec`: metadata round-trip seams shared with the container packet.
- `hala_containers::ViewCodec`: metadata-only encode seam for views. It is not a generic decode contract because rebuilding a view requires downstream storage and borrow context.

## Python descriptor families

- `DenseDescriptor`
- `SparseDescriptor`
- `ViewDescriptor`
- `DeviceBufferHandle`
- `BatchLayout`

## Shared invariants

1. Dense and view descriptors report stable shape, dtype, stride, contiguity, and diagnostics fields.
2. Sparse descriptors report shape, `nnz`, density, format, device identity, and diagnostics fields.
3. Device buffer handles report storage kind, device identity, byte size, mutability, and ownership source.
4. Batch layouts split `batch_shape` and `sample_shape` without inventing algorithm-specific semantics.
5. Python wrappers such as `hala.numeric.Matrix` and `hala.sparse.SparseMatrix` must reuse this shared descriptor layer instead of shipping one-off metadata paths.

## Cross-language rule

Rust freezes the shape/layout/view substrate and its packet-boundary codec semantics. Python freezes the public descriptor surface. Any new numeric, linalg, or sparse work must route through these contracts rather than inventing parallel metadata objects.
