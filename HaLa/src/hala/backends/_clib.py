"""
hala.backends._clib — ctypes loader for libhala C core.

Loads the shared library once and exposes every C function with
correct argtypes / restype so Python modules can call them directly.
"""
import ctypes, ctypes.util, os, sys, pathlib, warnings
from ctypes import (c_int, c_double, c_uint8, c_uint32, c_uint64, c_char_p,
                    c_void_p, c_int64, c_size_t, POINTER, CFUNCTYPE)

from ._native_types import (
    HalaAbiInfo,
    HalaDestructorFn,
    HalaFfiTypeDesc,
    HalaHandle,
    HalaMpDd,
    HalaMpPromoteCard,
    HalaPluginDesc,
    HalaPool,
    HalaMpSession,
    HalaMpSwitchTrace,
    HalaMpTrustedResult,
    HalaMatfuncEvidence,
    HalaMatfuncReq,
    HalaMatfuncResult,
    HalaFragStats,
    HalaMemStats,
    HalaDeviceLease,
    HalaLeakEntry,
    HalaObjPoolConfig,
    HalaParamAxis,
    HalaPagePoolConfig,
    HalaParameterGrid,
    HalaRngMcFunc,
    HalaRngMcResult,
    HalaRngQuasiState,
    HalaRngState,
    HalaSimdFallbackStatement,
    HalaSimdIsaDispatchRecord,
    HalaSimdNumericDrift,
    HalaSimdVectorPathAsset,
    HalaSpBc,
    HalaSpBezier,
    HalaSpBspline,
    HalaSpCubic,
    HalaSpCurvatureCard,
    HalaSweepFn,
    HalaSweepPlan,
    HalaSweepResult,
)

_dp = POINTER(c_double)
_ip = POINTER(c_int)
_u8p = POINTER(c_uint8)

# ── locate library ──────────────────────────────────────────────
def _library_names():
    lib_names = {
        "win32": ["hala_c.dll", "libhala_c.dll", "libhala.dll"],
        "darwin": ["libhala_c.dylib", "libhala.dylib"],
    }
    return tuple(lib_names.get(sys.platform, ["libhala_c.so", "libhala.so"]))


def _core_library_names():
    lib_names = {
        "win32": ["hala_core.dll", "libhala_core.dll"],
        "darwin": ["libhala_core.dylib"],
    }
    return tuple(lib_names.get(sys.platform, ["libhala_core.so"]))


def _candidate_libraries(names=None, fallback_bases=()):
    here = pathlib.Path(__file__).resolve().parent
    package_dir = here.parent
    root = package_dir.parent.parent  # hala -> src -> HaLa
    if names is None:
        names = _library_names()

    env_path = os.environ.get("HALA_LIB_PATH")
    if env_path:
        env_candidate = pathlib.Path(env_path)
        if env_candidate.suffix:
            yield env_candidate
        else:
            for name in names:
                yield env_candidate / name

    search_dirs = [
        root / "build",
        root / "build" / "Release",
        root / "build" / "Debug",
        root / "build" / "bin",
        root / "csrc" / "build",
        root / "csrc" / "build" / "Release",
        root / "csrc" / "build" / "Debug",
        root / "libs",
        root / "bin",
        here,
        package_dir,
        package_dir / "bin",
        package_dir / "lib",
    ]

    for directory in search_dirs:
        for name in names:
            yield directory / name

    for lib_base in fallback_bases:
        found = ctypes.util.find_library(lib_base)
        if found:
            yield found


class _CombinedCDLL:
    def __init__(self, *libraries):
        self._libraries = tuple(lib for lib in libraries if lib is not None)

    def __getattr__(self, name):
        for lib in self._libraries:
            try:
                return getattr(lib, name)
            except AttributeError:
                continue
        raise AttributeError(name)


_lib = None
_load_attempted = False


def _decode_abi_text(value):
    if not value:
        return None
    if isinstance(value, bytes):
        return value.decode("utf-8", errors="replace")
    return str(value)


def _probe_abi_snapshot(lib):
    if lib is None:
        return None
    fn = getattr(lib, "hala_abi_info", None)
    if fn is None:
        return None
    try:
        fn.argtypes = []
        fn.restype = POINTER(HalaAbiInfo)
        info_ptr = fn()
        if not info_ptr:
            return None
        info = info_ptr.contents
        return {
            "magic": int(info.magic),
            "abi_version": int(info.abi_version),
            "struct_size": int(info.struct_size),
            "build_id": _decode_abi_text(info.build_id),
            "compiler": _decode_abi_text(info.compiler),
            "pointer_size": int(info.pointer_size),
            "alignment": int(info.alignment),
        }
    except Exception:
        return None


def _probe_version_text(lib):
    if lib is None:
        return None
    fn = getattr(lib, "hala_version", None)
    if fn is None:
        return None
    try:
        fn.argtypes = []
        fn.restype = c_char_p
        return _decode_abi_text(fn())
    except Exception:
        return None


def _probe_origin_parent(lib):
    origin = getattr(lib, "_hala_origin_path", None)
    if not origin:
        return None
    try:
        return str(pathlib.Path(origin).resolve().parent)
    except Exception:
        return None


def _hard_abi_mismatch_fields(surface_abi, core_abi):
    mismatches = []
    for field in ("magic", "abi_version", "struct_size", "pointer_size", "alignment"):
        if surface_abi.get(field) != core_abi.get(field):
            mismatches.append(field)
    surface_compiler = surface_abi.get("compiler")
    core_compiler = core_abi.get("compiler")
    if surface_compiler and core_compiler and surface_compiler != core_compiler:
        mismatches.append("compiler")
    return mismatches


