# Phase 1 Benchmark and Reference Baseline

This document freezes the m10-owned lane07 benchmark/reference baseline as of
2026-03-22 after the dense-core Windows benchmark and the deterministic
stats/special benchmark harness were both promoted into the shared reference
entrypoint. lane07 records source-tree replay evidence, executable benchmark
artifacts, and dependency boundaries. lane06 packaging is now green through its
separate official installed-wheel regression gate; lane07 still does not own
that closure.

## Lane Boundary

- `lane06 = m9`: installed-package Windows build, bindings, packaging, and
  smoke-to-gate promotion.
- `lane07 = m10`: source-tree benchmark/reference replay, executable benchmark
  artifacts, accepted baseline packets, and dependency mapping.
- lane07 may consume lane06 evidence only as dependency context. It must not
  turn loader/path/package evidence into lane07 closure.

## Current Reference Status

Latest reference replay:

- Timestamp: `2026-03-22 14:45:21`
- Command:
  `powershell -ExecutionPolicy Bypass -File .\ops\scripts\run_phase1_reference_benchmark.ps1`
- `ReferenceStatus: passed`
- Benchmark kind: `reference-replay-layered`

The current lane07 artifact is now fully green inside its intended boundary:
the replay subset passes, the dense-core benchmark emits executable timing rows,
and the stats/special harness emits deterministic duration rows.

### Replay Status

| Step | Result |
| --- | --- |
| `python_phase1_contracts` | accepted contract packet, `30 tests passed` |
| `python_public_surface` | repo-root zero-arg replay, `3/3 passed`, `0.725s` |
| `native_reduction` | `7/7 passed`, `0.041s` |
| `native_blas1` | `7/7 passed`, `0.049s` |
| `native_dispatch` | `5/5 passed`, `0.051s` |

- `smokeReplay.durationSeconds = 0.866`
- `replayLayers.failedSubset = []`
- The older `hala.linalg` circular-import failure is no longer reproduced by
  the current repo-root public-surface replay.

### Benchmark Replay Status

| Step | Result |
| --- | --- |
| `native_dense_core_benchmark` | `passed`, `70` rows, AUTO ISA=`avx2`, modes=`auto/force_scalar`, kernels=`sum/asum/dot/nrm2/copy/scal/axpy` |
| `stats_special_benchmark` | `passed`, `6` rows, groups=`descriptive/distribution/hypothesis/multivariate/mixture/copula` |

- `benchmarkReplay.durationSeconds = 2.173`
- `blockers = []`
- lane07 therefore records a green replay layer plus executable benchmark-depth
  evidence, not just a replay-only subset.

## Dataset Profile

| Step | Source | Fixed dataset | Random seed |
| --- | --- | --- | --- |
| `python_phase1_contracts` | accepted Phase 1 contract packet | foundation + result-contracts + runtime-abi accepted 30-test source-tree packet | none |
| `python_public_surface` | `tests/test_hala_python.py` | repo-root zero-arg replay order `config_roundtrip -> global_config_hooks -> cp_tensor_import` | none |
| `native_reduction` | `tests/numeric/test_reduction.cpp` | fixed vectors + random oracle parity length `257` range `[-1e6, 1e6]` | `std::mt19937_64(123456789)` |
| `native_blas1` | `tests/numeric/test_blas1.cpp` | fixed vectors + random oracle parity length `129` range `[-1e4, 1e4]` | `std::mt19937_64(424242)` |
| `native_dispatch` | `tests/numeric/test_dispatch.cpp` | fixed compensated-sum / BLAS1 reference arrays plus size tiers `16/64/256/4096/1000000` | none |
| `native_dense_core_benchmark` | `tests/numeric/benchmark_dense_core.cpp` | per-kernel size tiers `16/64/256/4096/1000000` across AUTO and FORCE_SCALAR | none |
| `stats_special_benchmark` | `tests/stats/benchmark_stats_special.py` | deterministic descriptive/distribution/hypothesis/multivariate/mixture/copula cases | `numpy.random.seed(42)` where applicable |

## Upstream Benchmark Packets

### m4 Integrated Inputs

- source:
  `docs/phase1/numeric_kernel_packet_dense_core.md`,
  `tests/numeric/test_blas1.cpp`,
  `tests/numeric/test_dispatch.cpp`
