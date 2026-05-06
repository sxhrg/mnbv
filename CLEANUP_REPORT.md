# HaLa / HoLa Clean Copy Report

Generated: 2026-05-06T22:46:36

## Scope

- Created clean copies under `F:\xunlie\mnbv\HaLa` and `F:\xunlie\mnbv\HoLa`.
- Original source trees were not modified.

## Cleanup Rules Applied

- Kept source code, tests, examples, build metadata, and minimal project documentation.
- Removed tool state, caches, logs, generated binaries, object files, package/build outputs, archives, and probe artifacts.
- Excluded third-party/vendor/reference trees and all `build*` / `tmp*` directories or files.

## Result Summary

### HaLa

- Files retained: 3016
- Top-level directories: benchmarks, cmake, compatibility, csrc, docs, examples, i18n, rsrc, scripts, src, tests, wasm, zigsrc
- Top file types: .py:579, .json:514, .c:411, .h:384, .cpp:372, .hpp:206, .md:171, .rs:143, .txt:83, .zig:40

### HoLa

- Files retained: 1228
- Top-level directories: cmake, src, tests, tools
- Top file types: .cpp:685, .h:496, .txt:38, .cmake:4, .md:2, .yml:2, .py:1

## Verification

- Required manifests/source directories are present.
- Static scan found zero forbidden `build*`, `tmp*`, cache, vendor, archive, binary, object, or log remnants.
- Literal CMake `include(...)` / `add_subdirectory(...)` references checked with zero missing literal paths.

## Notes

- No build was run inside `mnbv` to avoid generating new build artifacts in the cleaned destination.
- HoLa upstream README states it is still a prototype and may not build cleanly end-to-end without further integration work.
