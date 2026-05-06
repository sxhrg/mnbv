# HaLa Cleanup Notes

Date: 2026-03-13

## Structural decisions

- `src/hala/` stays as the public API and orchestration layer.
- `csrc/` remains the primary native path.
- `csrc/legacy/` is compatibility-only and should not grow into a second mainline.
- `rsrc/` remains the second high-performance route.
- `zigsrc/` stays experimental only.

## Python surface consolidation

- `hala.linalg` was reduced to a compatibility facade over `hala.numeric` and `hala.sparse`.
- `hala.ode` was reduced to a compatibility facade over `hala.numeric` ODE, BVP, DAE and PDE modules.
- `hala.optim` now treats `hala.numeric.optimize` as the canonical core entry surface and keeps only advanced toolboxes that still provide distinct value.
- `hala.sparse` was repaired into a coherent sparse facade with valid compatibility aliases.

## Deleted duplicate routes

- Removed redundant legacy linear-algebra leaves:
  - `src/hala/linalg/core.py`
  - `src/hala/linalg/decomposition.py`
  - `src/hala/linalg/eigenvalue.py`
  - `src/hala/linalg/iterative.py`
  - `src/hala/linalg/sparse.py`
  - `src/hala/linalg/svd.py`
- Removed redundant ODE leaves:
  - `src/hala/ode/adaptive.py`
  - `src/hala/ode/solvers.py`
  - `src/hala/ode/stiff.py`
- Removed duplicate optimization leaves:
  - `src/hala/optim/least_squares.py`
  - `src/hala/optim/linear_programming.py`

## Intentionally kept

- `src/hala/linalg/tensor.py` was kept because it still represents the only tensor-specific route inside the current Python tree.
