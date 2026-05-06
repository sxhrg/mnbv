# hala-common test lanes

`hala-common` keeps two separate verification lanes because Rust `--test` binaries on `x86_64-pc-windows-gnu` currently hit GNU ld failures on MSVC-style `.drectve` exclusion records.

## Default lane

Use this when you need the crate to stay buildable on Windows GNU without linking native test executables:

```powershell
cargo test --manifest-path F:\xunlie\xunlie\backstage-master\HaLa\rsrc\hala-common\Cargo.toml
cargo check --manifest-path F:\xunlie\xunlie\backstage-master\HaLa\rsrc\hala-common\Cargo.toml --example quantum_stabilizer_contract
```

This lane intentionally disables the library test harness and auto-discovered integration tests, so `cargo test` acts as a stable compile/build verification pass. The extra `quantum_stabilizer_contract` example check keeps the Rust shared parser/shared-asset contract in the default compile-only regression lane without requiring native runtime linkage.
That shared parser contract now freezes the foundation-freeze manifest/public-inventory JSON views, first-usable readiness report surface, stabilizer acceptance asset, typed noise template assets, typed public example bundles, and the exported circuit package template JSON boundaries.

Optional runtime execution for the same quantum contract still depends on `HALA_C_LIB_DIR`:

```powershell
$env:HALA_C_LIB_DIR = "path-to-native-lib-dir"
cargo run --manifest-path F:\xunlie\xunlie\backstage-master\HaLa\rsrc\hala-common\Cargo.toml --example quantum_stabilizer_contract
```

## Native device-buffer lane

The real device-buffer contract tests stay in `tests/device_buffer_contract.rs` and are opt-in behind `native-tests`.

Compile-only verification:

```powershell
cargo check --manifest-path F:\xunlie\xunlie\backstage-master\HaLa\rsrc\hala-common\Cargo.toml --tests --features native-tests
```

Execution requires a compatible native library lane:

```powershell
$env:HALA_C_LIB_DIR = "path-to-native-lib-dir"
cargo test --manifest-path F:\xunlie\xunlie\backstage-master\HaLa\rsrc\hala-common\Cargo.toml --features native-tests
```

If the target is `x86_64-pc-windows-gnu`, prefer the compile-only lane unless you also control a linker setup that can consume the `.drectve` records emitted by the current Rust test objects.