def _select_library_bundle(surface_lib, core_lib):
    surface_abi = _probe_abi_snapshot(surface_lib)
    core_abi = _probe_abi_snapshot(core_lib)
    surface_version = _probe_version_text(surface_lib)
    core_version = _probe_version_text(core_lib)
    surface_parent = _probe_origin_parent(surface_lib)
    core_parent = _probe_origin_parent(core_lib)

    if surface_abi and core_abi:
        mismatches = _hard_abi_mismatch_fields(surface_abi, core_abi)
        if surface_version and core_version and surface_version != core_version:
            mismatches.append("version")
        if mismatches:
            warnings.warn(
                "hala ctypes loader refused to combine surface/core DLLs due to ABI mismatch "
                f"in fields: {', '.join(mismatches)}; preferring core library",
                RuntimeWarning,
                stacklevel=2,
            )
            return core_lib

        if (
            surface_abi.get("build_id")
            and core_abi.get("build_id")
            and surface_abi["build_id"] != core_abi["build_id"]
        ):
            warnings.warn(
                "hala ctypes loader refused to combine surface/core DLLs due to differing build provenance; "
                "preferring core library",
                RuntimeWarning,
                stacklevel=2,
            )
            return core_lib
    else:
        soft_mismatches = []
        if surface_version and core_version and surface_version != core_version:
            soft_mismatches.append("version")
        if surface_parent and core_parent and surface_parent != core_parent:
            soft_mismatches.append("origin_parent")

        if soft_mismatches:
            warnings.warn(
                "hala ctypes loader refused to combine surface/core DLLs because one side does not "
                "expose hala_abi_info and fallback provenance checks disagree in fields: "
                f"{', '.join(soft_mismatches)}; preferring core library",
                RuntimeWarning,
                stacklevel=2,
            )
            return core_lib

        if not (surface_parent and core_parent and surface_parent == core_parent):
            warnings.warn(
                "hala ctypes loader could not prove surface/core DLL provenance because one side "
                "does not expose hala_abi_info and the libraries do not resolve to the same parent "
                "directory; preferring core library",
                RuntimeWarning,
                stacklevel=2,
            )
            return core_lib

        warnings.warn(
            "hala ctypes loader could not fully verify surface/core DLL provenance because one side "
            "does not expose hala_abi_info; allowing combined loader because version and origin "
            "directory still align",
            RuntimeWarning,
            stacklevel=2,
        )

    combined = _CombinedCDLL(surface_lib, core_lib)
    combined._hala_component_abi = {"surface": surface_abi, "core": core_abi}
    combined._hala_component_provenance = {
        "surface": {
            "version": surface_version,
            "origin_parent": surface_parent,
            "origin_path": getattr(surface_lib, "_hala_origin_path", None),
        },
        "core": {
            "version": core_version,
            "origin_parent": core_parent,
            "origin_path": getattr(core_lib, "_hala_origin_path", None),
        },
    }
    return combined


def _load_first_library(names, fallback_bases):
    for candidate in _candidate_libraries(names, fallback_bases):
        try:
            if isinstance(candidate, pathlib.Path):
                if not candidate.exists():
                    continue
                candidate = str(candidate)
            lib = ctypes.CDLL(candidate)
            try:
                lib._hala_origin_path = str(pathlib.Path(candidate).resolve())
            except Exception:
                lib._hala_origin_path = str(candidate)
            return lib
        except OSError:
            continue
    return None

def get_lib():
    """Return the loaded ctypes CDLL, or None if not available."""
    global _lib, _load_attempted
    if _load_attempted:
        return _lib
    _load_attempted = True

    surface_lib = _load_first_library(_library_names(), ("hala_c", "hala"))
    core_lib = _load_first_library(_core_library_names(), ("hala_core",))

    if surface_lib and core_lib:
        _lib = _select_library_bundle(surface_lib, core_lib)
    else:
        _lib = surface_lib or core_lib

    if _lib is not None:
        _setup_signatures(_lib)
        return _lib

    return None

def available():
    """True if the C library is loaded."""
    return get_lib() is not None

# ── callback types for optim ────────────────────────────────────
HalaObjFunc = CFUNCTYPE(c_double, _dp, c_int, c_void_p)
HalaGradFunc = CFUNCTYPE(None, _dp, _dp, c_int, c_void_p)
HalaResidFunc = CFUNCTYPE(None, _dp, _dp, c_int, c_int, c_void_p)

# ── signature setup ─────────────────────────────────────────────
def _sig(lib, name, argtypes, restype=None):
    fn = getattr(lib, name, None)
    if fn is not None:
        fn.argtypes = argtypes
        fn.restype = restype

