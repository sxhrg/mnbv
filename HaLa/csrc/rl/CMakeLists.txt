# CMakeLists.txt for HaLa Reinforcement Learning Module

cmake_minimum_required(VERSION 3.15)

project(HaLa_RL LANGUAGES C CXX)

# Options
option(HALA_RL_BUILD_CUDA "Build with CUDA support" ON)
option(HALA_RL_BUILD_TESTS "Build RL tests" ON)
option(HALA_RL_BUILD_EXAMPLES "Build RL examples" ON)

# C/C++ Standards
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Find dependencies
find_package(Threads REQUIRED)

if(HALA_RL_BUILD_CUDA)
    enable_language(CUDA)
    find_package(CUDA REQUIRED)
    add_definitions(-DHALA_USE_CUDA)
endif()

# Include directories
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../autograd
    ${CMAKE_CURRENT_SOURCE_DIR}/../ml
)

# Source files
set(HALA_RL_SOURCES
    hala_rl_core.c
    hala_rl_tabular.c
    hala_rl_dqn.c
    hala_rl_policy_gradient.c
    hala_rl_model_based.c
    hala_rl_multi_agent.c
    hala_rl_envs.c
    hala_rl_utils.c
)

# CUDA sources (if enabled)
if(HALA_RL_BUILD_CUDA)
    set(HALA_RL_CUDA_SOURCES
        hala_rl_kernels.cu
    )
endif()

# Header files
set(HALA_RL_HEADERS
    hala_rl.h
    hala_rl_core.h
    hala_rl_tabular.h
    hala_rl_dqn.h
    hala_rl_policy_gradient.h
    hala_rl_model_based.h
    hala_rl_multi_agent.h
    hala_rl_envs.h
    hala_rl_utils.h
)

# Create RL library
if(HALA_RL_BUILD_CUDA)
    add_library(hala_rl SHARED ${HALA_RL_SOURCES} ${HALA_RL_CUDA_SOURCES})
    set_target_properties(hala_rl PROPERTIES CUDA_SEPARABLE_COMPILATION ON)
else()
    add_library(hala_rl SHARED ${HALA_RL_SOURCES})
endif()

# Link dependencies
target_link_libraries(hala_rl
    hala_core
    hala_autograd
    hala_ml
    Threads::Threads
    m
)

if(HALA_RL_BUILD_CUDA)
    target_link_libraries(hala_rl ${CUDA_LIBRARIES})
endif()

# Compiler flags
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(hala_rl PRIVATE
        -Wall -Wextra -O3 -march=native
        -ffast-math -funroll-loops
    )
endif()

if(MSVC)
    target_compile_options(hala_rl PRIVATE
        /W4 /O2 /arch:AVX2
    )
endif()

# Install targets
install(TARGETS hala_rl
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
    RUNTIME DESTINATION bin
)

install(FILES ${HALA_RL_HEADERS}
    DESTINATION include/hala/rl
)

# Examples
if(HALA_RL_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# Tests
if(HALA_RL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Documentation
find_package(Doxygen)
if(DOXYGEN_FOUND)
    set(DOXYGEN_IN ${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile.in)
    set(DOXYGEN_OUT ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile)

    configure_file(${DOXYGEN_IN} ${DOXYGEN_OUT} @ONLY)

    add_custom_target(doc_rl
        COMMAND ${DOXYGEN_EXECUTABLE} ${DOXYGEN_OUT}
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMENT "Generating RL API documentation with Doxygen"
        VERBATIM
    )
endif()

# Print configuration
message(STATUS "HaLa RL Configuration:")
message(STATUS "  CUDA Support: ${HALA_RL_BUILD_CUDA}")
message(STATUS "  Build Tests: ${HALA_RL_BUILD_TESTS}")
message(STATUS "  Build Examples: ${HALA_RL_BUILD_EXAMPLES}")
