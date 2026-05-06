import ctypes as _ct

HALA_OK = 0
HALA_ERR_NULL_PTR = -1
HALA_ERR_ALLOC = -2
HALA_ERR_SHAPE = -3
HALA_ERR_DTYPE = -4
HALA_ERR_INDEX = -5
HALA_ERR_SINGULAR = -6
HALA_ERR_CONVERGENCE = -7
HALA_ERR_INVALID_ARG = -8
HALA_ERR_NOT_IMPLEMENTED = -9
HALA_ERR_OUT_OF_MEMORY = -10

HALA_RNG_QUASI_HALTON = 0
HALA_RNG_QUASI_SOBOL = 1
HALA_RNG_QUASI_HAMMERSLEY = 2

HALA_SP_BC_NATURAL = 0
HALA_SP_BC_CLAMPED = 1
HALA_SP_BC_NOT_A_KNOT = 2
HALA_SP_BC_PERIODIC = 3

HALA_MP_PREC_F64 = 0
HALA_MP_PREC_DD = 1
HALA_MP_PREC_QD = 2
HALA_MP_PREC_ARB = 3

HALA_MP_PROMOTE_NEVER = 0
HALA_MP_PROMOTE_ON_LOSS = 1
HALA_MP_PROMOTE_ON_ILL = 2
HALA_MP_PROMOTE_ALWAYS = 3

HALA_SIMD_KERNEL_SUM_F64 = 0
HALA_SIMD_KERNEL_DOT_F64 = 1
HALA_SIMD_KERNEL_AXPY_F64 = 2
HALA_SIMD_KERNEL_NRM2_F64 = 3
HALA_SIMD_KERNEL_SCAL_F64 = 4
HALA_SIMD_KERNEL_COPY_F64 = 5
HALA_SIMD_KERNEL_ASUM_F64 = 6
HALA_SIMD_KERNEL_MAX_F64 = 7
HALA_SIMD_KERNEL_MIN_F64 = 8
HALA_SIMD_KERNEL_VMUL_F64 = 9
HALA_SIMD_KERNEL_VADD_F64 = 10
HALA_SIMD_KERNEL_FILL_F64 = 11
HALA_SIMD_KERNEL_KAHAN_SUM_F64 = 12

HALA_GRID_UNIFORM = 0
HALA_GRID_LOG = 1
HALA_GRID_CUSTOM = 2

HALA_MFUNC_EXP = 0
HALA_MFUNC_LOG = 1
HALA_MFUNC_SQRT = 2
HALA_MFUNC_POW = 3
HALA_MFUNC_SIN = 4
HALA_MFUNC_COS = 5

HALA_PARALLEL_SERIAL = 0
HALA_PARALLEL_THREAD = 1
HALA_PARALLEL_SIMD = 2

