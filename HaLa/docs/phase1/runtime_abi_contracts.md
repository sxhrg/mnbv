# Phase 1 Runtime and ABI Contracts

Packet: `P1-RUNTIME-ABI-001`

This packet freezes the smallest shared runtime and cross-language ABI surface that Phase 1 work is allowed to depend on. It exists to stop Python, C/C++, and Rust from inventing parallel ownership, error, or array-layout rules while tasks 01 and 02 are in flight.

## Runtime boundary

- `hala.core.backend.Backend` is the Phase 1 Python runtime gateway.
- `hala.core.runtime` is the Phase 1 Python contract mirror for shared runtime objects that also exist in `hala_runtime`.
- `hala.core.backend.Backend.initialize()` must allow `AUTO` and `python` to resolve to the in-process Python backend even when optional symbolic helpers are unavailable.
- `hala_runtime::ErrorCode` is the canonical Rust-side code family for shared runtime work.
- `hala_runtime::RuntimeError` carries the stable code, message, and string context map.
- `hala_runtime::AllocRequest`, `Allocation`, and `Allocator` define the ownership and alignment contract for shared allocations.
- `AllocRequest` must enforce the shared `HALA_ALIGNMENT = 64` requirement mirrored from `csrc/include/hala_platform.h`.
- `hala_runtime::CancellationToken` and `TaskOutcome` define the shared execution and cooperative-cancellation boundary.
- `TaskOutcome::Cancelled` must preserve a `RuntimeError` payload so cooperative cancellation keeps code/message/context instead of dropping execution metadata.
- `hala_runtime::LayeredConfig`, `ConfigLayer`, and `ConfigLayerKind` freeze responsibility, precedence, and validation rules for layered runtime configuration state.
- `hala_runtime::FeatureRegistry`, `FeatureGate`, and `FeatureDecision` govern opt-in/opt-out feature staging and override semantics shared by python and native clients.
- `hala.core.runtime.AbiInfoSnapshot`, `HandleSnapshot`, and `FfiTypeDescriptor` mirror the frozen Topic 02 ABI review objects on the Python surface without creating a second ownership model.
- `hala.core.runtime.HandleTypeTag`, `PluginDescriptorSnapshot`, `handle_type_name()`, and `runtime_version_text()` expose the remaining Topic 02 naming/plugin/lifecycle review surface without letting Python invent a parallel ownership path.
- `hala_runtime::ObjectId`, `StableRef`, and related parsers run identity and canonical URI semantics for shared runtime assets.
- `hala_runtime::LifecycleMachine` and `LifecycleState` encapsulate the common component lifecycle state machine that every runtime object must obey.
- `hala_runtime::WarningSetSnapshot`, `WarningEntry`, and `WarningLevel` freeze the warning-buffer semantics mirrored from `hala_warning_set_t`.
- `hala_runtime::CrashEvidence` freezes the runtime crash-capture object that carries stack, memory, and last-error evidence.
- `hala_runtime::DiagnosticSnapshot` freezes the runtime-wide diagnostic snapshot that combines memory, context, warning, cancel-token, and uptime counters.
- `hala_runtime::SemanticVersion`, `CompatibilityWindow`, and `MigrationTag` keep runtime versioning compatible across minor releases and document approved upgrade paths.

## Runtime asset linkage

- `ErrorCode` / `RuntimeError`
  source: `rsrc/hala_runtime/src/error.rs`
  tests: `rsrc/hala_runtime/tests/error_contract.rs`, `rsrc/hala_runtime/tests/runtime_surface_contract.rs`
- `AllocRequest` / `Allocation` / `Allocator`
  source: `rsrc/hala_runtime/src/alloc.rs`
  tests: `rsrc/hala_runtime/tests/allocator_contract.rs`, `rsrc/hala_runtime/tests/runtime_surface_contract.rs`
- `CancellationToken` / `TaskOutcome`
  source: `rsrc/hala_runtime/src/exec.rs`
  tests: `rsrc/hala_runtime/tests/exec_contract.rs`, `rsrc/hala_runtime/tests/runtime_surface_contract.rs`
