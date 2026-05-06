# Ensemble Learning Module for HaLa

cmake_minimum_required(VERSION 3.10)

project(HaLa_Ensemble LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Source files
set(ENSEMBLE_SOURCES
    ensemble_core.c
    dl_ensemble.c
)

set(ENSEMBLE_HEADERS
    ensemble_core.h
    dl_ensemble.h
)

# Create ensemble library
add_library(hala_ensemble STATIC ${ENSEMBLE_SOURCES})

# Include directories
target_include_directories(hala_ensemble PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../ml
    ${CMAKE_CURRENT_SOURCE_DIR}/../core
)

# Link with ML module
target_link_libraries(hala_ensemble PUBLIC
    hala_ml
    m
)

# Compiler flags
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(hala_ensemble PRIVATE
        -Wall
        -Wextra
        -O3
        -march=native
        -ffast-math
    )
endif()

# Install targets
install(TARGETS hala_ensemble
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES ${ENSEMBLE_HEADERS}
    DESTINATION include/hala/ensemble
)

# Examples (optional)
option(BUILD_ENSEMBLE_EXAMPLES "Build ensemble examples" OFF)

if(BUILD_ENSEMBLE_EXAMPLES)
    add_subdirectory(examples)
endif()

# Tests (optional)
option(BUILD_ENSEMBLE_TESTS "Build ensemble tests" OFF)

if(BUILD_ENSEMBLE_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