HALA_ABI_VERSION_MAJOR = 0
HALA_ABI_VERSION_MINOR = 3
HALA_ABI_VERSION_PATCH = 0
HALA_ABI_VERSION_PACKED = (
    (HALA_ABI_VERSION_MAJOR << 24)
    | (HALA_ABI_VERSION_MINOR << 16)
    | HALA_ABI_VERSION_PATCH
)
HALA_HANDLE_MAGIC = 0x48614C61
HALA_HANDLE_INVALID = 0x0000
HALA_HANDLE_CONTEXT = 0x0001
HALA_HANDLE_ERROR = 0x0002
HALA_HANDLE_CANCEL = 0x0003
HALA_HANDLE_WARNINGS = 0x0004
HALA_HANDLE_POOL = 0x0005
HALA_HANDLE_ARRAY = 0x0100
HALA_HANDLE_SPARSE_MAT = 0x0101
HALA_HANDLE_GRAPH = 0x0102
HALA_HANDLE_MESH = 0x0103
HALA_HANDLE_LINALG_RESULT = 0x0200
HALA_HANDLE_ODE_SYSTEM = 0x0201
HALA_HANDLE_OPTIM_PROBLEM = 0x0202
HALA_HANDLE_FFT_PLAN = 0x0203
HALA_HANDLE_FILE_READER = 0x0300
HALA_HANDLE_FILE_WRITER = 0x0301
HALA_HANDLE_CODEC = 0x0302
HALA_HANDLE_DEVICE = 0x0400
HALA_HANDLE_STREAM = 0x0401
HALA_HANDLE_KERNEL = 0x0402
HALA_HANDLE_PLUGIN = 0x0500
HALA_HANDLE_USER = 0x0F00
HALA_OWN_OWNED = 0
HALA_OWN_BORROWED = 1
HALA_OWN_SHARED = 2
HALA_FFI_VOID = 0
HALA_FFI_BOOL = 1
HALA_FFI_INT8 = 2
HALA_FFI_INT16 = 3
HALA_FFI_INT32 = 4
HALA_FFI_INT64 = 5
HALA_FFI_UINT8 = 6
HALA_FFI_UINT16 = 7
HALA_FFI_UINT32 = 8
HALA_FFI_UINT64 = 9
HALA_FFI_FLOAT32 = 10
HALA_FFI_FLOAT64 = 11
HALA_FFI_COMPLEX64 = 12
HALA_FFI_COMPLEX128 = 13
HALA_FFI_STRING = 14
HALA_FFI_BYTES = 15
HALA_FFI_HANDLE = 16
HALA_FFI_STATUS = 17
HALA_FFI_PTR = 18
HALA_PLUGIN_ENTRY_NAME = b"hala_plugin_entry"

_dp = _ct.POINTER(_ct.c_double)
_ip = _ct.POINTER(_ct.c_int)


class HalaRngState(_ct.Structure):
    _fields_ = [("s", _ct.c_uint64 * 4)]


class HalaPagePoolConfig(_ct.Structure):
    _fields_ = [
        ("page_size", _ct.c_size_t),
        ("max_pages", _ct.c_size_t),
        ("initial_pages", _ct.c_size_t),
        ("use_large_pages", _ct.c_bool),
        ("zero_on_alloc", _ct.c_bool),
    ]


class HalaObjPoolConfig(_ct.Structure):
    _fields_ = [
        ("object_size", _ct.c_size_t),
        ("alignment", _ct.c_size_t),
        ("slab_capacity", _ct.c_size_t),
        ("max_slabs", _ct.c_size_t),
        ("zero_on_alloc", _ct.c_bool),
        ("name", _ct.c_char_p),
    ]


class HalaPoolBlock(_ct.Structure):
    pass


HalaPoolBlock._fields_ = [
    ("data", _ct.c_void_p),
    ("size", _ct.c_size_t),
    ("used", _ct.c_size_t),
    ("next", _ct.POINTER(HalaPoolBlock)),
]


class HalaPool(_ct.Structure):
    _fields_ = [
        ("head", _ct.POINTER(HalaPoolBlock)),
        ("block_size", _ct.c_size_t),
        ("total_alloc", _ct.c_size_t),
        ("total_used", _ct.c_size_t),
    ]


HalaArena = HalaPool


class HalaDeviceLease(_ct.Structure):
    _fields_ = [
        ("ptr", _ct.c_void_p),
        ("size", _ct.c_size_t),
        ("mem_type", _ct.c_int),
        ("device_id", _ct.c_int32),
        ("lease_id", _ct.c_uint32),
        ("acquire_time", _ct.c_int64),
        ("is_active", _ct.c_bool),
    ]


class HalaLeakEntry(_ct.Structure):
    _fields_ = [
        ("ptr", _ct.c_void_p),
        ("size", _ct.c_size_t),
        ("file", _ct.c_char_p),
        ("line", _ct.c_int),
        ("func", _ct.c_char_p),
        ("timestamp_us", _ct.c_int64),
        ("thread_id", _ct.c_uint32),
    ]


