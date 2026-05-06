# CMakeLists.txt for Advanced Recommendation System Modules

cmake_minimum_required(VERSION 3.15)

project(HaLa_RecsysAdvanced LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Compiler optimizations
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3 -march=native -ffast-math")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")
elseif(MSVC)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /O2 /arch:AVX2 /fp:fast")
endif()

# Source files
set(DEEP_MODELS_SOURCES
    deep_models.cpp
)

set(SEQUENTIAL_MODELS_SOURCES
    sequential_models.cpp
)

set(GRAPH_MODELS_SOURCES
    graph_models.cpp
)

set(MULTITASK_MODELS_SOURCES
    multitask_models.cpp
)

set(COLDSTART_MODELS_SOURCES
    coldstart_models.cpp
)

# Header files
set(HEADERS
    deep_models.h
    sequential_models.h
    graph_models.h
    multitask_models.h
    coldstart_models.h
)

# Create library
add_library(hala_recsys_advanced STATIC
    ${DEEP_MODELS_SOURCES}
    ${SEQUENTIAL_MODELS_SOURCES}
    ${GRAPH_MODELS_SOURCES}
    ${MULTITASK_MODELS_SOURCES}
    ${COLDSTART_MODELS_SOURCES}
)

# Include directories
target_include_directories(hala_recsys_advanced PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../..
)

# Link with parent recsys library
target_link_libraries(hala_recsys_advanced PUBLIC
    hala_core
)

# Optional: OpenMP support for parallelization
find_package(OpenMP)
if(OpenMP_CXX_FOUND)
    target_link_libraries(hala_recsys_advanced PUBLIC OpenMP::OpenMP_CXX)
    target_compile_definitions(hala_recsys_advanced PUBLIC HALA_USE_OPENMP)
endif()

# Optional: BLAS/LAPACK for linear algebra
find_package(BLAS)
find_package(LAPACK)
if(BLAS_FOUND AND LAPACK_FOUND)
    target_link_libraries(hala_recsys_advanced PUBLIC ${BLAS_LIBRARIES} ${LAPACK_LIBRARIES})
    target_compile_definitions(hala_recsys_advanced PUBLIC HALA_USE_BLAS)
endif()

# Install targets
install(TARGETS hala_recsys_advanced
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)

install(FILES ${HEADERS}
    DESTINATION include/hala/recsys/advanced
)

# Build examples (optional)
option(BUILD_RECSYS_EXAMPLES "Build recommendation system examples" OFF)
if(BUILD_RECSYS_EXAMPLES)
    add_subdirectory(examples)
endif()

# Build tests (optional)
option(BUILD_RECSYS_TESTS "Build recommendation system tests" OFF)
if(BUILD_RECSYS_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
