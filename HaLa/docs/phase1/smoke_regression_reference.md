# Phase 1 Smoke and Regression Reference

This document freezes the current smoke bundle for the shared Phase 1 baseline.
It is intentionally small. The goal is to catch contract drift in the shared
runtime/container/result/kernel path before broader domain suites are promoted.

## Scope Mapping

- Plan 02 shared substrate:
  `tests.test_phase1_foundation`,
  `tests.test_phase1_result_contracts`,
  `tests.test_phase1_runtime_abi`,
  and the public-surface smoke functions in `tests/test_hala_python.py`.
- Plan 03 numeric kernels:
  `build_numeric_smoke/test_reduction.exe`,
  `build_numeric_smoke/test_blas1.exe`,
  `build_numeric_agent/test_dispatch.exe`.
- Plan 04 linalg/tensor/sparse result contracts:
  covered indirectly by the Phase 1 result-contract suite through sparse
  factorization, sparse spectral workflows, tensor decomposition, and tensor
  completion result objects.

## Reproduction

Run the following command from the repository root:

```powershell
powershell -ExecutionPolicy Bypass -File .\ops\scripts\run_phase1_smoke.ps1
```

This script is intentionally a `smoke-harness`, not a full regression or
installed-package gate. It runs against the source tree plus existing native
test executables and is meant to catch shared-substrate drift early.
The public-surface portion only executes top-level `test_*` functions that do
not require pytest fixtures. Fixture-bound tests are logged as skipped so the
bundle stays reproducible without promoting this script to a pytest runner.

The script writes:

- raw text output to `logs/20260322_phase1_smoke.txt`
- machine-readable summary to
  `workspace/storage/team/phase1_smoke_reference_20260322.json`

For the current duration/reference replay baseline, run:

```powershell
powershell -ExecutionPolicy Bypass -File .\ops\scripts\run_phase1_reference_benchmark.ps1
```

That benchmark wrapper refreshes the smoke artifacts above and also writes:

- raw text output to `logs/20260322_phase1_benchmark.txt`
- machine-readable summary to
  `workspace/storage/team/phase1_benchmark_reference_20260322.json`

## Current Reference Result

Reference date: 2026-03-22

- `python_phase1_contracts`: passed
  `tests.test_phase1_foundation`,
  `tests.test_phase1_result_contracts`,
  and `tests.test_phase1_runtime_abi` completed with 39 passing tests.
- `python_public_surface`: passed
  22 zero-argument public-surface smoke functions from
  `tests/test_hala_python.py` executed by direct import and covered top-level
  exports, backend probes, config hooks, numeric/linalg/signal/sparse surface
  imports, and packet/backend metadata visibility.
  Fixture-bound tests remain logged as skipped because this harness does not
  provide pytest fixtures.
- `native_reduction`: passed
  `hala_numeric_reduction` reported 7/7 checks passing.
- `native_blas1`: passed
  `hala_numeric_blas1` reported 7/7 checks passing.
- `native_dispatch`: passed
  `hala_numeric_dispatch` reported 5/5 checks passing.

## Known Gaps

- The baseline shell does not provide global `numpy`, so the smoke script adds
  `build_py_validation` to `PYTHONPATH` on purpose.
- The baseline shell does not provide `pytest`, so suites such as
  `tests/test_numeric.py` are not part of this reference bundle yet.
- This smoke bundle is a shared-substrate gate, not a substitute for the
  broader domain, benchmark, or Windows packaging validation lanes.
- Fixture-bound public-surface tests remain outside this direct-import harness
  until they are promoted to a pytest-managed validation entry.
- The benchmark wrapper currently records replay durations for this deterministic
  smoke bundle; it is not a throughput claim for installed-package binaries.
- Installed-package Windows smoke still depends on the m9 packaging entrypoint.
- The promoted dense-core and stats/special benchmark harnesses now live in the
  paired reference benchmark wrapper, not in this smoke-only entrypoint.
