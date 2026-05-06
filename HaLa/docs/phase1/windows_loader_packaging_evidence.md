# Phase 1 Windows Loader and Packaging Evidence

This document records the current official lane06 packaging evidence on a
Windows-first validation host as of 2026-03-22. The controlled-venv
installed-wheel regression gate is now green; this document freezes the
loader, search-path, and installed-package facts that justify that lane06
state.

## Reproduction Commands

Run the following commands from the repository root:

```powershell
powershell -ExecutionPolicy Bypass -File .\ops\scripts\run_phase1_smoke.ps1
powershell -ExecutionPolicy Bypass -File .\ops\scripts\run_phase1_reference_benchmark.ps1
powershell -ExecutionPolicy Bypass -File .\ops\scripts\run_phase1_installed_package_smoke.ps1 -WheelPath .\dist\hala-0.2.0.dev0-cp312-cp312-win_amd64.whl
powershell -ExecutionPolicy Bypass -File .\ops\scripts\run_phase1_windows_regression_gate.ps1 -WheelPath .\dist\hala-0.2.0.dev0-cp312-cp312-win_amd64.whl
powershell -ExecutionPolicy Bypass -File .\ops\scripts\run_phase1_windows_loader_probe.ps1
```

Current 2026-03-22 artifacts:

- `logs/20260322_phase1_smoke.txt`
- `workspace/storage/team/phase1_smoke_reference_20260322.json`
- `logs/20260322_phase1_benchmark.txt`
- `workspace/storage/team/phase1_benchmark_reference_20260322.json`
- `logs/20260322_phase1_installed_package_smoke.txt`
- `workspace/storage/team/phase1_installed_package_smoke_20260322.json`
- `logs/20260322_phase1_windows_regression_gate.txt`
- `workspace/storage/team/phase1_windows_regression_gate_20260322.json`
- `logs/20260322_phase1_windows_loader_probe.txt`
- `workspace/storage/team/phase1_windows_loader_probe_20260322.json`

## Loader Result

Reference date: 2026-03-22

- `src/hala/_bindings.py`, `src/hala/_c_bridge.py`, and
  `src/hala/backends/_clib.py` all import successfully under
  `PYTHONPATH=build_py_validation;src`.
- `hala._bindings.available_backends()` reports
  `c_ctypes=True`, `c_pybind=True`, `rust=False`, `zig=False`.
- `hala._bindings.get_best_backend()` returns `c_pybind`.
- `hala._c_bridge.is_available()` returns `True`.
- `hala.backends._clib.available()` returns `True`.
- `hala.backends._clib.get_lib()` returns a live library handle.

The current source-tree loader path therefore resolves to a native backend on
the reference host instead of falling back to the pure-Python path.

## Exception Semantics

- A direct invalid-path probe was run by setting `HALA_LIB_PATH` to an invalid
  target before importing the loader modules.
- The result remained:
  `bridge_available=True`, `clib_available=True`,
  `clib_get_lib_is_none=False`.
- The current runtime semantics therefore fall through to another valid search
  candidate rather than failing hard when `HALA_LIB_PATH` points at a bad DLL.

This is acceptance evidence for current behavior, not an endorsement of silent
fallback as the final contract.

## Search Path and Install Alignment

- The ctypes loader currently probes `39` concrete `hala_c` candidate paths
  across source-tree build directories, package-local directories, and the
  `HALA_LIB_PATH` override.
- `38` candidate paths are absent on the reference host and `1` currently
  resolves:
  `src/hala/libhala_c.dll`.
- `src/hala` currently contains `6` native artifacts:
  `_hala_core.cp312-win_amd64.pyd`,
  `libhala_c.dll`,
  `libhala_core.dll`,
  `libgcc_s_seh-1.dll`,
  `libstdc++-6.dll`,
  and `libwinpthread-1.dll`.
- `setup.py` now routes the Python package directory and runtime directory,
  prunes `__pycache__` / `.pyc` payloads before wheel build, and carries the
  `rsrc` tree into the installed wheel under `Lib/rsrc/...`.
- `cmake/HalaPython.cmake` resolves the Python artifact directory, applies
  package-local output directories to both `hala_c` and `_hala_core`, and the
  CMake graph now defines and installs `_hala_core`.
- The current path-alignment probe also records explicit install intent for
  `hala_c`, the Rust module, and the Zig shared library.
- The root CMake graph currently carries one Python-package
  `install(TARGETS hala_c ...)` stanza and one non-Python install stanza, and
  those branches remain mutually exclusive under `if(HALA_BUILD_PYTHON)`.

