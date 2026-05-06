use std::env;
use std::path::PathBuf;

fn main() {
    let default_include =
        PathBuf::from(env::var("CARGO_MANIFEST_DIR").unwrap()).join("../../csrc/include");
    let hala_include = env::var("HALA_C_INCLUDE_DIR")
        .map(PathBuf::from)
        .unwrap_or(default_include);
    println!("cargo:rustc-check-cfg=cfg(hala_native_link)");
    let native_tests_enabled = env::var_os("CARGO_FEATURE_NATIVE_TESTS").is_some();
    let target_os = env::var("CARGO_CFG_TARGET_OS").unwrap_or_default();
    let target_env = env::var("CARGO_CFG_TARGET_ENV").unwrap_or_default();

    let native_lib_dir = env::var("HALA_C_LIB_DIR").ok().map(PathBuf::from);
    let native_link_enabled = if let Some(lib_dir) = native_lib_dir.as_ref() {
        println!("cargo:rustc-link-search=native={}", lib_dir.display());
        println!("cargo:rerun-if-env-changed=HALA_C_LIB_DIR");
        true
    } else {
        println!("cargo:rerun-if-env-changed=HALA_C_LIB_DIR");
        false
    };

    if native_link_enabled {
        println!("cargo:rustc-cfg=hala_native_link");
        // Tell cargo to link against hala_core when an explicit library lane exists.
        println!("cargo:rustc-link-lib=hala_core");
        if target_os == "windows" && target_env == "gnu" {
            if let Some(lib_dir) = native_lib_dir.as_ref() {
                let import_lib = lib_dir.join("libhala_core.dll.a");
                if import_lib.exists() {
                    println!("cargo:rustc-link-arg={}", import_lib.display());
                }
            }
        }
        if cfg!(unix) {
            // hala_core uses libm for math intrinsics on Unix platforms.
            println!("cargo:rustc-link-lib=m");
        }
    } else {
        println!(
            "cargo:warning=HALA_C_LIB_DIR not set; skipping native hala_core link and relying on the checked manual FFI snapshot"
        );
    }

    if native_tests_enabled && !native_link_enabled {
        println!(
            "cargo:warning=native-tests enabled without HALA_C_LIB_DIR; prefer `cargo check --tests --features native-tests` for compile-only verification"
        );
    }

    if native_tests_enabled && target_os == "windows" && target_env == "gnu" {
        println!(
            "cargo:warning=windows-gnu native test binaries may still fail at link time because GNU ld rejects MSVC-style .drectve exclusions; keep this lane compile/check-first unless you have a compatible linker setup"
        );
    }

    // Re-run if headers change
    println!(
        "cargo:rerun-if-changed={}",
        hala_include.join("hala.h").display()
    );
    println!("cargo:rerun-if-env-changed=HALA_C_INCLUDE_DIR");
    println!("cargo:rerun-if-env-changed=LIBCLANG_PATH");

    // Generate bindings from hala.h only when libclang is available.
    // The crate's checked manual snapshot in `src/ffi.rs` remains the stable
    // fallback path for offline and Windows-first builds.
    let generation = std::panic::catch_unwind(|| {
        bindgen::Builder::default()
            .header(hala_include.join("hala.h").to_string_lossy().to_string())
            .clang_arg(format!("-I{}", hala_include.display()))
            .allowlist_function("hala_.*")
            .allowlist_type("hala_.*")
            .allowlist_var("HALA_.*")
            .derive_debug(true)
            .derive_default(true)
            .generate()
    });

    match generation {
        Ok(Ok(bindings)) => {
            let out_path = PathBuf::from(env::var("OUT_DIR").unwrap());
            if let Err(err) = bindings.write_to_file(out_path.join("hala_bindings.rs")) {
                println!(
                    "cargo:warning=bindgen succeeded but writing hala_bindings.rs failed; continuing with manual ffi snapshot: {err}"
                );
            }
        }
        Ok(Err(err)) => {
            println!(
                "cargo:warning=bindgen generation skipped; manual ffi snapshot remains authoritative: {err}"
            );
        }
        Err(_) => {
            println!(
                "cargo:warning=bindgen unavailable (likely missing libclang); continuing with manual ffi snapshot in src/ffi.rs"
            );
        }
    }
}
