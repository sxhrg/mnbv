# HalaCargo.cmake - 将 Cargo 构建接入顶层 CMake

set(HALA_RUST_PROFILE "auto" CACHE STRING "Cargo profile override: auto|debug|release")
set_property(CACHE HALA_RUST_PROFILE PROPERTY STRINGS auto debug release)

find_program(
    CARGO_EXECUTABLE cargo
    HINTS
        "$ENV{HOME}/.cargo/bin"
        "$ENV{USERPROFILE}/.cargo/bin"
)

if(NOT CARGO_EXECUTABLE)
    message(WARNING "cargo not found; Rust modules will not be built")
    set(HALA_HAS_RUST FALSE PARENT_SCOPE)
    return()
endif()

set(HALA_HAS_RUST TRUE)
message(STATUS "Found cargo: ${CARGO_EXECUTABLE}")

function(hala_add_cargo_library name source_dir)
    set(CARGO_TARGET_DIR "${CMAKE_BINARY_DIR}/cargo-target")
    set(MANIFEST "${CMAKE_SOURCE_DIR}/Cargo.toml")

    # Windows 上常用多配置生成器，Rust 侧没有等价的 --config 语义，所以允许外部显式指定 profile。
    if(HALA_RUST_PROFILE STREQUAL "release")
        set(CARGO_PROFILE_ARG "--release")
        set(CARGO_OUT_DIR "${CARGO_TARGET_DIR}/release")
    elseif(HALA_RUST_PROFILE STREQUAL "debug")
        set(CARGO_PROFILE_ARG "")
        set(CARGO_OUT_DIR "${CARGO_TARGET_DIR}/debug")
    elseif(
        CMAKE_BUILD_TYPE STREQUAL "Release"
        OR CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo"
        OR CMAKE_BUILD_TYPE STREQUAL "MinSizeRel"
    )
        set(CARGO_PROFILE_ARG "--release")
        set(CARGO_OUT_DIR "${CARGO_TARGET_DIR}/release")
    else()
        if(CMAKE_CONFIGURATION_TYPES)
            message(STATUS "Multi-config generator detected; pass -DHALA_RUST_PROFILE=release to align Cargo with --config Release.")
        endif()
        set(CARGO_PROFILE_ARG "")
        set(CARGO_OUT_DIR "${CARGO_TARGET_DIR}/debug")
    endif()

    if(WIN32)
        set(LIB_NAME "_hala_rust.dll")
    elseif(APPLE)
        set(LIB_NAME "lib_hala_rust.dylib")
    else()
        set(LIB_NAME "lib_hala_rust.so")
    endif()

    set(CARGO_OUTPUT "${CARGO_OUT_DIR}/${LIB_NAME}")

    set(HALA_C_INCLUDE "${CMAKE_SOURCE_DIR}/csrc/include")
    set(HALA_C_LIB_DIR "${CMAKE_BINARY_DIR}")
    if(TARGET hala_core)
        set(HALA_C_LIB_DIR "$<TARGET_FILE_DIR:hala_core>")
    endif()

    if(HALA_PYTHON_ARTIFACT_DIR)
        set(PY_DEST_DIR "${HALA_PYTHON_ARTIFACT_DIR}")
    elseif(HALA_PYTHON_PACKAGE_DIR)
        set(PY_DEST_DIR "${HALA_PYTHON_PACKAGE_DIR}")
    elseif(CMAKE_LIBRARY_OUTPUT_DIRECTORY)
        set(PY_DEST_DIR "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")
    else()
        set(PY_DEST_DIR "${CMAKE_SOURCE_DIR}/src/hala")
    endif()

    file(MAKE_DIRECTORY "${PY_DEST_DIR}")

    set(PY_EXT_SUFFIX "")
    if(PYTHON_EXECUTABLE)
        execute_process(
            COMMAND "${PYTHON_EXECUTABLE}" -c "import sysconfig; print(sysconfig.get_config_var('EXT_SUFFIX') or '')"
            OUTPUT_VARIABLE PY_EXT_SUFFIX
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
    endif()
    if(PY_EXT_SUFFIX STREQUAL "")
        if(WIN32)
            set(PY_EXT_SUFFIX ".pyd")
        else()
            set(PY_EXT_SUFFIX ".so")
        endif()
    endif()

    set(PY_MODULE_OUTPUT "${PY_DEST_DIR}/_hala_rust${PY_EXT_SUFFIX}")

    add_custom_target(${name} ALL
        COMMAND ${CMAKE_COMMAND} -E env
            "HALA_C_INCLUDE_DIR=${HALA_C_INCLUDE}"
            "HALA_C_LIB_DIR=${HALA_C_LIB_DIR}"
            "PYO3_PYTHON=${PYTHON_EXECUTABLE}"
            ${CARGO_EXECUTABLE} build
                ${CARGO_PROFILE_ARG}
                --target-dir "${CARGO_TARGET_DIR}"
                --manifest-path "${MANIFEST}"
                -p hala-py
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        COMMENT "Building Rust workspace: ${name}"
        VERBATIM
    )

    if(TARGET hala_core)
        add_dependencies(${name} hala_core)
    endif()

    add_custom_command(TARGET ${name} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CARGO_OUTPUT}"
            "${PY_MODULE_OUTPUT}"
        COMMENT "Copying _hala_rust extension to Python package: ${PY_MODULE_OUTPUT}"
        VERBATIM
    )

    set(HALA_RUST_BINARY_OUTPUT "${CARGO_OUTPUT}" PARENT_SCOPE)
    set(HALA_RUST_PYTHON_MODULE_OUTPUT "${PY_MODULE_OUTPUT}" PARENT_SCOPE)
endfunction()

function(hala_cargo_test source_dir)
    set(CARGO_TARGET_DIR "${CMAKE_BINARY_DIR}/cargo-target")
    set(MANIFEST "${CMAKE_SOURCE_DIR}/Cargo.toml")

    add_custom_target(cargo_test
        COMMAND ${CARGO_EXECUTABLE} test
            --target-dir "${CARGO_TARGET_DIR}"
            --manifest-path "${MANIFEST}"
            --workspace
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        COMMENT "Running Rust tests"
        VERBATIM
    )
endfunction()
