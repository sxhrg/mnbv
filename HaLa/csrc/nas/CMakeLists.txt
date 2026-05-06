# CMakeLists.txt for HaLa NAS Module

cmake_minimum_required(VERSION 3.10)

project(HaLaNAS LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Source files
set(NAS_SOURCES
    nas_core.cpp
    nas_darts.cpp
    nas_proxyless.cpp
    nas_ofa.cpp
)

# Header files
set(NAS_HEADERS
    nas_core.h
    nas_algorithms.h
)

# Create NAS library
add_library(hala_nas STATIC ${NAS_SOURCES})

# Include directories
target_include_directories(hala_nas PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

# Link dependencies
target_link_libraries(hala_nas
    PUBLIC
        m  # Math library
)

# Compiler flags
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(hala_nas PRIVATE
        -Wall
        -Wextra
        -O3
        -march=native
        -ffast-math
    )
endif()

# CUDA support (optional)
find_package(CUDA QUIET)
if(CUDA_FOUND)
    enable_language(CUDA)
    target_compile_definitions(hala_nas PUBLIC HALA_USE_CUDA)
    target_link_libraries(hala_nas PUBLIC ${CUDA_LIBRARIES})
endif()

# OpenMP support (optional)
find_package(OpenMP QUIET)
if(OpenMP_CXX_FOUND)
    target_link_libraries(hala_nas PUBLIC OpenMP::OpenMP_CXX)
endif()

# Examples
add_executable(nas_example examples/nas_example.cpp)
target_link_libraries(nas_example hala_nas)

# Tests
enable_testing()
add_executable(test_nas tests/test_nas.cpp)
target_link_libraries(test_nas hala_nas)
add_test(NAME NASTests COMMAND test_nas)

# Installation
install(TARGETS hala_nas
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES ${NAS_HEADERS}
    DESTINATION include/hala/nas
)

# Print configuration
message(STATUS "HaLa NAS Configuration:")
message(STATUS "  C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "  Build Type: ${CMAKE_BUILD_TYPE}")
message(STATUS "  CUDA Support: ${CUDA_FOUND}")
message(STATUS "  OpenMP Support: ${OpenMP_CXX_FOUND}")
