# mnbv

Clean standalone workspace containing the HaLa and HoLa projects.

## Projects

- `HaLa/` - scientific computing platform prototype with Python, C/C++, Rust, Zig, and tests.
- `HoLa/` - C++20 media/video editing prototype with source, CMake modules, tools, and tests.

## Cleanup scope

This repository was produced from the original `F:\xunlie` workspace by keeping project code, tests, examples, build metadata, and minimal documentation, while excluding caches, generated build outputs, temporary probes, third-party/reference trees, logs, archives, and `build*` / `tmp*` artifacts.

See `CLEANUP_PLAN.md` and `CLEANUP_REPORT.md` for details.

## Notes

No build artifacts are committed. Build each project from its own directory and use an out-of-tree build directory outside this repository if you want to keep the tree clean.
