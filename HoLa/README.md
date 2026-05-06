# HoLa Workspace

This directory is the trimmed working tree for the HoLa prototype.

## Canonical layout

- `MASTER_DEVELOPMENT_PLAN.md`
  The top-level roadmap for the whole product.
- `jianji*_*.md`
  Direction-specific planning documents that describe each subsystem.
- `src/hola/core`
  Shared primitives: types, buffers, rational/time math, logging, threading,
  undo history, and performance monitoring.
- `src/hola/algo`
  Shared scalar math, interpolation, spline, deterministic random, statistics,
  and other
  reusable algorithm kernels that multiple product directions should depend on
  instead of duplicating locally.
- `src/hola/node`
  The node graph foundation used by timeline, effects, and rendering.
- `src/hola/timeline`
  Timeline-native clip, track, sequence, marker, and multicam nodes.
- `src/hola/media`
  Media probing, FFmpeg decode/encode, and cache management.
- `src/hola/render`
  Render tickets, cache, render manager, export, and distributed render.
- `src/hola/ui`
  GLFW + ImGui based shell and editor panels.
- `src/hola/app`
  Application bootstrap, project shell, and media pool.
- `src/hola/color`, `src/hola/effects`, `src/hola/editing`,
  `src/hola/audio`, `src/hola/animation`, `src/hola/compositing`,
  `src/hola/workflow`, `src/hola/ofx`
  Domain subsystems layered on top of the core graph and render stack.
- `tests`
  The active lightweight unit test suite used by this tree.

## Canonical implementation choices

- Keep `workflow/conform` as the single EDL/XML/AAF exchange and conform path.
  The older duplicate `media/conform` route was removed.
- Keep `timeline/multicam` as the single multicam route.
  The older duplicate `editing/multicam` route was removed.
- Keep the application-local `Project` save/load path in `src/hola/app`.
  The unused parallel serializer stack in `src/hola/core/project_io.*` was
  removed instead of maintaining two project storage systems.
- Keep the application-local export route in `src/hola/app`.
  The unused parallel export stack in `src/hola/render/export_pipeline.*` was
  removed instead of maintaining two export flows.
- Keep the local render manager / preview cache route in `src/hola/render`.
  The unintegrated distributed render path in `src/hola/render/distributed_render.*`
  was removed from the active tree.
- Keep `editing/audio_waveform` as the active audio analysis route.
  The duplicate `editing/audio_sync` path was removed instead of maintaining
  two separate beat-detection and audio-analysis stacks.
- Keep `tests/` as the active test suite.
  The abandoned `src/tests` and `src/benchmarks` fragments were removed.
- Remove parked standalone directions that were not wired into the product
  path: `src/hola/ai` and `src/hola/scripting`.
- Remove isolated feature islands that were not consumed by the app, tests,
  or registry path: `src/hola/effects/particle_system.*` and
  `src/hola/gpu/gpu_compute_test.cpp`.

## Current state

HoLa is still a prototype. The codebase now keeps one obvious route per major
feature area, but it is not yet expected to build cleanly end to end without
further integration work.
