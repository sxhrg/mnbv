# HalaZig.cmake - 将 Zig 构建接入顶层 CMake

set(HALA_ZIG_OPTIMIZE "auto" CACHE STRING "Zig optimize override: auto|Debug|ReleaseFast|ReleaseSafe|ReleaseSmall")
set_property(CACHE HALA_ZIG_OPTIMIZE PROPERTY STRINGS auto Debug ReleaseFast ReleaseSafe ReleaseSmall)

find_program(ZIG_EXECUTABLE zig)

if(NOT ZIG_EXECUTABLE)
    message(WARNING "zig not found; Zig modules will not be built")
    set(HALA_HAS_ZIG FALSE PARENT_SCOPE)
    return()
endif()

set(HALA_HAS_ZIG TRUE)
message(STATUS "Found zig: ${ZIG_EXECUTABLE}")

function(hala_resolve_zig_optimize out_var)
    if(NOT HALA_ZIG_OPTIMIZE STREQUAL "auto")
        set(${out_var} "${HALA_ZIG_OPTIMIZE}" PARENT_SCOPE)
        return()
    endif()

    if(CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
        set(${out_var} "ReleaseFast" PARENT_SCOPE)
    elseif(CMAKE_BUILD_TYPE STREQUAL "MinSizeRel")
        set(${out_var} "ReleaseSmall" PARENT_SCOPE)
    else()
        if(CMAKE_CONFIGURATION_TYPES)
            message(STATUS "Multi-config generator detected; pass -DHALA_ZIG_OPTIMIZE=ReleaseFast to align Zig with --config Release.")
        endif()
        set(${out_var} "Debug" PARENT_SCOPE)
    endif()
endfunction()

function(hala_add_zig_library name source_dir)
    hala_resolve_zig_optimize(ZIG_BUILD_MODE)

    set(ZIG_OUT "${CMAKE_BINARY_DIR}/zig-out")
    set(ZIG_CACHE "${CMAKE_BINARY_DIR}/zig-cache")
    set(HALA_C_INCLUDE "${CMAKE_SOURCE_DIR}/csrc/include")

    if(WIN32)
        set(ZIG_LIB_PREFIX "")
        set(ZIG_LIB_SUFFIX ".lib")
    else()
        set(ZIG_LIB_PREFIX "lib")
        set(ZIG_LIB_SUFFIX ".a")
    endif()

    add_custom_target(${name} ALL
        COMMAND ${ZIG_EXECUTABLE} build
            -Doptimize=${ZIG_BUILD_MODE}
            --prefix "${ZIG_OUT}"
            --cache-dir "${ZIG_CACHE}"
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/${source_dir}"
        COMMENT "Building Zig library: ${name}"
        VERBATIM
    )

    if(HALA_PYTHON_ARTIFACT_DIR)
        set(PY_DEST_DIR "${HALA_PYTHON_ARTIFACT_DIR}")
    elseif(HALA_PYTHON_PACKAGE_DIR)
        set(PY_DEST_DIR "${HALA_PYTHON_PACKAGE_DIR}")
    elseif(CMAKE_LIBRARY_OUTPUT_DIRECTORY)
        set(PY_DEST_DIR "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")
    else()
        set(PY_DEST_DIR "${CMAKE_SOURCE_DIR}/src/hala")
    endif()
    set(PY_NATIVE_DIR "${PY_DEST_DIR}/_native")
    file(MAKE_DIRECTORY "${PY_NATIVE_DIR}")

    if(WIN32)
        set(ZIG_SHARED_SRC "${ZIG_OUT}/bin/hala_zig.dll")
        set(ZIG_SHARED_DST "${PY_NATIVE_DIR}/hala_zig.dll")
    elseif(APPLE)
        set(ZIG_SHARED_SRC "${ZIG_OUT}/lib/libhala_zig.dylib")
        set(ZIG_SHARED_DST "${PY_NATIVE_DIR}/libhala_zig.dylib")
    else()
        set(ZIG_SHARED_SRC "${ZIG_OUT}/lib/libhala_zig.so")
        set(ZIG_SHARED_DST "${PY_NATIVE_DIR}/libhala_zig.so")
    endif()

    add_custom_command(TARGET ${name} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ZIG_SHARED_SRC}"
            "${ZIG_SHARED_DST}"
        COMMENT "Copying hala_zig shared library to Python package"
        VERBATIM
    )

    set(HALA_ZIG_SHARED_SOURCE "${ZIG_SHARED_SRC}" PARENT_SCOPE)
    set(HALA_ZIG_PYTHON_SHARED_OUTPUT "${ZIG_SHARED_DST}" PARENT_SCOPE)

    set(ZIG_LIBS hala_gpu hala_parallel hala_audio_io)
    foreach(lib ${ZIG_LIBS})
        set(LIB_PATH "${ZIG_OUT}/lib/${ZIG_LIB_PREFIX}${lib}${ZIG_LIB_SUFFIX}")

        if(NOT TARGET ${lib}_zig)
            add_library(${lib}_zig STATIC IMPORTED)
            set_target_properties(${lib}_zig PROPERTIES
                IMPORTED_LOCATION "${LIB_PATH}"
                INTERFACE_INCLUDE_DIRECTORIES "${HALA_C_INCLUDE}"
            )
            add_dependencies(${lib}_zig ${name})
        endif()
    endforeach()
endfunction()

function(hala_zig_test source_dir)
    add_custom_target(zig_test
        COMMAND ${ZIG_EXECUTABLE} build test
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/${source_dir}"
        COMMENT "Running Zig tests"
        VERBATIM
    )
endfunction()
