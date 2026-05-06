# Phase 1 Numeric Kernel Packet: Dense Core

`P1-NUMERIC-001` establishes the first correctness-first dense vector kernel pack for HaLa Phase 1. This packet is intentionally narrow: contiguous `float64` 1-D views, scalar semantics as the source of truth, and a SIMD dispatch seam that must remain behaviorally identical to the scalar baseline.

## Scope

- Reductions: `sum`, `asum`, `nrm2`, `dot`
- BLAS-1 primitives: `copy`, `scal`, `axpy`
- Buffer contract: pointer, length, dtype, mutability
- Dtype support in this packet: `HALA_F64` only
- Layout support in this packet: contiguous dense vectors only

## Buffer Contract

- `hala_dense_vector_view_t` describes an immutable dense vector.
- `hala_dense_vector_view_mut_t` describes a mutable dense vector.
- `length == 0` is valid and returns BLAS-style zero or no-op behavior.
- `data == NULL` is accepted only when `length == 0`.
- Negative lengths return `HALA_ERR_INVALID_ARG`.
- Unsupported dtypes return `HALA_ERR_DTYPE`.
- Missing view structs, output pointers, or positive-length buffers with `NULL` data return `HALA_ERR_NULL_PTR`.
- Length mismatches in binary kernels return `HALA_ERR_INVALID_ARG`.

## Reduction Semantics

- `sum` uses compensated summation for finite values.
- `asum` sums `abs(x_i)` with compensated summation for finite values.
- `dot` uses compensated summation over finite products.
- `nrm2` uses the scaled sum-of-squares algorithm so large vectors do not overflow or underflow spuriously.
- Empty vectors return `0.0` for all four reductions.

## NaN and Infinity Rules

| Kernel | NaN input | `+Inf` only | `-Inf` only | Mixed `+Inf` and `-Inf` |
| --- | --- | --- | --- | --- |
| `sum` | `NaN` | `+Inf` | `-Inf` | `NaN` |
| `asum` | `NaN` | `+Inf` | `+Inf` | `+Inf` |
| `dot` | `NaN` product wins, including `0 * Inf` | `+Inf` if all infinite products are positive | `-Inf` if all infinite products are negative | `NaN` |
| `nrm2` | `NaN` | `+Inf` | `+Inf` | `+Inf` |

`copy`, `scal`, and `axpy` do not special-case exceptional values; they follow ordinary IEEE-754 arithmetic.

## SIMD Dispatch Boundary

- `csrc/numeric/simd/dispatch.h` remains the only acceleration seam in this packet.
- `csrc/numeric/simd/dispatch.cpp` now builds a concrete dispatch table for reductions plus `copy/scal/axpy`.
- `sum`, `asum`, `dot`, and `nrm2` always route through the scalar-stable math helpers so AUTO and FORCE_SCALAR stay numerically aligned.
- `scal` and `axpy` may resolve to SSE2, AVX2, or NEON implementations, but they must preserve the same public C ABI results as the scalar path.
- Public `hala_dense_vector_axpy()` rejects partially overlapping `x` and `y` views with `HALA_ERR_INVALID_ARG`; exact aliasing (`x == y`) remains valid and is interpreted as `y *= (alpha + 1)`.

## Internal Contract Helpers

- `csrc/numeric/dense_vector_internal.h` centralizes immutable/mutable dense-vector validation and overlap detection for the Phase 1 `float64` dense-core ABI.
- `csrc/numeric/reduction.cpp` and `csrc/numeric/blas1.cpp` now consume the same helper layer so null, dtype, negative-length, and aliasing policy do not drift between kernels.

## Validation Coverage

The packet test suite covers:

- empty and explicit singleton behavior
- fixed small vectors with exact expected values
- mixed-magnitude adversarial inputs for compensated summation
- stable `nrm2` on very large magnitudes
- NaN and Infinity propagation rules
- null pointer, dtype mismatch, negative length, and length mismatch errors
- `axpy` exact-alias acceptance plus partial-overlap rejection at the public C ABI boundary
- AUTO vs FORCE_SCALAR API-level regression on the public dense-vector entry points
- dispatch smoke coverage through `build_numeric_smoke/test_blas1.exe`, `build_numeric_smoke/test_reduction.exe`, and `build_numeric_agent/test_dispatch.exe`
- seeded random parity checks against long-double or direct scalar oracles
- optional trusted BLAS parity for `asum`, `dot`, `nrm2`, `copy`, `scal`, and `axpy` when `HALA_WITH_TRUSTED_BLAS=ON` and `cblas.h` plus a BLAS library are available

## Benchmark Verification

- `tests/accel/benchmark_scal.cpp` now benchmarks the starter SIMD fast path (`hala_dense_vector_scal`) against the public `FORCE_SCALAR` baseline at sizes `16`, `64`, `256`, `4096`, and `1e6`.
- A MinGW x86_64 run on March 22, 2026 recorded AUTO=`avx2` speedups between `1.25x` and `2.33x`, including `2.18x` at length `1e6`.
- The matching `HALA_ENABLE_AVX2=OFF` build now resolves AUTO to `sse2` and still preserves a deterministic non-AVX2 fallback, with recorded speedups between `1.24x` and `2.62x`.
- Recorded evidence lives in `docs/accel/scal_benchmark.md`.
- `tests/numeric/benchmark_dense_core.cpp` adds a packet-scoped Windows benchmark harness that records per-kernel, per-size, and per-SIMD-mode rows for `sum`, `asum`, `dot`, `nrm2`, `copy`, `scal`, and `axpy`.
- The dense-core harness writes CSV output to `ops/benchmarks/p1_numeric_dense_core_windows.csv` by default and uses `QueryPerformanceCounter` with warmup plus measured iterations.
- An integrated `build_numeric_agent` reconfigure/build on March 22, 2026 produced runnable `benchmark_dense_core`, `test_blas1`, `test_reduction`, and `test_dispatch` targets; the three test executables passed and the benchmark emitted `ops/benchmarks/p1_numeric_dense_core_windows.csv` with AUTO=`avx2` and `FORCE_SCALAR` rows for every in-scope kernel/size pair.
- The same host was probed with `HALA_WITH_TRUSTED_BLAS=ON`; because neither BLAS nor `cblas.h` was installed, CMake emitted the expected configure-time skip message for `test_trusted_blas_parity` instead of failing the packet build.