class HalaFragStats(_ct.Structure):
    _fields_ = [
        ("page_pool_total_pages", _ct.c_size_t),
        ("page_pool_active_pages", _ct.c_size_t),
        ("page_pool_cached_pages", _ct.c_size_t),
        ("page_pool_total_bytes", _ct.c_size_t),
        ("obj_pool_count", _ct.c_size_t),
        ("obj_pool_total_objects", _ct.c_size_t),
        ("obj_pool_active_objects", _ct.c_size_t),
        ("obj_pool_total_bytes", _ct.c_size_t),
        ("obj_pool_utilization", _ct.c_double),
        ("lease_active_count", _ct.c_size_t),
        ("lease_total_bytes", _ct.c_size_t),
        ("leak_count", _ct.c_size_t),
        ("leak_bytes", _ct.c_size_t),
        ("global_alloc_count", _ct.c_int64),
        ("global_free_count", _ct.c_int64),
        ("global_bytes_current", _ct.c_int64),
        ("global_peak_bytes", _ct.c_int64),
        ("fragmentation_ratio", _ct.c_double),
    ]


class HalaMemStats(_ct.Structure):
    _fields_ = [
        ("alloc_count", _ct.c_int64),
        ("free_count", _ct.c_int64),
        ("bytes_allocated", _ct.c_int64),
        ("peak_bytes", _ct.c_int64),
    ]


class HalaAbiInfo(_ct.Structure):
    _fields_ = [
        ("magic", _ct.c_uint32),
        ("abi_version", _ct.c_uint32),
        ("struct_size", _ct.c_uint32),
        ("build_id", _ct.c_char_p),
        ("compiler", _ct.c_char_p),
        ("pointer_size", _ct.c_uint32),
        ("alignment", _ct.c_uint32),
    ]


class HalaHandle(_ct.Structure):
    _fields_ = [
        ("magic", _ct.c_uint32),
        ("type_tag", _ct.c_uint16),
        ("ownership", _ct.c_uint8),
        ("flags", _ct.c_uint8),
        ("generation", _ct.c_uint32),
        ("reserved", _ct.c_uint32),
        ("ptr", _ct.c_void_p),
        ("ref_count", _ct.POINTER(_ct.c_int32)),
    ]


class HalaFfiTypeDesc(_ct.Structure):
    _fields_ = [
        ("type", _ct.c_int),
        ("size", _ct.c_uint32),
        ("alignment", _ct.c_uint32),
        ("name", _ct.c_char_p),
        ("c_type", _ct.c_char_p),
        ("rust_type", _ct.c_char_p),
        ("python_type", _ct.c_char_p),
    ]


HalaPluginInitFn = _ct.CFUNCTYPE(_ct.c_int)
HalaPluginShutdownFn = _ct.CFUNCTYPE(None)
HalaDestructorFn = _ct.CFUNCTYPE(None, _ct.c_void_p)


class HalaPluginDesc(_ct.Structure):
    _fields_ = [
        ("abi_info", _ct.POINTER(HalaAbiInfo)),
        ("plugin_name", _ct.c_char_p),
        ("plugin_version", _ct.c_char_p),
        ("init", HalaPluginInitFn),
        ("shutdown", HalaPluginShutdownFn),
    ]


class HalaRngMcResult(_ct.Structure):
    _fields_ = [
        ("mean", _ct.c_double),
        ("variance", _ct.c_double),
        ("std_error", _ct.c_double),
        ("n_samples", _ct.c_uint64),
        ("converged", _ct.c_int32),
    ]


class HalaRngQuasiState(_ct.Structure):
    _fields_ = [
        ("type", _ct.c_int),
        ("dimension", _ct.c_int32),
        ("index", _ct.c_uint64),
    ]


HalaRngMcFunc = _ct.CFUNCTYPE(_ct.c_double, _dp, _ct.c_int32, _ct.c_void_p)


