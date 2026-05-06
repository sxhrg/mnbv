cmake_minimum_required(VERSION 3.22)
project(HolaTextStandaloneVerify LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(WIN32)
    add_definitions(-DHOLA_PLATFORM_WINDOWS -DNOMINMAX -D_USE_MATH_DEFINES)
elseif(APPLE)
    add_definitions(-DHOLA_PLATFORM_MACOS)
elseif(UNIX)
    add_definitions(-DHOLA_PLATFORM_LINUX)
endif()

get_filename_component(REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

file(GLOB HOLA_ALGO_CPP "${REPO_ROOT}/src/hola/algo/*.cpp")
file(GLOB HOLA_CORE_CPP "${REPO_ROOT}/src/hola/core/*.cpp")
file(GLOB HOLA_GEO_CPP "${REPO_ROOT}/src/hola/geo/*.cpp")
file(GLOB HOLA_IMG_CPP "${REPO_ROOT}/src/hola/img/*.cpp")

list(FILTER HOLA_CORE_CPP EXCLUDE REGEX "/sparse_matrix\\.cpp$")

set(HOLA_TEXT_CPP
    "${REPO_ROOT}/src/hola/text/font.cpp"
    "${REPO_ROOT}/src/hola/text/layout.cpp"
    "${REPO_ROOT}/src/hola/text/shaper.cpp"
    "${REPO_ROOT}/src/hola/text/rasterizer.cpp"
    "${REPO_ROOT}/src/hola/text/rich_text.cpp"
    "${REPO_ROOT}/src/hola/text/text_flow.cpp"
    "${REPO_ROOT}/src/hola/text/subtitle.cpp"
    "${REPO_ROOT}/src/hola/text/text_animation.cpp"
    "${REPO_ROOT}/src/hola/text/path_text.cpp"
)

add_library(hola_algo STATIC ${HOLA_ALGO_CPP})
target_include_directories(hola_algo PUBLIC "${REPO_ROOT}/src")
target_compile_features(hola_algo PUBLIC cxx_std_20)

add_library(hola_core STATIC ${HOLA_CORE_CPP})
target_include_directories(hola_core PUBLIC "${REPO_ROOT}/src")
target_link_libraries(hola_core PUBLIC hola_algo)
target_compile_features(hola_core PUBLIC cxx_std_20)

add_library(hola_geo STATIC ${HOLA_GEO_CPP})
target_include_directories(hola_geo PUBLIC "${REPO_ROOT}/src")
target_link_libraries(hola_geo PUBLIC hola_core hola_algo)
target_compile_features(hola_geo PUBLIC cxx_std_20)

add_library(hola_img STATIC ${HOLA_IMG_CPP})
target_include_directories(hola_img PUBLIC "${REPO_ROOT}/src")
target_link_libraries(hola_img PUBLIC hola_core hola_algo hola_geo)
target_compile_features(hola_img PUBLIC cxx_std_20)

add_library(hola_text STATIC ${HOLA_TEXT_CPP})
target_include_directories(hola_text PUBLIC "${REPO_ROOT}/src")
target_link_libraries(hola_text PUBLIC hola_core hola_algo hola_geo hola_img)
target_compile_features(hola_text PUBLIC cxx_std_20)

add_executable(hola_text_layout_render_smoke
    "${REPO_ROOT}/src/hola/text/text_layout_render_smoke.cpp"
)
target_include_directories(hola_text_layout_render_smoke PRIVATE "${REPO_ROOT}/src")
target_link_libraries(hola_text_layout_render_smoke PRIVATE hola_text)

add_executable(hola_text_flow_smoke
    "${REPO_ROOT}/src/hola/text/text_flow_smoke.cpp"
)
target_include_directories(hola_text_flow_smoke PRIVATE "${REPO_ROOT}/src")
target_link_libraries(hola_text_flow_smoke PRIVATE hola_text)
