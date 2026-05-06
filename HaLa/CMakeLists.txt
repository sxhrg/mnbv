cmake_minimum_required(VERSION 3.18)
project(HaLa VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ── Options ──────────────────────────────────────────────────────
option(HALA_BUILD_TESTS    "Build C/C++ tests"           ON)
option(HALA_BUILD_PYTHON   "Build Python bindings"       OFF)
option(HALA_BUILD_SHARED   "Build shared library"        ON)
option(HALA_BUILD_RUST     "Build Rust modules"          ON)
option(HALA_BUILD_ZIG      "Build Zig modules"           ON)
option(HALA_BUILD_LEGACY_RUNTIME "Build legacy C domain runtime modules" ON)
option(HALA_BUILD_NUMERIC_BENCHMARKS "Build numeric benchmark harnesses" ON)
option(HALA_ENABLE_AVX2    "Enable AVX2 if available"    ON)
option(HALA_ENABLE_AVX512  "Enable AVX-512 if available" OFF)
option(HALA_WITH_TRUSTED_BLAS "Build optional trusted BLAS parity tests when BLAS is available" OFF)

# ── Platform detection ───────────────────────────────────────────
include(cmake/HalaPlatform.cmake)
include(cmake/HalaCompilerFlags.cmake)
include(cmake/HalaPython.cmake)

# Python 打包会把 .pyd/.dll 收敛到同一目录，避免 Windows 多配置生成器把产物拆散。
hala_resolve_python_artifact_layout()

# ── Include paths ────────────────────────────────────────────────
set(HALA_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/csrc/include)

if(MSVC)
    add_compile_definitions(_USE_MATH_DEFINES)
endif()

function(hala_mark_component_exports target_name)
    # Windows 统一 DLL 会把这些归档整体并入 `hala_c`；组件对象若未按“正在构建共享库”编译，
    # `HALA_EXPORT` 会退化成 `dllimport`，在自调用与 import-lib 生成阶段留下伪缺符号。
    if(HALA_BUILD_SHARED)
        target_compile_definitions(${target_name} PRIVATE HALA_BUILDING HALA_BUILD_SHARED)
    else()
        target_compile_definitions(${target_name} PRIVATE HALA_BUILDING)
    endif()
endfunction()

function(hala_apply_ieee_test_flags target_name)
    # Tests assert NaN/Inf behavior explicitly, so they must not inherit
    # fast-math assumptions from the production optimization profile.
    if(MSVC)
        target_compile_options(${target_name} PRIVATE /fp:precise)
    else()
        target_compile_options(${target_name} PRIVATE -fno-fast-math)
    endif()
endfunction()

# ══════════════════════════════════════════════════════════════════
#  Layer 0: hala_core (C core engine)
#  数组、类型、内存、SIMD、广播、逐元素、归约、矩阵乘
# ══════════════════════════════════════════════════════════════════
set(HALA_CORE_SOURCES
    csrc/core/hala_init.c
    csrc/core/hala_runtime.c
    csrc/core/hala_abi.c
    csrc/core/hala_mempool.c
    csrc/core/hala_scalar.c
    csrc/core/hala_container.c
    csrc/core/hala_numcore.c
    csrc/core/hala_dtype.c
    csrc/core/hala_memory.c
    csrc/core/hala_simd.c
    csrc/core/hala_array.c
    csrc/core/hala_broadcast.c
    csrc/core/hala_elementwise.c
    csrc/core/hala_reduce.c
    csrc/core/hala_matmul.c
)

if(HALA_BUILD_SHARED)
    add_library(hala_core SHARED ${HALA_CORE_SOURCES})
    target_compile_definitions(hala_core PRIVATE HALA_BUILDING HALA_BUILD_SHARED)
else()
    add_library(hala_core STATIC ${HALA_CORE_SOURCES})
    target_compile_definitions(hala_core PRIVATE HALA_BUILDING)
endif()

target_include_directories(hala_core PUBLIC ${HALA_INCLUDE_DIR})
target_link_libraries(hala_core PRIVATE ${HALA_MATH_LIB})
if(HALA_BUILD_PYTHON AND HALA_PYTHON_ARTIFACT_DIR)
    hala_apply_python_output_dirs(hala_core "${HALA_PYTHON_ARTIFACT_DIR}")
endif()

set(HALA_SCHEDULER_SOURCES
    csrc/accel/task_scheduler.c
)
add_library(hala_scheduler STATIC ${HALA_SCHEDULER_SOURCES})
target_include_directories(hala_scheduler PUBLIC
    ${HALA_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/accel
)
hala_mark_component_exports(hala_scheduler)

set(HALA_SHELL_SOURCES
    csrc/shell/types.cpp
    csrc/shell/event/event_bus.cpp
    csrc/shell/context/active_context.cpp
    csrc/shell/delivery/delivery_registry.cpp
    csrc/shell/delivery/offline_distribution_registry.cpp
    csrc/shell/delivery/release_train_registry.cpp
    csrc/shell/route/route_registry.cpp
    csrc/shell/workspace/panel_layout.cpp
    csrc/shell/workspace/workspace_session.cpp
    csrc/shell/result_dock/result_dock.cpp
    csrc/shell/recent/recent_projects.cpp
    csrc/shell/recovery/crash_recovery.cpp
)
add_library(hala_shell STATIC ${HALA_SHELL_SOURCES})
target_include_directories(hala_shell PUBLIC ${HALA_INCLUDE_DIR})
target_compile_features(hala_shell PUBLIC cxx_std_20)
hala_mark_component_exports(hala_shell)
find_package(Threads QUIET)
if(Threads_FOUND)
    target_link_libraries(hala_shell PUBLIC Threads::Threads)
endif()
if(WIN32)
    target_link_libraries(hala_shell PUBLIC ole32)
endif()

# ══════════════════════════════════════════════════════════════════
#  Layer 1: Algorithm libraries (C++)
# ══════════════════════════════════════════════════════════════════

# ── hala_linalg ──────────────────────────────────────────────────
set(HALA_NUMERIC_KERNEL_SOURCES
    csrc/accel/cpu_isa.c
    csrc/numeric/reduction.cpp
    csrc/numeric/blas1.cpp
    csrc/numeric/anomaly.c
    csrc/numeric/complex.c
    csrc/numeric/constants.c
    csrc/numeric/float_model.c
    csrc/numeric/float_utils.c
    csrc/numeric/multiprecision.c
    csrc/numeric/autoselect.c
    csrc/numeric/error_propagation.c
    csrc/numeric/interval.c
    csrc/numeric/interp.c
    csrc/numeric/diff.c
    csrc/numeric/quadrature.c
    csrc/numeric/rootfind.c
    csrc/numeric/paramsweep.c
    csrc/numeric/units.c
    csrc/numeric/simd/dispatch.cpp
    csrc/numeric/winsimd.c
    csrc/numeric/formatbridge.c
    csrc/numeric/hala_ode_foundation.c
    csrc/numeric/quality.c
    csrc/numeric/random.c
    csrc/numeric/series.c
    csrc/numeric/spline.c
    csrc/numeric/tutorial.c
)
if(NOT HALA_BUILD_LEGACY_RUNTIME)
    list(APPEND HALA_NUMERIC_KERNEL_SOURCES
        csrc/numeric/matfunc.c
    )
endif()
add_library(hala_numeric_kernel STATIC ${HALA_NUMERIC_KERNEL_SOURCES})
target_include_directories(hala_numeric_kernel PUBLIC
    ${HALA_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/numeric
)
target_compile_definitions(hala_numeric_kernel PRIVATE
    HALA_NUMERIC_COMPILE_AVX2=$<BOOL:${HALA_ENABLE_AVX2}>
    HALA_NUMERIC_COMPILE_AVX512=$<BOOL:${HALA_ENABLE_AVX512}>
)
target_link_libraries(hala_numeric_kernel PUBLIC hala_core PRIVATE ${HALA_MATH_LIB})
hala_mark_component_exports(hala_numeric_kernel)
set(HALA_NUMERIC_IEEE_SOURCES
    csrc/numeric/diff.c
    csrc/numeric/interval.c
    csrc/numeric/multiprecision.c
    csrc/numeric/quality.c
    csrc/numeric/winsimd.c
    csrc/numeric/simd/dispatch.cpp
)
if(MSVC)
    set_source_files_properties(
        ${HALA_NUMERIC_IEEE_SOURCES}
        PROPERTIES COMPILE_OPTIONS "/fp:precise"
    )
else()
    set_source_files_properties(
        ${HALA_NUMERIC_IEEE_SOURCES}
        PROPERTIES COMPILE_OPTIONS "-fno-fast-math"
    )
endif()

set(HALA_LINALG_SOURCES
    csrc/core/hala_dense_linalg.c
    csrc/core/hala_lstsq_governance.c
    csrc/core/hala_eigen_governance.c
    csrc/linalg/foundation.cpp
    csrc/linalg/lu.cpp
    csrc/linalg/qr.cpp
    csrc/linalg/cholesky.cpp
    csrc/linalg/svd.cpp
    csrc/linalg/eigen.cpp
    csrc/linalg/ldl.cpp
    csrc/linalg/schur.cpp
    csrc/linalg/solve.cpp
)
add_library(hala_linalg STATIC ${HALA_LINALG_SOURCES})
target_include_directories(hala_linalg PUBLIC ${HALA_INCLUDE_DIR})
target_link_libraries(hala_linalg PUBLIC hala_core)
hala_mark_component_exports(hala_linalg)

# ── hala_fft ─────────────────────────────────────────────────────
set(HALA_FFT_SOURCES
    csrc/fft/cooley_tukey.cpp
    csrc/fft/bluestein.cpp
    csrc/fft/rfft.cpp
    csrc/fft/fft_nd.cpp
)
add_library(hala_fft STATIC ${HALA_FFT_SOURCES})
target_include_directories(hala_fft PUBLIC ${HALA_INCLUDE_DIR})
target_link_libraries(hala_fft PUBLIC hala_core)
hala_mark_component_exports(hala_fft)

# ── hala_ode ─────────────────────────────────────────────────────
set(HALA_ODE_SOURCES
    csrc/ode/rk4.cpp
    csrc/ode/dopri5.cpp
    csrc/ode/bdf.cpp
    csrc/ode/adams.cpp
    csrc/ode/radau.c
    csrc/ode/bvp.c
    csrc/ode/ode_system.c
    csrc/ode/ode_config.c
    csrc/ode/ode_event.c
    csrc/ode/step_control.c
    csrc/ode/ode_solve.c
)
add_library(hala_ode STATIC ${HALA_ODE_SOURCES})
target_include_directories(hala_ode PUBLIC ${HALA_INCLUDE_DIR})
target_link_libraries(hala_ode PUBLIC hala_core hala_numeric_kernel)
hala_mark_component_exports(hala_ode)

# ── hala_optim ───────────────────────────────────────────────────
set(HALA_OPTIM_SOURCES
    csrc/optim/lbfgs.cpp
    csrc/optim/newton.cpp
    csrc/optim/nelder_mead.cpp
    csrc/optim/constrained.cpp
    csrc/optim/optim_base.c
)
add_library(hala_optim STATIC ${HALA_OPTIM_SOURCES})
target_include_directories(hala_optim PUBLIC ${HALA_INCLUDE_DIR})
target_link_libraries(hala_optim PUBLIC hala_core)
hala_mark_component_exports(hala_optim)

# ── hala_special ─────────────────────────────────────────────────
set(HALA_SPECIAL_SOURCES
    csrc/special/gamma.cpp
    csrc/special/bessel.cpp
    csrc/special/erf.cpp
    csrc/special/elliptic.cpp
    csrc/special/airy.c
    csrc/special/elliptic_inc.c
    csrc/special/expint.c
    csrc/special/orthopoly.c
    csrc/special/struve.c
    csrc/special/zeta.c
)
add_library(hala_special STATIC ${HALA_SPECIAL_SOURCES})
target_include_directories(hala_special PUBLIC ${HALA_INCLUDE_DIR})
target_link_libraries(hala_special PUBLIC hala_core)
hala_mark_component_exports(hala_special)

# ── hala_signal ──────────────────────────────────────────────────
set(HALA_SIGNAL_SOURCES
    csrc/signal/filter_design.cpp
    csrc/signal/convolution.cpp
    csrc/signal/window.cpp
    csrc/signal/spectral.cpp
)
add_library(hala_signal STATIC ${HALA_SIGNAL_SOURCES})
target_include_directories(hala_signal PUBLIC ${HALA_INCLUDE_DIR})
target_link_libraries(hala_signal PUBLIC hala_core hala_fft)
hala_mark_component_exports(hala_signal)

# ── hala_image ───────────────────────────────────────────────────
set(HALA_IMAGE_SOURCES
    csrc/image/conv2d.cpp
    csrc/image/morphology.cpp
    csrc/image/transform.cpp
    csrc/image/histogram.cpp
    csrc/image/color_convert_core.c
    csrc/image/color_convert_image.c
    csrc/image/pixel.c
    csrc/image/image_io_core.c
    csrc/image/image_codec_bmp.c
    csrc/image/image_codec_pnm.c
    csrc/image/image_codec_qoi.c
    csrc/image/image_codec_tga.c
    csrc/image/filter_conv_morph.c
    csrc/image/feature_detect.c
    csrc/image/geom_transform.c
    csrc/image/geom_image_ops.c
    csrc/image/segment.c
    csrc/image/registration.c
)
add_library(hala_image STATIC ${HALA_IMAGE_SOURCES})
target_include_directories(hala_image PUBLIC ${HALA_INCLUDE_DIR})
target_link_libraries(hala_image PUBLIC hala_core hala_fft)
hala_mark_component_exports(hala_image)

# ── hala_stats ───────────────────────────────────────────────────
set(HALA_STATS_SOURCES
    csrc/stats/distributions.cpp
    csrc/stats/hypothesis.cpp
    csrc/stats/regression.cpp
)
add_library(hala_stats STATIC ${HALA_STATS_SOURCES})
target_include_directories(hala_stats PUBLIC ${HALA_INCLUDE_DIR})
target_link_libraries(hala_stats PUBLIC hala_core hala_special hala_linalg)
hala_mark_component_exports(hala_stats)

# ── hala_sparse ──────────────────────────────────────────────────
set(HALA_SPARSE_SOURCES
    csrc/sparse/formats.cpp
    csrc/sparse/linalg_governance.cpp
    csrc/sparse/spmv.cpp
    csrc/sparse/iterative.cpp
)
add_library(hala_sparse STATIC ${HALA_SPARSE_SOURCES})
target_include_directories(hala_sparse PUBLIC ${HALA_INCLUDE_DIR})
target_link_libraries(hala_sparse PUBLIC hala_core)
hala_mark_component_exports(hala_sparse)

set(HALA_ML_SOURCES
    csrc/ml/hala_ml.c
)
add_library(hala_ml STATIC ${HALA_ML_SOURCES})
target_include_directories(hala_ml PUBLIC
    ${HALA_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/ml
)
target_link_libraries(hala_ml PUBLIC hala_core PRIVATE ${HALA_MATH_LIB})
hala_mark_component_exports(hala_ml)

set(HALA_SYMBOLIC_NATIVE_SOURCES
    csrc/symbolic/hala_symbolic_expr.c
    csrc/symbolic/hala_symbolic_foundation.c
)
# The newer symbolic expression/foundation engine currently overlaps the
# historical `hala_sym_*` ABI exported by `hala_algorithms.h` and
# `csrc/legacy/hala_symbolic.c`. Build it as an opt-in native component and
# root-level test dependency for now, but keep it out of the unified `hala_c`
# export surface until the legacy symbolic ABI is retired.
add_library(hala_symbolic_native STATIC ${HALA_SYMBOLIC_NATIVE_SOURCES})
target_include_directories(hala_symbolic_native PUBLIC
    ${HALA_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/symbolic
)
target_link_libraries(hala_symbolic_native PUBLIC hala_core PRIVATE ${HALA_MATH_LIB})
hala_mark_component_exports(hala_symbolic_native)

# ══════════════════════════════════════════════════════════════════
#  Layer 1.5: Legacy C domain modules (csrc/legacy/*.c)
#  原始 C 实现，涵盖数值、DL、信号、图像、图论、金融、并行等
# ══════════════════════════════════════════════════════════════════

file(GLOB HALA_LEGACY_SOURCES csrc/legacy/hala_*.c)
list(APPEND HALA_LEGACY_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/bio/hala_bio_io_index.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/circuit/hala_circuit_schematic.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/control/hala_control_classic_freeze.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/gis/hala_gis_crs.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/em/hala_em_freeze.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/fem/hala_fem_variational_freeze.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/finance/hala_finance_market_data.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/graph/hala_graph_freeze.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/physics/hala_physics_finite_volume.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/quantum/hala_quantum_state.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/robotics/hala_robotics_kinematics.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/simulate/hala_simulate_blockdiag_freeze.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/text/hala_text_intake.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/visualization/hala_visualization_2d_contract.c
)

# These legacy aggregate/full-surface implementations currently collide with
# the split stable-ABI component libraries in the unified `hala_c` link.
# Keep the phase-1/stable export surface in `hala_c` and leave the conflicting
# historical modules out of the default DLL composition.
list(REMOVE_ITEM HALA_LEGACY_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_domains.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_graph.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_fft.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_linalg.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_linalg_advanced.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_numeric_diff_root.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_numeric_advanced.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_numeric_integrate.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_numeric_interp.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_numeric_ode.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_numeric_util.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_parallel.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_signal_spectral_wavelet.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_signal_win_filt.c
    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_special.c
)

if(HALA_BUILD_LEGACY_RUNTIME AND HALA_LEGACY_SOURCES)
    add_library(hala_legacy STATIC ${HALA_LEGACY_SOURCES})
    target_include_directories(hala_legacy PUBLIC ${HALA_INCLUDE_DIR})
    target_link_libraries(hala_legacy PRIVATE ${HALA_MATH_LIB})
    hala_mark_component_exports(hala_legacy)

    # pthreads for parallel module (non-MSVC)
    if(NOT MSVC)
        find_package(Threads QUIET)
        if(Threads_FOUND)
            target_link_libraries(hala_legacy PRIVATE Threads::Threads)
        endif()
    endif()
endif()

# ══════════════════════════════════════════════════════════════════
#  C DSP audio kernels
# ══════════════════════════════════════════════════════════════════
if(TARGET hala_core AND TARGET hala_legacy)
    target_compile_definitions(hala_core PRIVATE HALA_ENABLE_LEGACY_GPU_BACKEND=1)
    target_link_libraries(hala_core PRIVATE hala_legacy)
endif()

file(GLOB HALA_AUDIO_SOURCES csrc/audio/*.c)
if(HALA_AUDIO_SOURCES)
    add_library(hala_audio STATIC ${HALA_AUDIO_SOURCES})
    target_include_directories(hala_audio PUBLIC ${HALA_INCLUDE_DIR})
    target_link_libraries(hala_audio PRIVATE ${HALA_MATH_LIB})
    hala_mark_component_exports(hala_audio)
endif()

# ══════════════════════════════════════════════════════════════════
#  Convenience target: hala_c (unified, links all C/C++ modules)
#  供 ctypes bridge (_c_bridge.py) 和 Rust FFI 使用
# ══════════════════════════════════════════════════════════════════
set(HALA_ALL_LIBS
    hala_core hala_scheduler hala_shell hala_numeric_kernel hala_linalg hala_fft hala_ode hala_optim
    hala_special hala_signal hala_image hala_stats hala_sparse hala_ml
)
if(TARGET hala_legacy)
    list(APPEND HALA_ALL_LIBS hala_legacy)
endif()
if(TARGET hala_audio)
    list(APPEND HALA_ALL_LIBS hala_audio)
endif()

add_library(hala_c SHARED csrc/core/hala_init.c)
target_include_directories(hala_c PUBLIC ${HALA_INCLUDE_DIR})

# `hala_c` 是给 ctypes/pybind 消费的统一 DLL；若只普通链接静态归档，
# Windows import lib 只会留下被入口对象实际引用到的符号，导致 bindings
# 在 `dllimport` 语义下链接不到 `hala_fft` / `hala_linalg` / `hala_signal` 等导出面。
set(HALA_UNIFIED_ARCHIVE_LIBS ${HALA_ALL_LIBS})
list(REMOVE_ITEM HALA_UNIFIED_ARCHIVE_LIBS hala_core)

target_link_libraries(hala_c PRIVATE hala_core)
if(HALA_UNIFIED_ARCHIVE_LIBS)
    if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.24")
        foreach(hala_lib IN LISTS HALA_UNIFIED_ARCHIVE_LIBS)
            target_link_libraries(hala_c PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,${hala_lib}>")
        endforeach()
    elseif(MSVC)
        target_link_libraries(hala_c PRIVATE ${HALA_UNIFIED_ARCHIVE_LIBS})
        foreach(hala_lib IN LISTS HALA_UNIFIED_ARCHIVE_LIBS)
            target_link_options(hala_c PRIVATE "/WHOLEARCHIVE:$<TARGET_FILE:${hala_lib}>")
        endforeach()
    else()
        target_link_libraries(hala_c PRIVATE "-Wl,--whole-archive" ${HALA_UNIFIED_ARCHIVE_LIBS} "-Wl,--no-whole-archive")
    endif()
endif()

set_target_properties(hala_c PROPERTIES
    OUTPUT_NAME "hala_c"
    DEFINE_SYMBOL "HALA_BUILD_SHARED"
)
hala_apply_python_output_dirs(hala_c "${HALA_PYTHON_ARTIFACT_DIR}")

# ══════════════════════════════════════════════════════════════════
#  Tests
# ══════════════════════════════════════════════════════════════════
if(HALA_BUILD_TESTS)
    enable_testing()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/csrc/tests/test_plugin_fixture.c)
        add_library(test_plugin_fixture SHARED csrc/tests/test_plugin_fixture.c)
        target_include_directories(test_plugin_fixture PRIVATE
            ${HALA_INCLUDE_DIR}
            ${CMAKE_CURRENT_SOURCE_DIR}/csrc/tests
        )
        target_compile_definitions(test_plugin_fixture PRIVATE HALA_BUILDING)
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/csrc/tests/test_plugin_bad_abi_fixture.c)
        add_library(test_plugin_bad_abi_fixture SHARED csrc/tests/test_plugin_bad_abi_fixture.c)
        target_include_directories(test_plugin_bad_abi_fixture PRIVATE
            ${HALA_INCLUDE_DIR}
            ${CMAKE_CURRENT_SOURCE_DIR}/csrc/tests
        )
        target_compile_definitions(test_plugin_bad_abi_fixture PRIVATE HALA_BUILDING)
    endif()

    # C/C++ 单元测试
    set(HALA_TEST_FILES
        csrc/tests/test_array.c
        csrc/tests/test_runtime.c
        csrc/tests/test_abi.c
        csrc/tests/test_mempool.c
        csrc/tests/test_mempool_contract.c
        csrc/tests/test_hala_header_surface.c
        csrc/tests/test_plugin_loader.c
        csrc/tests/test_image_api.c
        csrc/tests/test_image_feature_topic03.c
        csrc/tests/test_signal_topic03.cpp
        csrc/tests/test_fft.cpp
        csrc/tests/test_linalg.cpp
        csrc/tests/test_special.cpp
        csrc/tests/test_shell_delivery_registry.cpp
        csrc/tests/test_shell_foundation.cpp
        csrc/tests/test_shell_offline_distribution.cpp
        csrc/tests/test_shell_release_train_registry.cpp
        csrc/tests/test_shell_route_registry.cpp
        csrc/tests/test_shell_workspace.cpp
        csrc/tests/test_task_scheduler.c
        csrc/tests/test_dense_governance.c
        csrc/tests/test_sparse_linalg_governance.c
        csrc/tests/test_symbolic_expr.c
        csrc/tests/test_symbolic_foundation.c
        csrc/ml/hala_ml_direction09_smoke.c
        csrc/ml/hala_ml_direction09_hardware_promotion_smoke.c
        csrc/ml/hala_ml_direction09_binary_logistic_smoke.c
        csrc/ml/hala_ml_direction09_multiclass_logistic_smoke.c
        csrc/legacy/bio/test_hala_bio_io_index.c
        csrc/legacy/circuit/test_hala_circuit_schematic.c
        csrc/legacy/control/test_hala_control_classic_freeze.c
        csrc/legacy/em/test_hala_em_freeze.c
        csrc/legacy/fem/test_hala_fem_variational_freeze.c
        csrc/legacy/finance/test_hala_finance_market_data.c
        csrc/legacy/gis/test_hala_gis_crs.c
        csrc/legacy/gpu/test_hala_gpu_mempool.c
        csrc/legacy/graph/test_hala_graph_freeze.c
        csrc/legacy/physics/test_hala_physics_finite_volume.c
        csrc/legacy/quantum/test_hala_quantum_state.c
        csrc/legacy/robotics/test_hala_robotics_kinematics.c
        csrc/legacy/simulate/test_hala_simulate_blockdiag_freeze.c
        csrc/legacy/text/test_hala_text_intake.c
        csrc/legacy/visualization/test_hala_visualization_2d.c
        csrc/numeric/hala_numeric_anomaly_test.c
        csrc/numeric/hala_numeric_autoselect_test.c
        csrc/numeric/hala_numeric_complex_test.c
        csrc/numeric/hala_numeric_constants_test.c
        csrc/numeric/hala_numeric_error_propagation_test.c
        csrc/numeric/hala_numeric_float_model_test.c
        csrc/numeric/hala_numeric_multiprecision_test.c
        csrc/numeric/hala_numeric_diff_test.c
        csrc/numeric/hala_numeric_formatbridge_test.c
        csrc/numeric/hala_numeric_interp_test.c
        csrc/numeric/hala_numeric_interval_test.c
        csrc/numeric/hala_numeric_linalg_foundation_test.c
        csrc/numeric/hala_numeric_bvp_runtime_test.c
        csrc/numeric/hala_numeric_ode_foundation_test.c
        csrc/numeric/hala_numeric_ode_runtime_test.c
        csrc/numeric/hala_numeric_paramsweep_test.c
        csrc/numeric/hala_numeric_quadrature_test.c
        csrc/numeric/hala_numeric_quality_test.c
        csrc/numeric/hala_numeric_random_test.c
        csrc/numeric/hala_numeric_rootfind_test.c
        csrc/numeric/hala_numeric_series_test.c
        csrc/numeric/hala_numeric_spline_test.c
        csrc/numeric/hala_numeric_special_ext_test.c
        csrc/numeric/hala_numeric_tutorial_test.c
        csrc/numeric/hala_numeric_units_test.c
        csrc/numeric/hala_numeric_winsimd_test.c
        tests/numeric/test_reduction.cpp
        tests/numeric/test_blas1.cpp
        tests/numeric/test_dispatch.cpp
    )
    if(NOT HALA_BUILD_LEGACY_RUNTIME)
        list(APPEND HALA_TEST_FILES
            csrc/numeric/hala_numeric_matfunc_test.c
        )
    endif()
    foreach(test_file ${HALA_TEST_FILES})
        get_filename_component(test_name ${test_file} NAME_WE)
        if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${test_file})
            add_executable(${test_name} ${test_file})
            target_include_directories(${test_name} PRIVATE ${HALA_INCLUDE_DIR})
            if(test_name STREQUAL "test_dispatch")
                target_compile_definitions(${test_name} PRIVATE
                    HALA_NUMERIC_COMPILE_AVX2=$<BOOL:${HALA_ENABLE_AVX2}>
                    HALA_NUMERIC_COMPILE_AVX512=$<BOOL:${HALA_ENABLE_AVX512}>
                )
            elseif(test_name STREQUAL "hala_ml_direction09_hardware_promotion_smoke")
                target_compile_definitions(${test_name} PRIVATE
                    HALA_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}"
                )
            endif()
            if(test_name STREQUAL "test_hala_gis_crs")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/gis/hala_gis_crs.c
                )
            elseif(test_name STREQUAL "test_hala_gpu_mempool")
                target_include_directories(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/gpu
                )
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/hala_gpu.c
                )
            elseif(test_name STREQUAL "test_hala_bio_io_index")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/bio/hala_bio_io_index.c
                )
            elseif(test_name STREQUAL "test_hala_circuit_schematic")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/circuit/hala_circuit_schematic.c
                )
            elseif(test_name STREQUAL "test_hala_control_classic_freeze")
                target_include_directories(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/control
                )
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/control/hala_control_classic_freeze.c
                )
            elseif(test_name STREQUAL "test_hala_graph_freeze")
                target_include_directories(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/graph
                )
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/graph/hala_graph_freeze.c
                )
            elseif(test_name STREQUAL "test_hala_physics_finite_volume")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/physics/hala_physics_finite_volume.c
                )
            elseif(test_name STREQUAL "test_hala_quantum_state")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/quantum/hala_quantum_state.c
                )
            elseif(test_name STREQUAL "test_hala_robotics_kinematics")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/robotics/hala_robotics_kinematics.c
                )
            elseif(test_name STREQUAL "test_hala_text_intake")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/text/hala_text_intake.c
                )
            elseif(test_name STREQUAL "test_hala_visualization_2d")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/visualization/hala_visualization_2d_contract.c
                )
            elseif(test_name STREQUAL "test_hala_em_freeze")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/em/hala_em_freeze.c
                )
            elseif(test_name STREQUAL "test_hala_fem_variational_freeze")
                target_include_directories(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/fem
                )
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/fem/hala_fem_variational_freeze.c
                )
            elseif(test_name STREQUAL "test_hala_finance_market_data")
                target_include_directories(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/finance
                )
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/finance/hala_finance_market_data.c
                )
            elseif(test_name STREQUAL "hala_numeric_bvp_runtime_test")
                # Linked against hala_ode; no extra sources needed.
            elseif(test_name STREQUAL "hala_numeric_anomaly_test")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/numeric/anomaly.c
                )
            elseif(test_name STREQUAL "hala_numeric_error_propagation_test")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/numeric/error_propagation.c
                )
            elseif(test_name STREQUAL "hala_numeric_interp_test")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/numeric/interp.c
                )
            elseif(test_name STREQUAL "hala_numeric_paramsweep_test")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/numeric/paramsweep.c
                )
            elseif(test_name STREQUAL "hala_numeric_random_test")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/numeric/random.c
                )
            elseif(test_name STREQUAL "hala_numeric_matfunc_test")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/numeric/matfunc.c
                )
            elseif(test_name STREQUAL "hala_numeric_spline_test")
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/numeric/spline.c
                )
            elseif(test_name STREQUAL "test_symbolic_expr" OR test_name STREQUAL "test_symbolic_foundation")
                target_include_directories(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/symbolic
                )
                if(test_name STREQUAL "test_symbolic_expr")
                    target_sources(${test_name} PRIVATE
                        ${CMAKE_CURRENT_SOURCE_DIR}/csrc/symbolic/hala_symbolic_expr.c
                    )
                endif()
            elseif(test_name STREQUAL "test_hala_simulate_blockdiag_freeze")
                target_include_directories(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/simulate
                )
                target_sources(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/legacy/simulate/hala_simulate_blockdiag_freeze.c
                )
            elseif(test_name STREQUAL "test_task_scheduler")
                target_include_directories(${test_name} PRIVATE
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/accel
                )
            elseif(test_name STREQUAL "test_sparse_linalg_governance")
                target_include_directories(${test_name} PRIVATE
                    ${HALA_INCLUDE_DIR}
                    ${CMAKE_CURRENT_SOURCE_DIR}/csrc/sparse
                )
            endif()
            hala_apply_ieee_test_flags(${test_name})
            if(test_name STREQUAL "hala_numeric_autoselect_test")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_numeric_kernel
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "hala_numeric_anomaly_test" OR
                   test_name STREQUAL "hala_numeric_error_propagation_test" OR
                   test_name STREQUAL "hala_numeric_interp_test" OR
                   test_name STREQUAL "hala_numeric_paramsweep_test")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "hala_numeric_random_test")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "hala_numeric_matfunc_test")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "hala_numeric_spline_test")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "test_image_api" OR
                   test_name STREQUAL "test_signal_topic03" OR
                   test_name STREQUAL "test_image_feature_topic03")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                if(test_name STREQUAL "test_signal_topic03")
                    target_link_libraries(${test_name} PRIVATE
                        hala_signal
                        hala_core
                        ${HALA_MATH_LIB}
                    )
                else()
                    target_link_libraries(${test_name} PRIVATE
                        hala_image
                        hala_core
                        ${HALA_MATH_LIB}
                    )
                endif()
            elseif(test_name STREQUAL "hala_numeric_linalg_foundation_test")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_linalg
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "hala_numeric_ode_foundation_test")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_ode
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "hala_numeric_ode_runtime_test")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_ode
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "hala_numeric_bvp_runtime_test")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_ode
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "test_hala_circuit_schematic" OR
                   test_name STREQUAL "test_hala_control_classic_freeze" OR
                   test_name STREQUAL "test_hala_finance_market_data" OR
                   test_name STREQUAL "test_hala_gis_crs" OR
                   test_name STREQUAL "test_hala_gpu_mempool" OR
                   test_name STREQUAL "test_hala_graph_freeze" OR
                   test_name STREQUAL "test_hala_em_freeze" OR
                   test_name STREQUAL "test_hala_fem_variational_freeze" OR
                   test_name STREQUAL "test_hala_physics_finite_volume" OR
                   test_name STREQUAL "test_hala_quantum_state" OR
                   test_name STREQUAL "test_hala_robotics_kinematics" OR
                   test_name STREQUAL "test_hala_simulate_blockdiag_freeze" OR
                   test_name STREQUAL "test_hala_text_intake" OR
                   test_name STREQUAL "test_hala_visualization_2d" OR
                   test_name STREQUAL "test_hala_bio_io_index")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "test_symbolic_expr")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "test_symbolic_foundation")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_symbolic_native
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "test_task_scheduler")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_scheduler
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "test_sparse_linalg_governance")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_sparse
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "test_shell_delivery_registry" OR
                   test_name STREQUAL "test_shell_foundation" OR
                   test_name STREQUAL "test_shell_offline_distribution" OR
                   test_name STREQUAL "test_shell_release_train_registry" OR
                   test_name STREQUAL "test_shell_route_registry" OR
                   test_name STREQUAL "test_shell_workspace")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_shell
                )
            elseif(test_name STREQUAL "test_hala_header_surface")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                if(TARGET hala_legacy)
                    target_link_libraries(${test_name} PRIVATE
                        hala_legacy
                        hala_core
                        ${HALA_MATH_LIB}
                    )
                else()
                    target_link_libraries(${test_name} PRIVATE
                        hala_core
                        ${HALA_MATH_LIB}
                    )
                endif()
            elseif(test_name STREQUAL "test_plugin_loader")
                target_compile_definitions(${test_name} PRIVATE
                    HALA_BUILDING
                    HALA_TEST_PLUGIN_FIXTURE_PATH="$<TARGET_FILE:test_plugin_fixture>"
                    HALA_TEST_PLUGIN_BAD_ABI_FIXTURE_PATH="$<TARGET_FILE:test_plugin_bad_abi_fixture>"
                )
                add_dependencies(${test_name} test_plugin_fixture test_plugin_bad_abi_fixture)
                target_link_libraries(${test_name} PRIVATE
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "test_abi")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                # Topic 02 ABI lifecycle checks exercise sparse-handle ownership
                # semantics, so the test must link the sparse component explicitly.
                target_link_libraries(${test_name} PRIVATE
                    hala_sparse
                    hala_core
                    ${HALA_MATH_LIB}
                )
            elseif(test_name STREQUAL "test_array" OR
                   test_name STREQUAL "test_runtime" OR
                   test_name STREQUAL "test_mempool" OR
                   test_name STREQUAL "test_mempool_contract")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                if(test_name STREQUAL "test_array" AND TARGET hala_legacy)
                    target_link_libraries(${test_name} PRIVATE
                        hala_legacy
                        hala_core
                        ${HALA_MATH_LIB}
                    )
                elseif(test_name STREQUAL "test_dense_governance")
                    target_link_libraries(${test_name} PRIVATE
                        hala_linalg
                        hala_core
                        ${HALA_MATH_LIB}
                    )
                else()
                    target_link_libraries(${test_name} PRIVATE
                        hala_core
                        ${HALA_MATH_LIB}
                    )
                endif()
            elseif(test_name STREQUAL "test_dense_governance")
                target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
                target_link_libraries(${test_name} PRIVATE
                    hala_linalg
                    hala_core
                    ${HALA_MATH_LIB}
                )
            else()
                # `hala_c` bundles the split component archives, but `hala_core`
                # remains a separate DLL in this layout, so Windows test
                # executables need the core import library as well.
                target_link_libraries(${test_name} PRIVATE hala_c hala_core)
            endif()
            add_test(NAME ${test_name} COMMAND ${test_name})
        endif()
    endforeach()

    if(HALA_BUILD_NUMERIC_BENCHMARKS AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/numeric/benchmark_dense_core.cpp)
        add_executable(benchmark_dense_core tests/numeric/benchmark_dense_core.cpp)
        target_include_directories(benchmark_dense_core PRIVATE
            ${HALA_INCLUDE_DIR}
            ${CMAKE_CURRENT_SOURCE_DIR}/csrc/numeric
        )
        hala_apply_ieee_test_flags(benchmark_dense_core)
        target_link_libraries(benchmark_dense_core PRIVATE hala_c hala_core)
    endif()

    if(HALA_WITH_TRUSTED_BLAS)
        find_package(BLAS QUIET)
        find_path(HALA_TRUSTED_BLAS_INCLUDE_DIR cblas.h)

        if(BLAS_FOUND AND HALA_TRUSTED_BLAS_INCLUDE_DIR AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/numeric/test_trusted_blas_parity.cpp)
            add_executable(test_trusted_blas_parity tests/numeric/test_trusted_blas_parity.cpp)
            target_include_directories(test_trusted_blas_parity PRIVATE
                ${HALA_INCLUDE_DIR}
                ${CMAKE_CURRENT_SOURCE_DIR}/csrc/numeric
                ${HALA_TRUSTED_BLAS_INCLUDE_DIR}
            )
            hala_apply_ieee_test_flags(test_trusted_blas_parity)
            target_link_libraries(test_trusted_blas_parity PRIVATE hala_c hala_core)
            if(TARGET BLAS::BLAS)
                target_link_libraries(test_trusted_blas_parity PRIVATE BLAS::BLAS)
            else()
                target_link_libraries(test_trusted_blas_parity PRIVATE ${BLAS_LIBRARIES})
            endif()
            add_test(NAME test_trusted_blas_parity COMMAND test_trusted_blas_parity)
        else()
            message(STATUS "Trusted BLAS parity requested but BLAS or cblas.h was not found; skipping test_trusted_blas_parity")
        endif()
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/accel/benchmark_scal.cpp)
        add_executable(accel_benchmark_scal tests/accel/benchmark_scal.cpp)
        target_include_directories(accel_benchmark_scal PRIVATE ${HALA_INCLUDE_DIR})
        target_compile_definitions(accel_benchmark_scal PRIVATE
            HALA_NUMERIC_COMPILE_AVX2=$<BOOL:${HALA_ENABLE_AVX2}>
            HALA_NUMERIC_COMPILE_AVX512=$<BOOL:${HALA_ENABLE_AVX512}>
        )
        hala_apply_ieee_test_flags(accel_benchmark_scal)
        target_link_libraries(accel_benchmark_scal PRIVATE hala_c hala_core)
    endif()
endif()

# ══════════════════════════════════════════════════════════════════
#  Python bindings (pybind11)
# ══════════════════════════════════════════════════════════════════
if(HALA_BUILD_PYTHON)
    find_package(Python3 COMPONENTS Interpreter Development.Module QUIET)
    if(NOT Python3_EXECUTABLE AND PYTHON_EXECUTABLE)
        set(Python3_EXECUTABLE "${PYTHON_EXECUTABLE}")
    endif()

    hala_find_pybind11(HALA_PYBIND11_FOUND)
    if(HALA_PYBIND11_FOUND AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/csrc/bindings/hala_bindings.cpp)
        add_subdirectory(csrc/bindings)
    else()
        message(STATUS "pybind11 not found or bindings source missing — skipping Python bindings")
    endif()
endif()

# ══════════════════════════════════════════════════════════════════
#  Zig GPU/Parallel modules
# ══════════════════════════════════════════════════════════════════
if(HALA_BUILD_ZIG)
    include(cmake/HalaZig.cmake)
    if(HALA_HAS_ZIG)
        hala_add_zig_library(hala_zig zigsrc)
        if(HALA_BUILD_TESTS)
            hala_zig_test(zigsrc)
        endif()
    endif()
endif()

# ══════════════════════════════════════════════════════════════════
#  Rust workspace (23 crates + PyO3 extension)
# ══════════════════════════════════════════════════════════════════
if(HALA_BUILD_RUST)
    include(cmake/HalaCargo.cmake)
    if(HALA_HAS_RUST)
        hala_add_cargo_library(hala_rust rsrc)
        if(HALA_BUILD_TESTS)
            hala_cargo_test(rsrc)
        endif()
    endif()
endif()

# ══════════════════════════════════════════════════════════════════
#  Install rules
# ══════════════════════════════════════════════════════════════════
if(HALA_BUILD_PYTHON)
    install(TARGETS hala_core
        ARCHIVE DESTINATION lib
        LIBRARY DESTINATION hala
        RUNTIME DESTINATION hala
    )
    install(TARGETS hala_shell
        ARCHIVE DESTINATION lib
        LIBRARY DESTINATION hala
        RUNTIME DESTINATION hala
    )
    install(TARGETS hala_c
        ARCHIVE DESTINATION lib
        LIBRARY DESTINATION hala
        RUNTIME DESTINATION hala
    )
    hala_get_python_runtime_dlls(HALA_PYTHON_RUNTIME_DLLS)
    if(HALA_PYTHON_RUNTIME_DLLS)
        install(FILES ${HALA_PYTHON_RUNTIME_DLLS} DESTINATION hala)
    endif()
else()
    install(TARGETS hala_core
        ARCHIVE DESTINATION lib
        LIBRARY DESTINATION lib
        RUNTIME DESTINATION bin
    )
    install(TARGETS hala_shell
        ARCHIVE DESTINATION lib
        LIBRARY DESTINATION lib
        RUNTIME DESTINATION bin
    )
    install(TARGETS hala_c
        ARCHIVE DESTINATION lib
        LIBRARY DESTINATION lib
        RUNTIME DESTINATION bin
    )
endif()
if(HALA_BUILD_PYTHON)
    if(HALA_RUST_PYTHON_MODULE_OUTPUT)
        install(FILES "${HALA_RUST_PYTHON_MODULE_OUTPUT}" DESTINATION hala OPTIONAL)
    endif()
    if(HALA_ZIG_PYTHON_SHARED_OUTPUT)
        install(FILES "${HALA_ZIG_PYTHON_SHARED_OUTPUT}" DESTINATION hala/_native OPTIONAL)
    endif()
endif()
install(DIRECTORY csrc/include/ DESTINATION include)
install(FILES csrc/ml/hala_ml.h DESTINATION ml)
install(FILES csrc/legacy/bio/hala_bio_io_index.h DESTINATION legacy/bio)
install(FILES csrc/legacy/circuit/hala_circuit_schematic.h DESTINATION legacy/circuit)
install(FILES csrc/legacy/control/hala_control_classic_freeze.h DESTINATION legacy/control)
install(FILES csrc/legacy/em/hala_em_freeze.h DESTINATION legacy/em)
install(FILES csrc/legacy/fem/hala_fem_variational_freeze.h DESTINATION legacy/fem)
install(FILES csrc/legacy/finance/hala_finance_market_data.h DESTINATION legacy/finance)
install(FILES csrc/legacy/gis/hala_gis_crs.h DESTINATION legacy/gis)
install(FILES csrc/legacy/gpu/hala_gpu_legacy.h DESTINATION legacy/gpu)
install(FILES csrc/legacy/graph/hala_graph_freeze.h DESTINATION legacy/graph)
install(FILES csrc/legacy/physics/hala_physics_finite_volume.h DESTINATION legacy/physics)
install(FILES csrc/legacy/quantum/hala_quantum_state.h DESTINATION legacy/quantum)
install(FILES csrc/legacy/robotics/hala_robotics_kinematics.h DESTINATION legacy/robotics)
install(FILES csrc/legacy/simulate/hala_simulate_blockdiag_freeze.h DESTINATION legacy/simulate)
install(FILES csrc/legacy/text/hala_text_intake.h DESTINATION legacy/text)
install(FILES csrc/legacy/visualization/hala_visualization_2d_contract.h DESTINATION legacy/visualization)
install(FILES csrc/accel/task_scheduler.h DESTINATION accel)

# ══════════════════════════════════════════════════════════════════
#  Build summary
# ══════════════════════════════════════════════════════════════════
message(STATUS "")
message(STATUS "╔══════════════════════════════════════════════╗")
message(STATUS "║  HaLa v${PROJECT_VERSION} Build Configuration             ║")
message(STATUS "╠══════════════════════════════════════════════╣")
message(STATUS "║  C core (hala_core):  ON                      ║")
message(STATUS "║  C++ algorithms:      ON                      ║")
message(STATUS "║  Legacy C modules:    ${HALA_LEGACY_SOURCES}  ║")
message(STATUS "║  Audio DSP:           ${HALA_AUDIO_SOURCES}   ║")
message(STATUS "║  Unified hala_c.dll:  ON                      ║")
message(STATUS "║  Zig GPU:             ${HALA_BUILD_ZIG}       ║")
message(STATUS "║  Rust:                ${HALA_BUILD_RUST}      ║")
message(STATUS "║  Python bindings:     ${HALA_BUILD_PYTHON}    ║")
message(STATUS "║  Tests:               ${HALA_BUILD_TESTS}     ║")
message(STATUS "╚══════════════════════════════════════════════╝")
message(STATUS "")
