use std::env;
use std::path::{Path, PathBuf};

fn curated_sources(csrc_dir: &Path, legacy_dir: &Path, manifest_dir: &Path) -> Vec<PathBuf> {
    vec![
        csrc_dir.join("core").join("hala_abi.c"),
        csrc_dir.join("core").join("hala_array.c"),
        csrc_dir.join("core").join("hala_broadcast.c"),
        csrc_dir.join("core").join("hala_container.c"),
        csrc_dir.join("core").join("hala_dtype.c"),
        csrc_dir.join("core").join("hala_elementwise.c"),
        csrc_dir.join("core").join("hala_init.c"),
        csrc_dir.join("core").join("hala_matmul.c"),
        csrc_dir.join("core").join("hala_memory.c"),
        csrc_dir.join("core").join("hala_mempool.c"),
        csrc_dir.join("core").join("hala_reduce.c"),
        csrc_dir.join("core").join("hala_runtime.c"),
        csrc_dir.join("core").join("hala_scalar.c"),
        csrc_dir.join("core").join("hala_simd.c"),
        legacy_dir.join("hala_linalg.c"),
        legacy_dir.join("hala_fft.c"),
        legacy_dir.join("hala_special.c"),
        legacy_dir.join("hala_pde.c"),
        legacy_dir.join("hala_fem.c"),
        legacy_dir.join("hala_circuit.c"),
        legacy_dir.join("hala_image_filters.c"),
        legacy_dir.join("hala_image_segmentation.c"),
        legacy_dir.join("hala_image_transforms.c"),
        legacy_dir.join("hala_image_morphology.c"),
        legacy_dir.join("hala_image_features.c"),
        legacy_dir.join("hala_numeric_advanced.c"),
        legacy_dir.join("hala_optim_advanced.c"),
        legacy_dir.join("hala_stats_advanced.c"),
        legacy_dir.join("hala_signal_advanced.c"),
        legacy_dir.join("hala_ml.c"),
        legacy_dir.join("hala_dl.c"),
        manifest_dir.join("native").join("hala_algorithms_shim.c"),
    ]
}

fn hala_c_import_library_present(lib_dir: &Path) -> bool {
    [
        "hala_c.lib",
        "libhala_c.dll.a",
        "libhala_c.a",
        "libhala_c.so",
        "libhala_c.dylib",
    ]
    .iter()
    .map(|name| lib_dir.join(name))
    .any(|path| path.exists())
}

fn main() {
    let manifest_dir =
        PathBuf::from(env::var("CARGO_MANIFEST_DIR").expect("CARGO_MANIFEST_DIR is required"));
    let workspace_root = manifest_dir
        .parent()
        .and_then(Path::parent)
        .expect("hala-csrc-ffi must live under <workspace>/rsrc/<crate>");
    let csrc_dir = workspace_root.join("csrc");
    let legacy_dir = env::var("HALA_C_LEGACY_DIR")
        .map(PathBuf::from)
        .unwrap_or_else(|_| csrc_dir.join("legacy"));
    let include_dir = env::var("HALA_C_INCLUDE_DIR")
        .map(PathBuf::from)
        .unwrap_or_else(|_| csrc_dir.join("include"));

    println!("cargo:rerun-if-env-changed=HALA_C_INCLUDE_DIR");
    println!("cargo:rerun-if-env-changed=HALA_C_LEGACY_DIR");
    println!("cargo:rerun-if-env-changed=HALA_C_LIB_DIR");
    println!(
        "cargo:rerun-if-changed={}",
        include_dir.join("hala_algorithms.h").display()
    );

    if let Ok(lib_dir) = env::var("HALA_C_LIB_DIR") {
        let lib_dir_path = PathBuf::from(&lib_dir);
        println!("cargo:rustc-link-search=native={lib_dir}");
        if hala_c_import_library_present(&lib_dir_path) {
            println!("cargo:rustc-link-lib=hala_c");
        } else {
            println!(
                "cargo:warning=HALA_C_LIB_DIR set but no hala_c import library was found; skipping explicit hala_c link so device-only/native-core paths can still build"
            );
        }
        if cfg!(unix) {
            println!("cargo:rustc-link-lib=m");
        }
        return;
    }

    let mut build = cc::Build::new();
    build
        .include(&include_dir)
        .define("HALA_BUILDING", None)
        .warnings(false)
        .opt_level(2);

    if env::var("CARGO_CFG_TARGET_ENV").ok().as_deref() == Some("msvc") {
        build.flag_if_supported("/O2");
    } else {
        build
            .flag_if_supported("-O3")
            .flag_if_supported("-ffast-math")
            .flag_if_supported("-march=native");
    }

    for source in curated_sources(&csrc_dir, &legacy_dir, &manifest_dir) {
        if !source.exists() {
            panic!("required hala-csrc-ffi source is missing: {}", source.display());
        }
        println!("cargo:rerun-if-changed={}", source.display());
        build.file(source);
    }

    build.compile("hala_c");
    println!("cargo:rustc-link-lib=static=hala_c");

    if cfg!(unix) {
        println!("cargo:rustc-link-lib=m");
    }
}