class HalaSpBc(_ct.Structure):
    _fields_ = [
        ("type", _ct.c_int),
        ("left_value", _ct.c_double),
        ("right_value", _ct.c_double),
    ]


class HalaSpSegment(_ct.Structure):
    _fields_ = [
        ("x", _ct.c_double),
        ("a", _ct.c_double),
        ("b", _ct.c_double),
        ("c", _ct.c_double),
        ("d", _ct.c_double),
    ]


class HalaSpCurvatureCard(_ct.Structure):
    _fields_ = [
        ("max_curvature", _ct.c_double),
        ("min_curvature", _ct.c_double),
        ("max_curvature_x", _ct.c_double),
        ("inflection_count", _ct.c_int32),
        ("total_arc_length", _ct.c_double),
        ("c2_continuous", _ct.c_int32),
    ]


class HalaSpCubic(_ct.Structure):
    _fields_ = [
        ("segments", _ct.POINTER(HalaSpSegment)),
        ("n_segments", _ct.c_int32),
        ("bc", HalaSpBc),
        ("x_min", _ct.c_double),
        ("x_max", _ct.c_double),
    ]


class HalaSpBspline(_ct.Structure):
    _fields_ = [
        ("knots", _dp),
        ("control_points", _dp),
        ("n_knots", _ct.c_int32),
        ("n_ctrl", _ct.c_int32),
        ("degree", _ct.c_int32),
    ]


class HalaSpBezier(_ct.Structure):
    _fields_ = [
        ("cx", _dp),
        ("cy", _dp),
        ("n", _ct.c_int32),
    ]


class HalaMpDd(_ct.Structure):
    _fields_ = [
        ("hi", _ct.c_double),
        ("lo", _ct.c_double),
    ]


class HalaMpSwitchEvent(_ct.Structure):
    _fields_ = [
        ("from_prec", _ct.c_int),
        ("to_prec", _ct.c_int),
        ("timestamp_ns", _ct.c_uint64),
        ("reason", _ct.c_char_p),
    ]


class HalaMpSwitchTrace(_ct.Structure):
    _fields_ = [
        ("events", HalaMpSwitchEvent * 32),
        ("count", _ct.c_uint32),
        ("current_prec", _ct.c_int),
    ]


class HalaMpPromoteCard(_ct.Structure):
    _fields_ = [
        ("policy", _ct.c_int),
        ("max_prec", _ct.c_int),
        ("loss_threshold", _ct.c_double),
        ("condition_threshold", _ct.c_double),
        ("promotions_done", _ct.c_uint32),
        ("demotions_done", _ct.c_uint32),
    ]


class HalaMpTrustedResult(_ct.Structure):
    _fields_ = [
        ("value_f64", _ct.c_double),
        ("value_dd", HalaMpDd),
        ("computed_at", _ct.c_int),
        ("estimated_error", _ct.c_double),
        ("reliable_digits", _ct.c_int32),
        ("verified", _ct.c_int32),
    ]


class HalaMpSession(_ct.Structure):
    _fields_ = [
        ("active_prec", _ct.c_int),
        ("promote", HalaMpPromoteCard),
        ("trace", HalaMpSwitchTrace),
        ("operation_count", _ct.c_uint32),
    ]


class HalaSimdVectorPathAsset(_ct.Structure):
    _fields_ = [
        ("kernel", _ct.c_int),
        ("kernel_name", _ct.c_char_p),
        ("path_kind", _ct.c_int),
        ("path_name", _ct.c_char_p),
        ("lane_width", _ct.c_int32),
        ("unroll_factor", _ct.c_int32),
        ("requires_alignment", _ct.c_int32),
        ("overlap_safe", _ct.c_int32),
        ("deterministic", _ct.c_int32),
        ("drift_policy", _ct.c_char_p),
    ]


