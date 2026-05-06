# `hala_dense_vector_scal` Benchmark

Date: March 22, 2026

This benchmark exists to satisfy the Phase 1 acceleration acceptance check with one narrow, public-C-ABI starter fast path. Reductions remain intentionally scalar-stable; the benchmarked dispatch target is `hala_dense_vector_scal`.

## Commands

Build and run the AVX2-enabled lane:

```powershell
cmake --build build_numeric_agent --target accel_benchmark_scal
.\build_numeric_agent\accel_benchmark_scal.exe
```

Build and run the AVX2-disabled verification lane:

```powershell
cmake -S . -B .tmp/accel_off -G "MinGW Makefiles" -DHALA_BUILD_TESTS=ON -DHALA_BUILD_PYTHON=OFF -DHALA_BUILD_RUST=OFF -DHALA_BUILD_ZIG=OFF -DHALA_ENABLE_AVX2=OFF -DHALA_ENABLE_AVX512=OFF
cmake --build .tmp/accel_off --target accel_benchmark_scal
.\.tmp\accel_off\accel_benchmark_scal.exe
```

## Recorded Output

### AVX2-enabled build (`build_numeric_agent`)

| length | iterations | auto_isa | auto_ms | scalar_ms | speedup | auto_ns_per_elem | scalar_ns_per_elem |
| ---: | ---: | :--- | ---: | ---: | ---: | ---: | ---: |
| 16 | 131072 | avx2 | 0.659 | 0.826 | 1.25x | 0.314 | 0.394 |
| 64 | 131072 | avx2 | 1.490 | 3.127 | 2.10x | 0.178 | 0.373 |
| 256 | 65536 | avx2 | 1.946 | 4.540 | 2.33x | 0.116 | 0.271 |
| 4096 | 4096 | avx2 | 1.658 | 3.667 | 2.21x | 0.099 | 0.219 |
| 1000000 | 64 | avx2 | 13.097 | 28.494 | 2.18x | 0.205 | 0.445 |

### AVX2-disabled build (`.tmp/accel_off`)

| length | iterations | auto_isa | auto_ms | scalar_ms | speedup | auto_ns_per_elem | scalar_ns_per_elem |
| ---: | ---: | :--- | ---: | ---: | ---: | ---: | ---: |
| 16 | 131072 | sse2 | 0.691 | 1.267 | 1.84x | 0.329 | 0.604 |
| 64 | 131072 | sse2 | 1.478 | 3.873 | 2.62x | 0.176 | 0.462 |
| 256 | 65536 | sse2 | 2.881 | 4.262 | 1.48x | 0.172 | 0.254 |
| 4096 | 4096 | sse2 | 2.283 | 3.327 | 1.46x | 0.136 | 0.198 |
| 1000000 | 64 | sse2 | 16.786 | 20.801 | 1.24x | 0.262 | 0.325 |

## Notes

- The `HALA_ENABLE_AVX2=OFF` lane is important: it proves the build option now clamps AUTO dispatch away from AVX2 while preserving a deterministic fallback on x86_64.
- AVX-512-capable machines still resolve through the AVX2 microkernel in this packet because no dedicated AVX-512 kernel is checked in yet.