- `LayeredConfig` / `ConfigLayer` / `ConfigLayerKind`
  source: `rsrc/hala_runtime/src/config.rs`
  tests: `rsrc/hala_runtime/tests/config_contract.rs`, `rsrc/hala_runtime/tests/runtime_surface_contract.rs`
- `FeatureRegistry` / `FeatureGate` / `FeatureDecision`
  source: `rsrc/hala_runtime/src/feature.rs`
  tests: `rsrc/hala_runtime/tests/feature_contract.rs`, `rsrc/hala_runtime/tests/runtime_surface_contract.rs`
- `ObjectId` / `StableRef`
  source: `rsrc/hala_runtime/src/identity.rs`
  tests: `rsrc/hala_runtime/tests/identity_contract.rs`, `rsrc/hala_runtime/tests/runtime_surface_contract.rs`
- `LifecycleMachine` / `LifecycleState`
  source: `rsrc/hala_runtime/src/lifecycle.rs`
  tests: `rsrc/hala_runtime/tests/lifecycle_contract.rs`, `rsrc/hala_runtime/tests/runtime_surface_contract.rs`
- `WarningSetSnapshot` / `WarningEntry` / `WarningLevel`
  source: `rsrc/hala_runtime/src/diagnostics.rs`
  tests: `rsrc/hala_runtime/tests/diagnostics_contract.rs`, `rsrc/hala_runtime/tests/runtime_surface_contract.rs`
- `CrashEvidence`
  source: `rsrc/hala_runtime/src/diagnostics.rs`
  tests: `rsrc/hala_runtime/tests/diagnostics_contract.rs`, `rsrc/hala_runtime/tests/runtime_surface_contract.rs`
- `DiagnosticSnapshot`
  source: `rsrc/hala_runtime/src/diagnostics.rs`
  tests: `rsrc/hala_runtime/tests/diagnostics_contract.rs`, `rsrc/hala_runtime/tests/runtime_surface_contract.rs`
- `SemanticVersion` / `CompatibilityWindow` / `MigrationTag`
  source: `rsrc/hala_runtime/src/version.rs`
  tests: `rsrc/hala_runtime/tests/version_contract.rs`, `rsrc/hala_runtime/tests/runtime_surface_contract.rs`
- crate-root runtime exports
  source: `rsrc/hala_runtime/src/lib.rs`
  tests: `rsrc/hala_runtime/tests/runtime_surface_contract.rs`

## C ABI boundary

- `csrc/include/hala.h` is the umbrella include surface for the installed Phase 1 runtime/ABI/memory headers.
- `csrc/include/hala_runtime.h` is the authoritative C runtime contract for status codes, error objects, cancel tokens, warning sets, crash evidence, and diagnostic snapshots.
- `hala_status_t` stays a fixed-width signed 32-bit transport type so extended runtime and ABI status families do not depend on compiler-specific enum ranges.
- `csrc/include/hala_abi.h` is the authoritative C ABI contract for version signatures, opaque handles, destructor registration, and FFI conversion tables.
- `hala_handle_t.generation` is a live-handle token, not advisory metadata; copied handles that share the same token must fail validation after any copy is released.
- `hala_handle_validate()` must reject stale copied handles once the generation token has been released, while independently created shared or borrowed handles keep their own valid generation token.
- `csrc/include/hala_memory.h` is the public aligned-allocation and arena/pool compatibility contract used by core native code.
- `csrc/include/hala_mempool.h` is the public Topic 03 memory-pool contract for page pools, object pools, device leases, leak tracking, and fragmentation statistics.
- `csrc/include/hala_array.h` is the authoritative C array ABI.
- `hala_array_t` stores `shape` and `strides` inline as fixed-size arrays using `HALA_MAX_NDIM`.
- `hala_array_t.base` is the view-ownership link for non-owning array views.
- `csrc/include/hala_ops.h` defines reduction signatures with explicit `keepdims`.
- `csrc/include/hala_linalg.h` defines decomposition result structs and their free functions.
- `csrc/tests/test_runtime.c`, `csrc/tests/test_abi.c`, and `csrc/tests/test_mempool.c` are the native validation surfaces that must stay aligned with the installed public headers and the root build graph.
- `csrc/tests/test_abi.c` and `csrc/tests/test_array.c` must cover stale-copy rejection so Topic 02 generation semantics stay executable instead of living only in comments.
- `csrc/tests/test_plugin_fixture.c`, `test_plugin_bad_abi_fixture.c`, and `test_plugin_loader.c` are the Topic 02 plugin-loader smoke surfaces that prove the host accepts compatible plugins and rejects ABI-major drift.
- `csrc/tests/test_hala_header_surface.c` is the umbrella-header replay that proves the installed Phase 1 runtime/ABI/memory surface can be consumed through `hala.h` without private-header fallbacks.