class HalaSimdIsaDispatchRecord(_ct.Structure):
    _fields_ = [
        ("requested_isa", _ct.c_char_p),
        ("resolved_isa", _ct.c_char_p),
        ("compiler_name", _ct.c_char_p),
        ("os_name", _ct.c_char_p),
        ("lane_width", _ct.c_int32),
        ("uses_scalar_fallback", _ct.c_int32),
        ("supports_unaligned_access", _ct.c_int32),
        ("overlap_safe_copy", _ct.c_int32),
        ("prefers_compensated_reduction", _ct.c_int32),
        ("asset_count", _ct.c_int32),
    ]


class HalaSimdNumericDrift(_ct.Structure):
    _fields_ = [
        ("kernel", _ct.c_int),
        ("kernel_name", _ct.c_char_p),
        ("sample_count", _ct.c_int64),
        ("compared_as_vector", _ct.c_int32),
        ("reference_metric", _ct.c_double),
        ("candidate_metric", _ct.c_double),
        ("aggregate_abs_diff", _ct.c_double),
        ("max_abs_diff", _ct.c_double),
        ("max_rel_diff", _ct.c_double),
        ("tolerance_abs", _ct.c_double),
        ("tolerance_rel", _ct.c_double),
        ("within_tolerance", _ct.c_int32),
    ]


class HalaSimdFallbackStatement(_ct.Structure):
    _fields_ = [
        ("backend_name", _ct.c_char_p),
        ("os_name", _ct.c_char_p),
        ("compiler_name", _ct.c_char_p),
        ("enabled", _ct.c_int32),
        ("lane_width", _ct.c_int32),
        ("max_unroll_factor", _ct.c_int32),
        ("supports_unaligned_access", _ct.c_int32),
        ("overlap_safe_copy", _ct.c_int32),
        ("deterministic_reduction", _ct.c_int32),
        ("supports_low_end_cpu", _ct.c_int32),
        ("statement", _ct.c_char_p),
    ]


class HalaParamAxis(_ct.Structure):
    _fields_ = [
        ("name", _ct.c_char_p),
        ("lo", _ct.c_double),
        ("hi", _ct.c_double),
        ("n_steps", _ct.c_int),
        ("spacing", _ct.c_int),
        ("custom_points", _dp),
    ]


class HalaSweepPlan(_ct.Structure):
    _fields_ = [
        ("axes", _ct.POINTER(HalaParamAxis)),
        ("n_axes", _ct.c_int),
        ("parallel", _ct.c_int),
        ("n_threads", _ct.c_int),
        ("timeout_ms", _ct.c_double),
        ("store_all", _ct.c_int),
    ]


class HalaParameterGrid(_ct.Structure):
    _fields_ = [
        ("coords", _dp),
        ("n_points", _ct.c_size_t),
        ("n_axes", _ct.c_int),
        ("shape", _ip),
    ]


class HalaSweepResult(_ct.Structure):
    _fields_ = [
        ("grid", _ct.POINTER(HalaParameterGrid)),
        ("values", _dp),
        ("errors", _dp),
        ("converged", _ip),
        ("n_points", _ct.c_size_t),
        ("elapsed_ms", _ct.c_double),
        ("n_failed", _ct.c_int),
    ]


HalaSweepFn = _ct.CFUNCTYPE(_ct.c_double, _dp, _ct.c_int, _ct.c_void_p)


class HalaMatfuncReq(_ct.Structure):
    _fields_ = [
        ("A", _ct.c_void_p),
        ("func", _ct.c_int32),
        ("param", _ct.c_double),
        ("flags", _ct.c_int32),
    ]


class HalaMatfuncEvidence(_ct.Structure):
    _fields_ = [
        ("frobenius_residual", _ct.c_double),
        ("spectral_norm_est", _ct.c_double),
        ("scaling_squarings", _ct.c_int32),
        ("pade_order", _ct.c_int32),
    ]


class HalaMatfuncResult(_ct.Structure):
    _fields_ = [
        ("result", _ct.c_void_p),
        ("evidence", HalaMatfuncEvidence),
        ("status", _ct.c_int32),
    ]