- integration mode:
  dataset metadata is now promoted into executable per-tier timing rows and
  AUTO vs FORCE_SCALAR ISA comparisons
- retained metadata:
  `dense_core_blas1_random_oracle`,
  `dense_core_dispatch_public_abi`,
  `dense_core_size_tiers`

### m5 Integrated Inputs

- source:
  `tests/test_stats.py`,
  `tests/test_stats_advanced.py`
- integration mode:
  dataset, seed, and expected mapping are now promoted into a runnable
  stats/special benchmark harness with duration output
- retained metadata:
  `stats_descriptive_reference`,
  `stats_hypothesis_reference`,
  `stats_mixture_copula_reference`

## Lane06 Dependency Note

lane07 currently depends on:

- loader/package artifact:
  `workspace/storage/team/phase1_windows_loader_probe_20260322.json`
- installed-package smoke artifact:
  `workspace/storage/team/phase1_installed_package_smoke_20260322.json`
- installed-wheel regression artifact:
  `workspace/storage/team/phase1_windows_regression_gate_20260322.json`
- current lane06 dependency facts:
  `packaged native artifacts = 6`,
  `missing hala_c candidates = 38`,
  `installed-package smoke = passed`,
  `windows regression gate = passed`

This remains dependency context only. It is not lane07 completion evidence.

## Supporting Source-Tree Smoke

The paired source-tree smoke artifact is still the shared substrate for the
reference replay boundary:

- Timestamp: `2026-03-22 14:22:25`
- Artifact:
  `workspace/storage/team/phase1_smoke_reference_20260322.json`
- `bundleType=smoke-harness`
- `gateStatus=partial`
- `overallStatus=passed`
- current step counts:
  `python_phase1_contracts = 39 tests`,
  `python_public_surface = 22 tests`,
  `native_reduction = 7/7`,
  `native_blas1 = 7/7`,
  `native_dispatch = 5/5`

This source-tree smoke evidence remains the replay substrate for lane07, but it
is now paired with executable benchmark artifacts rather than open benchmark
gaps.

## Target Machine Profile

Reference host recorded in the current benchmark JSON artifact:

- Hostname: `DESKTOP-IJU7655`
- OS: `Microsoft Windows 11 Professional Workstations`
- Version: `10.0.26100`
- Build: `26100`
- Architecture: `64-bit`
- CPU: `12th Gen Intel(R) Core(TM) i5-12600KF`
- Physical cores: `10`
- Logical processors: `16`
- Max clock: `2000 MHz`
- Visible memory: `31.84 GiB`
- Python: `3.12.8`

## Artifact Paths

Current lane07 artifacts:

- `logs/20260322_phase1_benchmark.txt`
- `workspace/storage/team/phase1_benchmark_reference_20260322.json`
- `ops/benchmarks/p1_numeric_dense_core_windows_reference.csv`
- `ops/benchmarks/p1_stats_special_windows.csv`
- `ops/benchmarks/p1_stats_special_windows.json`
- `logs/20260322_phase1_smoke.txt`
- `workspace/storage/team/phase1_smoke_reference_20260322.json`

lane07 dependency artifacts:

- `workspace/storage/team/phase1_windows_loader_probe_20260322.json`
- `workspace/storage/team/phase1_installed_package_smoke_20260322.json`
- `workspace/storage/team/phase1_windows_regression_gate_20260322.json`

## Replay Entry Points

```powershell
powershell -ExecutionPolicy Bypass -File .\ops\scripts\run_phase1_reference_benchmark.ps1
python -m unittest tests.test_phase1_foundation tests.test_phase1_result_contracts tests.test_phase1_runtime_abi
python - < repo-root zero-arg public surface replay
```

## Residual Risks

- lane07 is now green inside its intended scope, but it remains source-tree
  evidence only and does not replace installed-package Windows regression
  gating.
- lane06 installed-package smoke is passed, but it remains dependency context
  only and does not change lane07 ownership boundaries.
- `run_phase1_smoke.ps1` remains a source-tree smoke harness by design; the
  official controlled-venv gate now lives in
  `ops/scripts/run_phase1_windows_regression_gate.ps1`.