## Rust fallback boundary

- `hala_runtime` owns the shared error, allocation, and execution lifecycle contracts used by the Phase 1 fallback path.
- `rsrc/hala-common/src/ffi.rs` is the manual fallback snapshot that must match the C headers.
- `rsrc/hala-common/src/array.rs` is the safe wrapper that consumes that snapshot.
- `rsrc/hala-common/src/abi.rs` snapshots `hala_abi_info_t`, `hala_handle_t`, and `hala_ffi_type_desc_t` into read-only Rust bridge objects.
- `rsrc/hala-common/src/abi.rs` also mirrors handle type names, plugin descriptors, and runtime version text as read-only review surfaces.
- `rsrc/hala-common/src/memory.rs` snapshots `hala_device_lease_t` and `hala_frag_stats_t` into read-only Rust bridge objects.
- `rsrc/hala-common` fallback entry points must surface validation failures through `hala_runtime::RuntimeError` instead of silently trusting caller-provided dimensions.
- The fallback snapshot must not treat inline `shape` and `strides` storage as heap pointers.
- The fallback snapshot must preserve the current function signatures for `hala_array_full`, `hala_array_slice`, reductions, `hala_dot`, and linalg result structs.
- Safe slice export from `rsrc/hala-common/src/array.rs` must reject any array whose `hala_array_t.base` is non-null; Phase 1 does not allow base-backed views to escape as Rust slices, even when the view is contiguous row-major.
- `hala-common::AbiInfoSnapshot`, `FfiTypeDescriptor`, `HandleSnapshot`, and `FragmentationStats` are read-only review surfaces; they do not create a second ownership or allocator model.

## Cross-packet references

- `hala_containers` is not part of the `P1-RUNTIME-ABI-001` Rust surface.
- Runtime ABI review must still reference `P1-CONTAINERS-001` and `P1-DESCRIPTORS-001` for shape/layout/view metadata rules that touch `hala_array_t.shape`, `hala_array_t.strides`, and `hala_array_t.base`.
- `P1-MEMPOOL-FOUNDATION-001` and `docs/phase1/memory_pool_contracts.md` own the formal page-pool/object-pool/lease/leak/fragmentation contracts. They remain adjacent evidence for runtime work but do not expand this packet boundary.
- `docs/phase1/container_contracts.md` and `docs/phase1/descriptor_contracts.md` remain the authoritative documents for those metadata contracts.
- `rsrc/hala_containers/src/lib.rs`, `shape.rs`, `layout.rs`, and `view.rs` are reviewed only as cross-packet evidence; they do not expand the runtime packet boundary.

## Drift rules

1. If a C header changes, `ffi.rs` and `array.rs` must be updated in the same milestone.
2. If a Rust runtime or fallback wrapper contract changes, Phase 1 docs and manifest assets must be updated in the same milestone.
3. If a `hala_runtime` contract changes, `foundation_manifest()["runtime_abi_contracts"]`, `tests/test_phase1_runtime_abi.py`, and this document must be updated in the same milestone.
4. Reviewer sign-off requires a runnable test or source-level contract check that catches ABI drift without relying on memory.
5. If the public native runtime/ABI/memory header surface changes, `csrc/include/hala.h`, `CMakeLists.txt`, the native tests, the manifest C surface, and this document must be updated in the same milestone.
