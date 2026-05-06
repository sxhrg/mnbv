# P1-ACCEL-001

This directory hosts the narrow Phase 1 CPU acceleration seam.

- ISA query surface lives in `csrc/accel/cpu_isa.h`.
- Numeric kernels remain in `csrc/numeric/` and opt into acceleration through `csrc/numeric/simd/dispatch.h`.
- Reduction entry points stay pinned to scalar-stable helpers so AUTO and `FORCE_SCALAR` remain numerically aligned.
- The checked-in benchmarked starter fast path is `hala_dense_vector_scal`; `hala_dense_vector_axpy` shares the same dispatch seam and deterministic fallback policy.
- Unsupported or compile-disabled ISAs must resolve downward deterministically. On March 22, 2026, an `HALA_ENABLE_AVX2=OFF` x86_64 build resolved AUTO to `sse2`, not `avx2`.
- Microbenchmark harness: `tests/accel/benchmark_scal.cpp`.
- Recorded benchmark evidence: `docs/accel/scal_benchmark.md`.
