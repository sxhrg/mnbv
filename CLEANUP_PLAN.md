# HaLa / HoLa Cleanup Plan

Scope: Create clean standalone copies under `F:\xunlie\mnbv` from:
- `F:\xunlie\xunlie\backstage-master\HaLa`
- `F:\xunlie\xunlie\backstage-master\Hola`

Rules:
- Keep runnable project code, public source trees, tests, examples, build metadata, and minimal project docs.
- Remove caches, generated build outputs, temporary probes, logs, tool state, archives, vendored/reference trees, and all `build*` / `tmp*` directories or loose artifacts.
- Clean only the copied projects under `F:\xunlie\mnbv`; do not modify original source trees.

Pass order:
1. Recreate destination project folders from source with noisy directories excluded.
2. Delete residual generated/binary/temp files by extension and naming patterns.
3. Remove report/planning/status-only markdown that is not needed to run or build.
4. Verify key manifests, source directories, and absence of forbidden patterns.
