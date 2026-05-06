# CMakeLists.txt for HaLa PDE/FEM Module

cmake_minimum_required(VERSION 3.15)
project(HaLa_PDE_FEM VERSION 0.1.0 LANGUAGES C)

# C Standard
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Compiler flags
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra")
set(CMAKE_C_FLAGS_DEBUG "-g -O0")
set(CMAKE_C_FLAGS_RELEASE "-O3 -march=native")

# Include directories
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/..)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../include)

# PDE Library
set(PDE_SOURCES
    ../pde/hala_pde.c
)

add_library(hala_pde STATIC ${PDE_SOURCES})
target_include_directories(hala_pde PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

# FEM Library
set(FEM_SOURCES
    hala_fem_mesh.c
    hala_fem_space.c
    hala_fem_assembly.c
    hala_fem_postprocess.c
)

add_library(hala_fem STATIC ${FEM_SOURCES})
target_include_directories(hala_fem PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)
target_link_libraries(hala_fem PUBLIC hala_pde m)

# Examples
option(BUILD_EXAMPLES "Build example programs" ON)

if(BUILD_EXAMPLES)
    # Example 1: 1D Poisson
    add_executable(example_poisson_1d
        examples/example_poisson_1d.c
    )
    target_link_libraries(example_poisson_1d
        hala_fem
        hala_pde
        m
    )

    # Example 2: 2D Heat Equation
    add_executable(example_heat_2d
        examples/example_heat_2d.c
    )
    target_link_libraries(example_heat_2d
        hala_fem
        hala_pde
        m
    )

    # Example 3: 3D Elasticity
    add_executable(example_elasticity_3d
        examples/example_elasticity_3d.c
    )
    target_link_libraries(example_elasticity_3d
        hala_fem
        hala_pde
        m
    )
endif()

# Testing
option(BUILD_TESTS "Build test programs" OFF)

if(BUILD_TESTS)
    enable_testing()

    add_executable(test_pde_basic tests/test_pde_basic.c)
    target_link_libraries(test_pde_basic hala_pde m)
    add_test(NAME test_pde_basic COMMAND test_pde_basic)

    add_executable(test_fem_mesh tests/test_fem_mesh.c)
    target_link_libraries(test_fem_mesh hala_fem m)
    add_test(NAME test_fem_mesh COMMAND test_fem_mesh)

    add_executable(test_fem_shape tests/test_fem_shape.c)
    target_link_libraries(test_fem_shape hala_fem m)
    add_test(NAME test_fem_shape COMMAND test_fem_shape)
endif()

# Installation
install(TARGETS hala_pde hala_fem
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES
    ../pde/hala_pde.h
    hala_fem.h
    DESTINATION include/hala
)

# Documentation
option(BUILD_DOCS "Build documentation" OFF)

if(BUILD_DOCS)
    find_package(Doxygen)
    if(DOXYGEN_FOUND)
        set(DOXYGEN_IN ${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile.in)
        set(DOXYGEN_OUT ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile)

        configure_file(${DOXYGEN_IN} ${DOXYGEN_OUT} @ONLY)

        add_custom_target(doc_doxygen ALL
            COMMAND ${DOXYGEN_EXECUTABLE} ${DOXYGEN_OUT}
            WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
            COMMENT "Generating API documentation with Doxygen"
            VERBATIM
        )
    endif()
endif()

# Print configuration
message(STATUS "")
message(STATUS "HaLa PDE/FEM Configuration:")
message(STATUS "  Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "  C Compiler: ${CMAKE_C_COMPILER}")
message(STATUS "  C Flags: ${CMAKE_C_FLAGS}")
message(STATUS "  Build examples: ${BUILD_EXAMPLES}")
message(STATUS "  Build tests: ${BUILD_TESTS}")
message(STATUS "  Build docs: ${BUILD_DOCS}")
message(STATUS "")