def _setup_signatures(lib):
    # Topic 03 memory contracts
    _sig(lib, "hala_abi_info", [], POINTER(HalaAbiInfo))
    _sig(lib, "hala_abi_check_compat", [POINTER(HalaAbiInfo)], c_int)
    _sig(lib, "hala_abi_init", [])
    _sig(lib, "hala_abi_shutdown", [])
    _sig(lib, "hala_version", [], c_char_p)
    _sig(lib, "hala_init", [])
    _sig(lib, "hala_shutdown", [])
    _sig(lib, "hala_handle_create", [c_int, c_void_p], HalaHandle)
    _sig(lib, "hala_handle_borrow", [c_int, c_void_p], HalaHandle)
    _sig(lib, "hala_handle_share", [c_int, c_void_p, POINTER(c_int)], HalaHandle)
    _sig(lib, "hala_handle_validate", [POINTER(HalaHandle), c_int], c_int)
    _sig(lib, "hala_handle_deref", [POINTER(HalaHandle), c_int], c_void_p)
    _sig(lib, "hala_handle_is_null", [POINTER(HalaHandle)], ctypes.c_bool)
    _sig(lib, "hala_handle_type_name", [c_int], c_char_p)
    _sig(lib, "hala_handle_register_destructor", [c_int, HalaDestructorFn], c_int)
    _sig(lib, "hala_ffi_type_info", [c_int], POINTER(HalaFfiTypeDesc))
    _sig(lib, "hala_ffi_type_count", [], c_int)
    _sig(lib, "hala_plugin_load", [c_char_p], HalaHandle)
    _sig(lib, "hala_plugin_unload", [POINTER(HalaHandle)])
    _sig(lib, "hala_pool_create", [c_size_t], POINTER(HalaPool))
    _sig(lib, "hala_pool_destroy", [POINTER(HalaPool)])
    _sig(lib, "hala_pool_reset", [POINTER(HalaPool)])
    _sig(lib, "hala_pool_alloc", [POINTER(HalaPool), c_size_t], c_void_p)
    _sig(lib, "hala_arena_create", [c_size_t], POINTER(HalaPool))
    _sig(lib, "hala_arena_destroy", [POINTER(HalaPool)])
    _sig(lib, "hala_arena_reset", [POINTER(HalaPool)])
    _sig(lib, "hala_arena_alloc", [POINTER(HalaPool), c_size_t], c_void_p)
    _sig(lib, "hala_alloc", [c_size_t], c_void_p)
    _sig(lib, "hala_calloc", [c_size_t, c_size_t], c_void_p)
    _sig(lib, "hala_realloc", [c_void_p, c_size_t], c_void_p)
    _sig(lib, "hala_free", [c_void_p])
    _sig(lib, "hala_page_pool_config_default", [], HalaPagePoolConfig)
    _sig(lib, "hala_page_pool_create", [POINTER(HalaPagePoolConfig)], c_void_p)
    _sig(lib, "hala_page_pool_destroy", [c_void_p])
    _sig(lib, "hala_page_pool_acquire", [c_void_p], c_void_p)
    _sig(lib, "hala_page_pool_release", [c_void_p, c_void_p])
    _sig(lib, "hala_page_pool_active_count", [c_void_p], c_size_t)
    _sig(lib, "hala_page_pool_cached_count", [c_void_p], c_size_t)
    _sig(lib, "hala_page_pool_total_bytes", [c_void_p], c_size_t)
    _sig(lib, "hala_obj_pool_create", [POINTER(HalaObjPoolConfig)], c_void_p)
    _sig(lib, "hala_obj_pool_destroy", [c_void_p])
    _sig(lib, "hala_obj_pool_alloc", [c_void_p], c_void_p)
    _sig(lib, "hala_obj_pool_free", [c_void_p, c_void_p])
    _sig(lib, "hala_obj_pool_reset", [c_void_p])
    _sig(lib, "hala_obj_pool_active_count", [c_void_p], c_size_t)
    _sig(lib, "hala_obj_pool_capacity", [c_void_p], c_size_t)
    _sig(lib, "hala_obj_pool_object_size", [c_void_p], c_size_t)
    _sig(lib, "hala_obj_pool_name", [c_void_p], c_char_p)
    _sig(lib, "hala_lease_mgr_create", [], c_void_p)
    _sig(lib, "hala_lease_mgr_destroy", [c_void_p])
    _sig(lib, "hala_global_lease_manager", [], c_void_p)
    _sig(lib, "hala_lease_acquire", [c_void_p, c_void_p, c_size_t, c_int, c_int], HalaDeviceLease)
    _sig(lib, "hala_lease_release", [c_void_p, c_uint32])
    _sig(lib, "hala_lease_active_count", [c_void_p], c_size_t)
    _sig(lib, "hala_lease_total_bytes", [c_void_p], c_size_t)
    _sig(lib, "hala_lease_device_bytes", [c_void_p, c_int], c_size_t)
    _sig(lib, "hala_leak_tracker_create", [], c_void_p)
    _sig(lib, "hala_leak_tracker_destroy", [c_void_p])
    _sig(lib, "hala_leak_tracker_record_alloc", [c_void_p, c_void_p, c_size_t, c_char_p, c_int, c_char_p])
    _sig(lib, "hala_leak_tracker_record_free", [c_void_p, c_void_p])
    _sig(lib, "hala_leak_tracker_leak_count", [c_void_p], c_size_t)
    _sig(lib, "hala_leak_tracker_leak_bytes", [c_void_p], c_size_t)
    _sig(lib, "hala_leak_tracker_dump", [c_void_p], c_size_t)
    _sig(lib, "hala_leak_tracker_get", [c_void_p, c_size_t], POINTER(HalaLeakEntry))
    _sig(lib, "hala_frag_stats_capture", [POINTER(HalaFragStats), c_void_p, c_void_p, c_size_t, c_void_p, c_void_p])
    _sig(lib, "hala_frag_stats_format", [POINTER(HalaFragStats), c_char_p, c_size_t], c_int)
    _sig(lib, "hala_mempool_capture_global_stats", [POINTER(HalaFragStats)])
    _sig(lib, "hala_mempool_init", [])
    _sig(lib, "hala_mempool_shutdown", [])
    _sig(lib, "hala_mem_get_stats", [], HalaMemStats)
    _sig(lib, "hala_mem_reset_stats", [])

    # Image Filters
    _sig(lib, "hala_image_filter_gaussian", [_dp, _dp, c_int, c_int, c_double])
    _sig(lib, "hala_image_filter_median", [_dp, _dp, c_int, c_int, c_int])
    _sig(lib, "hala_image_filter_bilateral", [_dp, _dp, c_int, c_int, c_double, c_double])
    _sig(lib, "hala_image_filter_sobel", [_dp, _dp, _dp, _dp, c_int, c_int])
    _sig(lib, "hala_image_filter_canny", [_dp, _u8p, c_int, c_int, c_double, c_double])
    _sig(lib, "hala_image_filter_histogram_eq", [_dp, _dp, c_int, c_int])
    _sig(lib, "hala_image_filter_clahe", [_dp, _dp, c_int, c_int, c_int, c_int, c_double])
    _sig(lib, "hala_image_filter_tv_denoise", [_dp, _dp, c_int, c_int, c_double, c_int])
    _sig(lib, "hala_image_filter_nlmeans", [_dp, _dp, c_int, c_int, c_int, c_int, c_double])
    _sig(lib, "hala_image_filter_guided", [_dp, _dp, _dp, c_int, c_int, c_int, c_double])
    _sig(lib, "hala_image_filter_unsharp", [_dp, _dp, c_int, c_int, c_double, c_double])

    # Image Segmentation
    _sig(lib, "hala_image_seg_otsu", [_dp, c_int, c_int], c_double)
    _sig(lib, "hala_image_seg_adaptive_threshold", [_dp, _u8p, c_int, c_int, c_int, c_double])
    _sig(lib, "hala_image_seg_watershed", [_dp, _ip, c_int, c_int])
    _sig(lib, "hala_image_seg_kmeans", [_dp, _ip, c_int, c_int, c_int, c_int])
    _sig(lib, "hala_image_seg_meanshift", [_dp, _ip, c_int, c_int, c_double, c_double])
    _sig(lib, "hala_image_seg_slic", [_dp, _ip, c_int, c_int, c_int, c_double])
    _sig(lib, "hala_image_seg_connected_components", [_u8p, _ip, c_int, c_int, c_int])
    _sig(lib, "hala_image_seg_chan_vese", [_dp, _dp, c_int, c_int, c_int, c_double, c_double, c_double])

    # Image Transforms
    _sig(lib, "hala_image_transform_resize_bilinear", [_dp, _dp, c_int, c_int, c_int, c_int])
    _sig(lib, "hala_image_transform_resize_bicubic", [_dp, _dp, c_int, c_int, c_int, c_int])
    _sig(lib, "hala_image_transform_rotate", [_dp, _dp, c_int, c_int, c_double])
    _sig(lib, "hala_image_transform_affine", [_dp, _dp, c_int, c_int, c_int, c_int, _dp])
    _sig(lib, "hala_image_transform_perspective", [_dp, _dp, c_int, c_int, c_int, c_int, _dp])
    _sig(lib, "hala_image_transform_distance", [_u8p, _dp, c_int, c_int])
    _sig(lib, "hala_image_transform_integral", [_dp, _dp, c_int, c_int])
    _sig(lib, "hala_image_transform_rgb2gray", [_dp, _dp, c_int, c_int])
    _sig(lib, "hala_image_transform_rgb2hsv", [_dp, _dp, c_int, c_int])
    _sig(lib, "hala_image_transform_rgb2lab", [_dp, _dp, c_int, c_int])

    # Image Morphology
    _sig(lib, "hala_image_morph_erode", [_u8p, _u8p, c_int, c_int, _u8p, c_int, c_int])
    _sig(lib, "hala_image_morph_dilate", [_u8p, _u8p, c_int, c_int, _u8p, c_int, c_int])
    _sig(lib, "hala_image_morph_open", [_u8p, _u8p, c_int, c_int, _u8p, c_int, c_int])
    _sig(lib, "hala_image_morph_close", [_u8p, _u8p, c_int, c_int, _u8p, c_int, c_int])
    _sig(lib, "hala_image_morph_skeleton", [_u8p, _u8p, c_int, c_int])
    _sig(lib, "hala_image_morph_fill_holes", [_u8p, _u8p, c_int, c_int])

    # Image Features
    _sig(lib, "hala_image_feature_harris", [_dp, c_int, c_int, c_void_p, c_int, c_double, c_double], c_int)
    _sig(lib, "hala_image_feature_fast", [_dp, c_int, c_int, c_void_p, c_int, c_double], c_int)
    _sig(lib, "hala_image_feature_hog", [_dp, c_int, c_int, _dp, c_int, c_int])
    _sig(lib, "hala_image_feature_lbp", [_dp, c_int, c_int, _u8p])
    _sig(lib, "hala_image_feature_hough_lines", [_u8p, c_int, c_int, _dp, _dp, _ip, c_int, c_int])
    _sig(lib, "hala_image_feature_hu_moments", [_dp, c_int, c_int, _dp])

    # Numeric Advanced
    _sig(lib, "hala_numeric_cubic_spline", [_dp, _dp, c_int, _dp, _dp, c_int])
    _sig(lib, "hala_numeric_lagrange_interp", [_dp, _dp, c_int, _dp, _dp, c_int])
    _sig(lib, "hala_numeric_eigenvalues_qr", [_dp, _dp, c_int, c_int])
    _sig(lib, "hala_numeric_svd", [_dp, _dp, _dp, _dp, c_int, c_int])
    _sig(lib, "hala_expm_small", [_dp, c_int, _dp], c_int)
    _sig(lib, "hala_norm_frobenius", [c_void_p], c_double)
    _sig(lib, "hala_norm_spectral", [c_void_p, c_int, c_double], c_double)
    _sig(lib, "hala_expm", [c_void_p], HalaMatfuncResult)
    _sig(lib, "hala_logm", [c_void_p], HalaMatfuncResult)
    _sig(lib, "hala_sqrtm", [c_void_p], HalaMatfuncResult)
    _sig(lib, "hala_powm", [c_void_p, c_double], HalaMatfuncResult)
    _sig(lib, "hala_sinm", [c_void_p], HalaMatfuncResult)
    _sig(lib, "hala_cosm", [c_void_p], HalaMatfuncResult)
    _sig(lib, "hala_matfunc", [POINTER(HalaMatfuncReq)], HalaMatfuncResult)
    _sig(lib, "hala_matfunc_result_free", [POINTER(HalaMatfuncResult)])

    # Numeric format bridge foundations
    _sig(lib, "hala_fmt_matrix_binary_size", [c_int, c_int], c_int)
    _sig(lib, "hala_fmt_vector_binary_size", [c_int], c_int)
    _sig(lib, "hala_fmt_write_csv", [_dp, c_int, c_int, c_void_p, c_int, POINTER(c_int)], c_int)
    _sig(lib, "hala_fmt_write_tsv", [_dp, c_int, c_int, c_void_p, c_int, POINTER(c_int)], c_int)
    _sig(lib, "hala_fmt_write_header", [c_int, c_int, c_char_p, c_void_p, c_int, POINTER(c_int)], c_int)
    _sig(lib, "hala_fmt_probe_csv_shape", [c_char_p, POINTER(c_int), POINTER(c_int)], c_int)
    _sig(lib, "hala_fmt_probe_tsv_shape", [c_char_p, POINTER(c_int), POINTER(c_int)], c_int)
    _sig(lib, "hala_fmt_read_csv", [c_char_p, _dp, c_int, c_int], c_int)
    _sig(lib, "hala_fmt_read_tsv", [c_char_p, _dp, c_int, c_int], c_int)
    _sig(lib, "hala_fmt_parse_header", [c_char_p, POINTER(c_int), POINTER(c_int), c_void_p, c_int], c_int)
    _sig(lib, "hala_fmt_write_binary", [_dp, c_int, c_int, _u8p, c_int, POINTER(c_int)], c_int)
    _sig(lib, "hala_fmt_read_binary", [_u8p, c_int, _dp, POINTER(c_int), POINTER(c_int)], c_int)
    _sig(lib, "hala_fmt_write_vec", [_dp, c_int, _u8p, c_int, POINTER(c_int)], c_int)
    _sig(lib, "hala_fmt_read_vec", [_u8p, c_int, _dp, POINTER(c_int)], c_int)

    # Random sampling foundations
    _sig(lib, "hala_rng_seed", [POINTER(HalaRngState), c_uint64], c_int)
    _sig(lib, "hala_rng_seed_array", [POINTER(HalaRngState), POINTER(c_uint64), c_int], c_int)
    _sig(lib, "hala_rng_next_u64", [POINTER(HalaRngState)], c_uint64)
    _sig(lib, "hala_rng_next_f64", [POINTER(HalaRngState)], c_double)
    _sig(lib, "hala_rng_uniform", [POINTER(HalaRngState), c_double, c_double], c_double)
    _sig(lib, "hala_rng_normal", [POINTER(HalaRngState), c_double, c_double], c_double)
    _sig(lib, "hala_rng_exponential", [POINTER(HalaRngState), c_double], c_double)
    _sig(lib, "hala_rng_poisson", [POINTER(HalaRngState), c_double], c_int)
    _sig(lib, "hala_rng_gamma_dist", [POINTER(HalaRngState), c_double, c_double], c_double)
    _sig(lib, "hala_rng_beta_dist", [POINTER(HalaRngState), c_double, c_double], c_double)
    _sig(lib, "hala_rng_cauchy", [POINTER(HalaRngState), c_double, c_double], c_double)
    _sig(lib, "hala_rng_lognormal", [POINTER(HalaRngState), c_double, c_double], c_double)
    _sig(lib, "hala_rng_shuffle", [POINTER(HalaRngState), _dp, c_int], c_int)
    _sig(lib, "hala_rng_choice", [POINTER(HalaRngState), _dp, c_int, _dp, c_int, c_int], c_int)
    _sig(lib, "hala_rng_fill_uniform", [POINTER(HalaRngState), _dp, c_int, c_double, c_double], c_int)
    _sig(lib, "hala_rng_fill_normal", [POINTER(HalaRngState), _dp, c_int, c_double, c_double], c_int)
    _sig(lib, "hala_rng_monte_carlo", [HalaRngMcFunc, c_void_p, c_int, c_uint64, _dp, _dp, POINTER(HalaRngState), POINTER(HalaRngMcResult)], c_int)
    _sig(lib, "hala_rng_quasi_init", [POINTER(HalaRngQuasiState), c_int, c_int], c_int)
    _sig(lib, "hala_rng_quasi_next", [POINTER(HalaRngQuasiState), _dp], c_int)
    _sig(lib, "hala_rng_halton", [c_int, c_int, _dp], c_int)

    # Spline and curve foundations
    _sig(lib, "hala_sp_cubic_create", [_dp, _dp, c_int, HalaSpBc], POINTER(HalaSpCubic))
    _sig(lib, "hala_sp_cubic_eval", [POINTER(HalaSpCubic), c_double], c_double)
    _sig(lib, "hala_sp_cubic_deriv", [POINTER(HalaSpCubic), c_double], c_double)
    _sig(lib, "hala_sp_cubic_deriv2", [POINTER(HalaSpCubic), c_double], c_double)
    _sig(lib, "hala_sp_cubic_integrate", [POINTER(HalaSpCubic), c_double, c_double], c_double)
    _sig(lib, "hala_sp_cubic_curvature", [POINTER(HalaSpCubic), POINTER(HalaSpCurvatureCard)], c_int)
    _sig(lib, "hala_sp_cubic_destroy", [POINTER(HalaSpCubic)])
    _sig(lib, "hala_sp_bspline_basis", [_dp, c_int, c_int, c_int, c_double], c_double)
    _sig(lib, "hala_sp_bspline_create", [_dp, c_int, _dp, c_int, c_int], POINTER(HalaSpBspline))
    _sig(lib, "hala_sp_bspline_eval", [POINTER(HalaSpBspline), c_double], c_double)
    _sig(lib, "hala_sp_bspline_destroy", [POINTER(HalaSpBspline)])
    _sig(lib, "hala_sp_bezier_create", [_dp, _dp, c_int], POINTER(HalaSpBezier))
    _sig(lib, "hala_sp_bezier_eval", [POINTER(HalaSpBezier), c_double, _dp, _dp])
    _sig(lib, "hala_sp_bezier_split", [POINTER(HalaSpBezier), c_double, POINTER(HalaSpBezier), POINTER(HalaSpBezier)])
    _sig(lib, "hala_sp_bezier_destroy", [POINTER(HalaSpBezier)])

    # Multi-precision foundations
    _sig(lib, "hala_mp_dd_from_f64", [c_double], HalaMpDd)
    _sig(lib, "hala_mp_dd_to_f64", [HalaMpDd], c_double)
    _sig(lib, "hala_mp_dd_add", [HalaMpDd, HalaMpDd], HalaMpDd)
    _sig(lib, "hala_mp_dd_sub", [HalaMpDd, HalaMpDd], HalaMpDd)
    _sig(lib, "hala_mp_dd_mul", [HalaMpDd, HalaMpDd], HalaMpDd)
    _sig(lib, "hala_mp_dd_div", [HalaMpDd, HalaMpDd], HalaMpDd)
    _sig(lib, "hala_mp_dd_sqrt", [HalaMpDd], HalaMpDd)
    _sig(lib, "hala_mp_dd_abs", [HalaMpDd], HalaMpDd)
    _sig(lib, "hala_mp_dd_neg", [HalaMpDd], HalaMpDd)
    _sig(lib, "hala_mp_dd_cmp", [HalaMpDd, HalaMpDd], c_int)
    _sig(lib, "hala_mp_dd_is_zero", [HalaMpDd], c_int)
    _sig(lib, "hala_mp_dd_exp", [HalaMpDd], HalaMpDd)
    _sig(lib, "hala_mp_dd_log", [HalaMpDd], HalaMpDd)
    _sig(lib, "hala_mp_dd_sin", [HalaMpDd], HalaMpDd)
    _sig(lib, "hala_mp_dd_cos", [HalaMpDd], HalaMpDd)
    _sig(lib, "hala_mp_dd_pow", [HalaMpDd, HalaMpDd], HalaMpDd)
    _sig(lib, "hala_mp_trace_init", [POINTER(HalaMpSwitchTrace)], c_int)
    _sig(lib, "hala_mp_trace_record", [POINTER(HalaMpSwitchTrace), c_int, c_int, c_char_p], c_int)
    _sig(lib, "hala_mp_promote_init", [POINTER(HalaMpPromoteCard), c_int, c_int], c_int)
    _sig(lib, "hala_mp_promote_check", [POINTER(HalaMpPromoteCard), c_double, c_double], c_int)
    _sig(lib, "hala_mp_trusted_from_f64", [c_double, c_double], HalaMpTrustedResult)
    _sig(lib, "hala_mp_trusted_from_dd", [HalaMpDd, c_double], HalaMpTrustedResult)
    _sig(lib, "hala_mp_trusted_verify", [POINTER(HalaMpTrustedResult), HalaMpDd], c_int)
    _sig(lib, "hala_mp_session_init", [POINTER(HalaMpSession), c_int, c_int], c_int)
    _sig(lib, "hala_mp_session_promote", [POINTER(HalaMpSession), c_char_p], c_int)
    _sig(lib, "hala_mp_session_demote", [POINTER(HalaMpSession), c_char_p], c_int)
    _sig(lib, "hala_mp_dd_pi", [], HalaMpDd)
    _sig(lib, "hala_mp_dd_e", [], HalaMpDd)
    _sig(lib, "hala_mp_dd_ln2", [], HalaMpDd)

    # Windows SIMD fallback foundations
    _sig(lib, "hala_simd_fallback_statement_init", [POINTER(HalaSimdFallbackStatement)], c_int)
    _sig(lib, "hala_simd_vector_path_asset_count", [], c_int)
    _sig(lib, "hala_simd_vector_path_asset_get", [c_int], POINTER(HalaSimdVectorPathAsset))
    _sig(lib, "hala_simd_dispatch_record_init", [POINTER(HalaSimdIsaDispatchRecord)], c_int)
    _sig(lib, "hala_simd_numeric_drift_compare", [c_int, c_double, _dp, _dp, c_int64, c_double, c_double, POINTER(HalaSimdNumericDrift)], c_int)
    _sig(lib, "hala_simd_sum_f64", [_dp, c_int64], c_double)
    _sig(lib, "hala_simd_dot_f64", [_dp, _dp, c_int64], c_double)
    _sig(lib, "hala_simd_axpy_f64", [c_double, _dp, _dp, c_int64])
    _sig(lib, "hala_simd_nrm2_f64", [_dp, c_int64], c_double)
    _sig(lib, "hala_simd_scal_f64", [c_double, _dp, c_int64])
    _sig(lib, "hala_simd_copy_f64", [_dp, _dp, c_int64])
    _sig(lib, "hala_simd_asum_f64", [_dp, c_int64], c_double)
    _sig(lib, "hala_simd_max_f64", [_dp, c_int64], c_double)
    _sig(lib, "hala_simd_min_f64", [_dp, c_int64], c_double)
    _sig(lib, "hala_simd_vmul_f64", [_dp, _dp, _dp, c_int64])
    _sig(lib, "hala_simd_vadd_f64", [_dp, _dp, _dp, c_int64])
    _sig(lib, "hala_simd_fill_f64", [c_double, _dp, c_int64])
    _sig(lib, "hala_simd_kahan_sum_f64", [_dp, c_int64], c_double)

    # Parameter sweep foundations
    _sig(lib, "hala_grid_new", [POINTER(HalaSweepPlan)], POINTER(HalaParameterGrid))
    _sig(lib, "hala_grid_free", [POINTER(HalaParameterGrid)])
    _sig(lib, "hala_sweep_result_new", [c_size_t], POINTER(HalaSweepResult))
    _sig(lib, "hala_sweep_result_free", [POINTER(HalaSweepResult)])
    _sig(lib, "hala_sweep_1d", [HalaSweepFn, c_void_p, POINTER(HalaParamAxis), c_int, POINTER(HalaSweepResult)], c_int)
    _sig(lib, "hala_sweep_2d", [HalaSweepFn, c_void_p, POINTER(HalaParamAxis), POINTER(HalaParamAxis), c_int, POINTER(HalaSweepResult)], c_int)
    _sig(lib, "hala_sweep_nd", [HalaSweepFn, c_void_p, POINTER(HalaSweepPlan), POINTER(HalaSweepResult)], c_int)
    _sig(lib, "hala_sweep_convergence_rate", [POINTER(HalaSweepResult)], c_double)

    # Optimization Advanced
    _sig(lib, "hala_optim_nelder_mead", [HalaObjFunc, _dp, c_int, c_void_p, c_double, c_int], c_int)
    _sig(lib, "hala_optim_bfgs", [HalaObjFunc, HalaGradFunc, _dp, c_int, c_void_p, c_double, c_int], c_int)
    _sig(lib, "hala_optim_lbfgs", [HalaObjFunc, HalaGradFunc, _dp, c_int, c_void_p, c_int, c_double, c_int], c_int)
    _sig(lib, "hala_optim_simulated_annealing", [HalaObjFunc, _dp, c_int, c_void_p, c_double, c_double, c_int], c_int)
    _sig(lib, "hala_optim_differential_evolution", [HalaObjFunc, _dp, c_int, c_void_p, _dp, _dp, c_int, c_int], c_int)
    _sig(lib, "hala_optim_levenberg_marquardt", [HalaResidFunc, _dp, c_int, c_int, c_void_p, c_double, c_int], c_int)

    # Statistics Advanced
    _sig(lib, "hala_stats_normal_pdf", [c_double, c_double, c_double], c_double)
    _sig(lib, "hala_stats_normal_cdf", [c_double, c_double, c_double], c_double)
    _sig(lib, "hala_stats_normal_quantile", [c_double, c_double, c_double], c_double)
    _sig(lib, "hala_stats_linear_regression", [_dp, _dp, c_int, _dp, _dp, _dp])
    _sig(lib, "hala_stats_multiple_regression", [_dp, _dp, _dp, c_int, c_int])
    _sig(lib, "hala_stats_ttest_1sample", [_dp, c_int, c_double], c_double)
    _sig(lib, "hala_stats_ttest_2sample", [_dp, c_int, _dp, c_int], c_double)
    _sig(lib, "hala_stats_kde", [_dp, c_int, _dp, _dp, c_int, c_double])

    # Signal Advanced
    _sig(lib, "hala_signal_lms", [_dp, _dp, _dp, _dp, c_int, c_int, c_double])
    _sig(lib, "hala_signal_rls", [_dp, _dp, _dp, _dp, c_int, c_int, c_double])
    _sig(lib, "hala_signal_stft", [_dp, c_int, _dp, _dp, c_int, c_int, c_int])
    _sig(lib, "hala_signal_mfcc", [_dp, c_int, _dp, c_int, c_int, c_int, c_int])
    _sig(lib, "hala_signal_hilbert", [_dp, _dp, _dp, c_int])
    _sig(lib, "hala_signal_emd", [_dp, _dp, c_int, c_int, _ip])
    _sig(lib, "hala_signal_peak_detect", [_dp, c_int, _ip, _ip, c_double, c_int])
    _sig(lib, "hala_signal_resample", [_dp, c_int, _dp, c_int])

    # Machine Learning
    _sig(lib, "hala_ml_kmeans", [_dp, _ip, _dp, c_int, c_int, c_int, c_int])
    _sig(lib, "hala_ml_knn_classify", [_dp, _ip, c_int, _dp, _ip, c_int, c_int, c_int])
    _sig(lib, "hala_ml_linear_regression", [_dp, _dp, _dp, c_int, c_int])
    _sig(lib, "hala_ml_logistic_regression", [_dp, _ip, _dp, c_int, c_int, c_double, c_int])
    _sig(lib, "hala_ml_pca", [_dp, _dp, _dp, c_int, c_int, c_int])
    _sig(lib, "hala_ml_dbscan", [_dp, _ip, c_int, c_int, c_double, c_int])

    # Symbolic
    _sig(lib, "hala_sym_number", [c_double], c_void_p)
    _sig(lib, "hala_sym_variable", [c_char_p], c_void_p)
    _sig(lib, "hala_sym_add", [c_void_p, c_void_p], c_void_p)
    _sig(lib, "hala_sym_mul", [c_void_p, c_void_p], c_void_p)
    _sig(lib, "hala_sym_pow", [c_void_p, c_void_p], c_void_p)
    _sig(lib, "hala_sym_sin", [c_void_p], c_void_p)
    _sig(lib, "hala_sym_cos", [c_void_p], c_void_p)
    _sig(lib, "hala_sym_exp", [c_void_p], c_void_p)
    _sig(lib, "hala_sym_log", [c_void_p], c_void_p)
    _sig(lib, "hala_sym_diff", [c_void_p, c_char_p], c_void_p)
    _sig(lib, "hala_sym_simplify", [c_void_p], c_void_p)
    _sig(lib, "hala_sym_eval", [c_void_p, POINTER(c_char_p), _dp, c_int], c_double)
    _sig(lib, "hala_sym_to_string", [c_void_p, c_char_p, c_int], c_int)
    _sig(lib, "hala_sym_free_all", [])

    # Deep Learning
    _sig(lib, "hala_dl_tensor_create", [_ip, c_int], c_void_p)
    _sig(lib, "hala_dl_tensor_free", [c_void_p])
    _sig(lib, "hala_dl_gemm", [_dp, _dp, _dp, c_int, c_int, c_int])
    _sig(lib, "hala_dl_relu", [_dp, _dp, c_int])
    _sig(lib, "hala_dl_sigmoid", [_dp, _dp, c_int])
    _sig(lib, "hala_dl_softmax", [_dp, _dp, c_int])
    _sig(lib, "hala_dl_cross_entropy", [_dp, _ip, _dp, c_int, c_int])
    _sig(lib, "hala_dl_conv2d", [_dp, _dp, _dp, c_int, c_int, c_int, c_int, c_int, c_int, c_int, c_int])
    _sig(lib, "hala_dl_batchnorm", [_dp, _dp, _dp, _dp, c_int, c_int])
    _sig(lib, "hala_dl_adam_step", [_dp, _dp, _dp, _dp, c_int, c_double, c_double, c_double, c_double, c_int])

    # Domains
    _sig(lib, "hala_comm_bpsk_mod", [_u8p, _dp, c_int])
    _sig(lib, "hala_comm_bpsk_demod", [_dp, _u8p, c_int])
    _sig(lib, "hala_comm_qpsk_mod", [_u8p, _dp, _dp, c_int])
    _sig(lib, "hala_comm_crc32", [_u8p, c_int], c_uint32)
    _sig(lib, "hala_comm_awgn", [_dp, c_int, c_double])
    _sig(lib, "hala_control_step_response", [_dp, c_int, _dp, c_int, _dp, _dp, c_int, c_double])
    _sig(lib, "hala_control_pid", [c_double, c_double, c_double, _dp, _dp, c_int, c_double])
    _sig(lib, "hala_control_bode", [_dp, c_int, _dp, c_int, _dp, _dp, _dp, c_int])
    _sig(lib, "hala_robot_fk_2link", [c_double, c_double, c_double, c_double, _dp, _dp])
    _sig(lib, "hala_robot_ik_2link", [c_double, c_double, c_double, c_double, _dp, _dp])
    _sig(lib, "hala_robot_jacobian_2link", [c_double, c_double, c_double, c_double, _dp])
    _sig(lib, "hala_phys_nbody", [_dp, _dp, _dp, c_int, c_double, c_int, c_double])
    _sig(lib, "hala_phys_spring_mass", [c_double, c_double, c_double, c_double, c_double, _dp, _dp, c_int, c_double])
    _sig(lib, "hala_geom_convex_hull", [_dp, _dp, c_int, _ip, _ip], None)
    _sig(lib, "hala_geom_point_in_polygon", [c_double, c_double, _dp, _dp, c_int], c_int)
    _sig(lib, "hala_geom_line_intersect", [c_double, c_double, c_double, c_double, c_double, c_double, c_double, c_double, _dp, _dp], c_int)
