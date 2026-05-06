# ══════════════════════════════════════════════════════════════════
#  HaLa C/C++ 子目录构建配置
#
#  注意：此文件已整合到根级 CMakeLists.txt 中。
#  推荐使用根级构建：
#    mkdir build && cd build && cmake .. && cmake --build .
#
#  如需独立构建 csrc（仅用于开发调试），可使用此文件：
#    mkdir build && cd build && cmake .. && cmake --build .
#
# ══════════════════════════════════════════════════════════════════

cmake_minimum_required(VERSION 3.16)
project(hala_csrc C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(MSVC)
    add_compile_options(
        /W3
        "$<$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>,$<CONFIG:MinSizeRel>>:/O2>"
    )
else()
    add_compile_options(-Wall -Wextra -O2 -ffast-math)
endif()

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

# ── 收集所有源文件 ─────────────────────────────────────────────
file(GLOB CORE_SOURCES    core/*.c)
file(GLOB LINALG_SOURCES  linalg/*.cpp)
file(GLOB FFT_SOURCES     fft/*.cpp)
file(GLOB ODE_SOURCES     ode/*.cpp ode/*.c)
file(GLOB OPTIM_SOURCES   optim/*.cpp)
file(GLOB SIGNAL_SOURCES  signal/*.cpp)
file(GLOB IMAGE_SOURCES   image/*.cpp image/*.c)
file(GLOB SPARSE_SOURCES  sparse/*.cpp)
file(GLOB SPECIAL_SOURCES special/*.cpp)
file(GLOB STATS_SOURCES   stats/*.cpp)
file(GLOB ML_SOURCES      ml/*.c)
file(GLOB LEGACY_SOURCES  legacy/hala_*.c)
file(GLOB AUDIO_SOURCES   audio/*.c)
file(GLOB SYMBOLIC_SOURCES symbolic/*.c)
file(GLOB ROBOTICS_SOURCES robotics/*.cpp)
file(GLOB CONTROL_SOURCES control/*.cpp)
set(NUMERIC_SUPPORT_SOURCES
    numeric/hala_ode_foundation.c
)

# ── 统一静态库 hala_c ───────────────────────────────────────────
add_library(hala_c STATIC
    ${CORE_SOURCES}
    ${LINALG_SOURCES}
    ${FFT_SOURCES}
    ${ODE_SOURCES}
    ${NUMERIC_SUPPORT_SOURCES}
    ${OPTIM_SOURCES}
    ${SIGNAL_SOURCES}
    ${IMAGE_SOURCES}
    ${SPARSE_SOURCES}
    ${SPECIAL_SOURCES}
    ${STATS_SOURCES}
    ${ML_SOURCES}
    ${LEGACY_SOURCES}
    ${AUDIO_SOURCES}
    ${SYMBOLIC_SOURCES}
    ${ROBOTICS_SOURCES}
    ${CONTROL_SOURCES}
)

if(NOT MSVC)
    target_link_libraries(hala_c PRIVATE m)
    find_package(Threads QUIET)
    if(Threads_FOUND)
        target_link_libraries(hala_c PRIVATE Threads::Threads)
    endif()
endif()

# ── 共享库（供 Python ctypes 使用）───────────────────────────────
add_library(hala_c_shared SHARED
    ${CORE_SOURCES}
    ${LINALG_SOURCES}
    ${FFT_SOURCES}
    ${ODE_SOURCES}
    ${NUMERIC_SUPPORT_SOURCES}
    ${OPTIM_SOURCES}
    ${SIGNAL_SOURCES}
    ${IMAGE_SOURCES}
    ${SPARSE_SOURCES}
    ${SPECIAL_SOURCES}
    ${STATS_SOURCES}
    ${ML_SOURCES}
    ${LEGACY_SOURCES}
    ${AUDIO_SOURCES}
    ${SYMBOLIC_SOURCES}
    ${ROBOTICS_SOURCES}
    ${CONTROL_SOURCES}
)
set_target_properties(hala_c_shared PROPERTIES OUTPUT_NAME "hala_c")
if(NOT MSVC)
    target_link_libraries(hala_c_shared PRIVATE m)
    find_package(Threads QUIET)
    if(Threads_FOUND)
        target_link_libraries(hala_c_shared PRIVATE Threads::Threads)
    endif()
endif()

# ── Tests ────────────────────────────────────────────────────────
enable_testing()

set(HALA_STANDALONE_TEST_SOURCES
    tests/test_abi.c
    tests/test_array.c
    tests/test_dense_governance.c
    tests/test_hala_header_surface.c
    tests/test_image_feature_topic03.c
    tests/test_mempool.c
    tests/test_mempool_contract.c
    tests/test_plugin_loader.c
    tests/test_runtime.c
    tests/test_signal_topic03.cpp
    tests/test_task_scheduler.c
    tests/test_image_api.c
    tests/test_fft.cpp
    tests/test_linalg.cpp
    tests/test_sparse_linalg_governance.c
    tests/test_special.cpp
    tests/test_symbolic_expr.c
    tests/test_symbolic_foundation.c
    ml/hala_ml_direction09_smoke.c
    ml/hala_ml_direction09_acceptance_evaluation_smoke.c
    numeric/hala_numeric_ode_foundation_test.c
    numeric/hala_numeric_ode_runtime_test.c
)

foreach(test_src ${HALA_STANDALONE_TEST_SOURCES})
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${test_src})
        get_filename_component(test_name ${test_src} NAME_WE)
        add_executable(${test_name} ${test_src})
        target_compile_definitions(${test_name} PRIVATE HALA_BUILDING)
        target_link_libraries(${test_name} PRIVATE hala_c)
        add_test(NAME ${test_name} COMMAND ${test_name})
    endif()
endforeach()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_plugin_fixture.c)
    add_library(test_plugin_fixture SHARED tests/test_plugin_fixture.c)
    target_compile_definitions(test_plugin_fixture PRIVATE HALA_BUILDING)
    set_target_properties(test_plugin_fixture PROPERTIES OUTPUT_NAME "test_plugin_fixture")
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_plugin_bad_abi_fixture.c)
    add_library(test_plugin_bad_abi_fixture SHARED tests/test_plugin_bad_abi_fixture.c)
    target_compile_definitions(test_plugin_bad_abi_fixture PRIVATE HALA_BUILDING)
    set_target_properties(test_plugin_bad_abi_fixture PROPERTIES OUTPUT_NAME "test_plugin_bad_abi_fixture")
endif()

if(TARGET test_plugin_loader AND TARGET test_plugin_fixture AND TARGET test_plugin_bad_abi_fixture)
    target_compile_definitions(test_plugin_loader PRIVATE
        HALA_TEST_PLUGIN_FIXTURE_PATH="$<TARGET_FILE:test_plugin_fixture>"
        HALA_TEST_PLUGIN_BAD_ABI_FIXTURE_PATH="$<TARGET_FILE:test_plugin_bad_abi_fixture>")
    add_dependencies(test_plugin_loader test_plugin_fixture test_plugin_bad_abi_fixture)
endif()

# ── Profiler 子目录 ──────────────────────────────────────────────
add_subdirectory(profiler)

# ── Install ──────────────────────────────────────────────────────
install(TARGETS hala_c hala_c_shared
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)
install(DIRECTORY include/ DESTINATION include)
