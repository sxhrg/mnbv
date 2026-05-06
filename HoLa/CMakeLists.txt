cmake_minimum_required(VERSION 3.22)
project(Hola VERSION 0.1.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(MSVC)
    add_compile_options(
        "$<$<COMPILE_LANGUAGE:C>:/utf-8>"
        "$<$<COMPILE_LANGUAGE:CXX>:/utf-8>"
        "$<$<COMPILE_LANGUAGE:CXX>:/EHsc>"
    )
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

option(HOLA_BUILD_TESTS "Build unit tests" ON)
option(HOLA_FOCUSED_SMOKE_BUILD "Configure only the dependency closure needed for focused smoke targets" OFF)
option(HOLA_TARGETED_VERIFY_BUILD "Configure only the modules needed for targeted smoke verification" OFF)
option(HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD
    "Configure only the dependency closure needed for Direction 09 ObjectModel verification"
    OFF)
option(HOLA_WITH_VULKAN "Enable Vulkan GPU backend" ON)
option(HOLA_WITH_D3D12 "Enable D3D12 GPU backend (Windows)" OFF)
option(HOLA_WITH_METAL "Enable Metal GPU backend (macOS)" OFF)
option(HOLA_WITH_FFMPEG "Enable FFmpeg media I/O" ON)
option(HOLA_WITH_OCIO "Enable OpenColorIO color management" ON)
option(HOLA_WITH_OFX "Enable OpenFX plugin hosting" ON)

set(HOLA_REDUCED_VERIFY_BUILD OFF)
if(HOLA_FOCUSED_SMOKE_BUILD OR
   HOLA_TARGETED_VERIFY_BUILD OR
   HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD)
    set(HOLA_REDUCED_VERIFY_BUILD ON)
endif()

if(HOLA_FOCUSED_SMOKE_BUILD)
    set(HOLA_BUILD_TESTS OFF CACHE BOOL "Build unit tests" FORCE)
    set(HOLA_WITH_FFMPEG OFF CACHE BOOL "Enable FFmpeg media I/O" FORCE)
endif()

if(HOLA_TARGETED_VERIFY_BUILD)
    set(HOLA_WITH_FFMPEG OFF CACHE BOOL "Enable FFmpeg media I/O" FORCE)
endif()

if(HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD)
    set(HOLA_BUILD_TESTS ON CACHE BOOL "Build unit tests" FORCE)
    set(HOLA_WITH_FFMPEG OFF CACHE BOOL "Enable FFmpeg media I/O" FORCE)
endif()

if(WIN32)
    set(HOLA_PLATFORM "Windows")
    add_definitions(-DHOLA_PLATFORM_WINDOWS -DNOMINMAX -D_USE_MATH_DEFINES)
elseif(APPLE)
    set(HOLA_PLATFORM "macOS")
    add_definitions(-DHOLA_PLATFORM_MACOS)
elseif(UNIX)
    set(HOLA_PLATFORM "Linux")
    add_definitions(-DHOLA_PLATFORM_LINUX)
endif()

message(STATUS "Hola ${PROJECT_VERSION} | Platform: ${HOLA_PLATFORM}")

if(HOLA_BUILD_TESTS)
    enable_testing()
endif()

function(hola_add_resilient_module relative_dir fallback_script)
    if(EXISTS "${CMAKE_SOURCE_DIR}/${relative_dir}/CMakeLists.txt")
        add_subdirectory(${relative_dir})
    elseif(EXISTS "${CMAKE_SOURCE_DIR}/${fallback_script}")
        include("${CMAKE_SOURCE_DIR}/${fallback_script}")
    else()
        message(FATAL_ERROR
            "Missing ${relative_dir}/CMakeLists.txt and fallback ${fallback_script}")
    endif()
endfunction()

function(hola_add_optional_module_or_stub relative_dir target_name)
    if(EXISTS "${CMAKE_SOURCE_DIR}/${relative_dir}/CMakeLists.txt")
        add_subdirectory(${relative_dir})
    elseif(NOT TARGET ${target_name})
        add_library(${target_name} INTERFACE)
        target_include_directories(${target_name} INTERFACE ${CMAKE_SOURCE_DIR}/src)
    endif()
endfunction()

if(NOT HOLA_REDUCED_VERIFY_BUILD)
include(FetchContent)

set(HOLA_GLFW_SOURCE_DIR "" CACHE PATH "Path to a local GLFW source checkout")
set(HOLA_IMGUI_SOURCE_DIR "" CACHE PATH "Path to a local ImGui source checkout")

function(hola_find_cached_dep dep marker out_var)
    set(candidate "${CMAKE_SOURCE_DIR}/build/_deps/${dep}-src")
    if(EXISTS "${candidate}/${marker}")
        set(${out_var} "${candidate}" PARENT_SCOPE)
        return()
    endif()

    file(GLOB build_dirs LIST_DIRECTORIES true
        "${CMAKE_SOURCE_DIR}/build*"
        "${CMAKE_SOURCE_DIR}/build_*")

    foreach(dir IN LISTS build_dirs)
        if(IS_DIRECTORY "${dir}/_deps/${dep}-src" AND EXISTS "${dir}/_deps/${dep}-src/${marker}")
            set(${out_var} "${dir}/_deps/${dep}-src" PARENT_SCOPE)
            return()
        endif()
    endforeach()

    set(${out_var} "" PARENT_SCOPE)
endfunction()

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(hola_glfw_source_dir "${HOLA_GLFW_SOURCE_DIR}")
if(NOT hola_glfw_source_dir)
    hola_find_cached_dep("glfw" "CMakeLists.txt" hola_glfw_source_dir)
endif()

if(hola_glfw_source_dir)
    message(STATUS "Using local GLFW source: ${hola_glfw_source_dir}")
    add_subdirectory("${hola_glfw_source_dir}" "${CMAKE_BINARY_DIR}/_deps/glfw-build")
else()
    FetchContent_Declare(
        glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG 3.4
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(glfw)
endif()

set(hola_imgui_source_dir "${HOLA_IMGUI_SOURCE_DIR}")
if(NOT hola_imgui_source_dir)
    hola_find_cached_dep("imgui" "imgui.cpp" hola_imgui_source_dir)
endif()

if(hola_imgui_source_dir)
    set(imgui_SOURCE_DIR "${hola_imgui_source_dir}")
    message(STATUS "Using local ImGui source: ${imgui_SOURCE_DIR}")
else()
    FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG v1.91.8-docking
        GIT_SHALLOW TRUE
    )
    FetchContent_GetProperties(imgui)
    if(NOT imgui_POPULATED)
        FetchContent_Populate(imgui)
    endif()
endif()

add_library(imgui_lib STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_demo.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    )
    target_include_directories(imgui_lib PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
    )
    target_link_libraries(imgui_lib PUBLIC glfw)

    if(WIN32)
        target_link_libraries(imgui_lib PUBLIC opengl32)
    elseif(APPLE)
        find_library(OPENGL_LIB OpenGL)
        target_link_libraries(imgui_lib PUBLIC ${OPENGL_LIB})
    else()
        find_package(OpenGL REQUIRED)
        target_link_libraries(imgui_lib PUBLIC OpenGL::GL)
    endif()
endif()

add_subdirectory(src/hola/core)
add_subdirectory(src/hola/algo)
target_link_libraries(hola_core PUBLIC hola_algo)
if(HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD)
    add_subdirectory(src/hola/expr)
    add_subdirectory(src/hola/node)
    if(NOT TARGET hola_effects)
        add_library(hola_effects INTERFACE)
        target_include_directories(hola_effects INTERFACE ${CMAKE_SOURCE_DIR}/src)
    endif()
    add_subdirectory(src/hola/animation)
else()
    add_subdirectory(src/hola/simd)
    add_subdirectory(src/hola/geo)
    add_subdirectory(src/hola/img)
endif()

if(HOLA_TARGETED_VERIFY_BUILD)
    hola_add_resilient_module(src/hola/media_fmt cmake/module_fallbacks/hola_media_fmt.cmake)
    hola_add_resilient_module(src/hola/media cmake/module_fallbacks/hola_media.cmake)
    add_subdirectory(src/hola/dsp)
    add_subdirectory(src/hola/audio)
elseif(HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD)
    # Direction 09 focused verify intentionally limits the dependency closure to
    # algo/core/expr/node/animation object-model code plus the minimal app
    # workspace-restore closure needed for direction09 verification.
    add_subdirectory(src/hola/notebook)
    add_subdirectory(src/hola/ide)
    add_subdirectory(src/hola/app)
else()
    add_subdirectory(src/hola/expr)
    add_subdirectory(src/hola/node)
    hola_add_resilient_module(src/hola/media_fmt cmake/module_fallbacks/hola_media_fmt.cmake)
    hola_add_resilient_module(src/hola/media cmake/module_fallbacks/hola_media.cmake)
    add_subdirectory(src/hola/automation)
    add_subdirectory(src/hola/dsp)
    hola_add_resilient_module(src/hola/timeline cmake/module_fallbacks/hola_timeline.cmake)
    hola_add_resilient_module(src/hola/editing cmake/module_fallbacks/hola_editing.cmake)
endif()

if(NOT HOLA_REDUCED_VERIFY_BUILD)
    add_subdirectory(src/hola/text)
    add_subdirectory(src/hola/cv)
    add_subdirectory(src/hola/video)
    add_subdirectory(src/hola/gpu)
    add_subdirectory(src/hola/render)
    add_subdirectory(src/hola/rhi)
    add_subdirectory(src/hola/color)
    hola_add_optional_module_or_stub(src/hola/colorscience hola_colorscience)
    add_subdirectory(src/hola/ofx)
    add_subdirectory(src/hola/effects)
    add_subdirectory(src/hola/audio)
    hola_add_optional_module_or_stub(src/hola/animation hola_animation)
    hola_add_optional_module_or_stub(src/hola/compositing hola_compositing)
    hola_add_optional_module_or_stub(src/hola/ai hola_ai)
    add_subdirectory(src/hola/scene3d)
    add_subdirectory(src/hola/workflow)
    add_subdirectory(src/hola/security)
    add_subdirectory(src/hola/diag)
    add_subdirectory(src/hola/ml)
    add_subdirectory(src/hola/notebook)
    add_subdirectory(src/hola/ide)
    add_subdirectory(src/hola/ui)
    add_subdirectory(src/hola/app)
endif()

if(HOLA_BUILD_TESTS AND NOT HOLA_REDUCED_VERIFY_BUILD)
    add_subdirectory(tests)
endif()

message(STATUS "")
message(STATUS "=== Hola Configuration ===")
message(STATUS "  Vulkan:    ${HOLA_WITH_VULKAN}")
message(STATUS "  D3D12:     ${HOLA_WITH_D3D12}")
message(STATUS "  Metal:     ${HOLA_WITH_METAL}")
message(STATUS "  FFmpeg:    ${HOLA_WITH_FFMPEG}")
message(STATUS "  OCIO:      ${HOLA_WITH_OCIO}")
message(STATUS "  OpenFX:    ${HOLA_WITH_OFX}")
message(STATUS "  Tests:     ${HOLA_BUILD_TESTS}")
message(STATUS "  Focused:   ${HOLA_FOCUSED_SMOKE_BUILD}")
message(STATUS "  Targeted:  ${HOLA_TARGETED_VERIFY_BUILD}")
message(STATUS "  Dir09 OM:  ${HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD}")
message(STATUS "==============================")