The packaging graph now shows package-local alignment intent for C, pybind,
Rust, Zig, and runtime resource payloads, and that intent is backed by an
installed-package smoke pass rather than source inspection alone.

## Installed-Package Smoke Evidence

The standalone installed-package smoke now passes as a repeatable lane06 probe.
The latest observed artifact is
`workspace/storage/team/phase1_installed_package_smoke_20260322.json`
with timestamp `2026-03-22 16:15:39`.

- wheel artifact:
  `dist/hala-0.2.0.dev0-cp312-cp312-win_amd64.whl`
- wheel payload:
  `entry_count=717`,
  `native_entry_count=6`,
  `pyc_entry_count=0`
- installed package before import:
  `native_entry_count=6`,
  `pyc_entry_count=0`
- installed smoke `overallStatus=passed`
- passed installed-package probes:
  `package_location`,
  `top_level_exports`,
  `backend_probe`,
  `foundation_probe`,
  `classic_control_probe`,
  `bio_sequence_probe`,
  `linalg_probe`,
  `matrix_probe`,
  `packet_probe`

The currently green installed-wheel path depends on packaged fallbacks instead
of source-tree assumptions in two places:

- classic-control acceptance probes now fall back to frozen packaged public
  sample bundles when template builders are unavailable inside the installed
  wheel;
- bioinformatics asset manifests now normalize package-local asset references
  instead of preserving `src/hala/bioinformatics/assets/...` source-tree paths.

This is the current packaging-level acceptance evidence that was absent from
the earlier 2026-03-18 state.

## Controlled-Venv Regression Gate

The clean-venv installed-wheel regression gate now exists as a separate lane06
entrypoint:

- command:
  `powershell -ExecutionPolicy Bypass -File .\ops\scripts\run_phase1_windows_regression_gate.ps1`
- gate type:
  `controlled-venv-installed-wheel`
- contract replay boundary:
  `tests.test_phase1_foundation`,
  `tests.test_phase1_result_contracts`,
  `tests.test_phase1_runtime_abi`
- import guard:
  the gate records `hala.__file__` and requires the imported package to resolve
  from `site-packages`, not `src/hala`.

This gate consumes the clean-wheel install smoke, keeps the controlled venv,
and then replays the shared Phase 1 contract packet against the installed
package instead of the source tree.

The current official artifact
`logs/20260322_phase1_windows_regression_gate.txt` reports:

- `OverallStatus=passed`
- `GateStatus=official`
- installed smoke `overallStatus=passed`
- Phase 1 contract replay `status=passed`
- contract replay `ranTestCount=58`

## Smoke and Benchmark Boundary

- `ops/scripts/run_phase1_smoke.ps1` still reports `bundleType=smoke-harness`
  with `gateStatus=partial`; that remains the source-tree smoke entry.
- The latest source-tree smoke artifact reports `overallStatus=passed` with:
  `python_phase1_contracts = 39 tests`,
  `python_public_surface = 22 public surface smoke tests`,
  `native_reduction = 7/7`,
  `native_blas1 = 7/7`,
  `native_dispatch = 5/5`.
- `ops/scripts/run_phase1_reference_benchmark.ps1` currently reports
  `referenceStatus=passed`.
- The lane07 benchmark/reference wrapper now records executable benchmark
  artifacts rather than benchmark-depth gaps:
  `ops/benchmarks/p1_numeric_dense_core_windows_reference.csv`
  contains `70` dense-core timing rows across AUTO and FORCE_SCALAR, and
  `ops/benchmarks/p1_stats_special_windows.csv` plus
  `ops/benchmarks/p1_stats_special_windows.json` record `6` deterministic
  stats/special benchmark rows.

Reference host snapshot:

- host: `DESKTOP-IJU7655`
- OS: `Microsoft Windows 11 Professional Workstations`
  (`Version 10.0.26100`, `Build 26100`)
- CPU: `12th Gen Intel(R) Core(TM) i5-12600KF`
- cores / logical processors: `10 / 16`
- visible memory: `31.84 GiB`
- Python: `3.12.8`

## Still Open

- The Python-package and non-Python install branches should stay aligned as
  new runtime artifacts are admitted into the wheel or non-Python install
  layout.
- Future installed-wheel promotion work should extend the existing
  `run_phase1_installed_package_smoke.ps1` and
  `run_phase1_windows_regression_gate.ps1` entrypoints instead of reopening
  source-tree-only assumptions.
- lane07 benchmark/reference replay is now green; future dense-core or
  stats/special benchmark additions should extend the existing harnesses rather
  than reopen the old m4/m5 gap.
- `run_phase1_smoke.ps1` remains source-tree smoke only and should not be
  confused with the installed-wheel regression entry.
