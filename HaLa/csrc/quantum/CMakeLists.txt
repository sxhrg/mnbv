# HaLa Quantum Computing Module
# 量子计算模拟模块构建配置

cmake_minimum_required(VERSION 3.15)

project(HaLa_Quantum LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# 编译选项
option(HALA_QUANTUM_USE_CUDA "Enable CUDA acceleration" OFF)
option(HALA_QUANTUM_USE_OPENCL "Enable OpenCL acceleration" OFF)
option(HALA_QUANTUM_USE_VULKAN "Enable Vulkan acceleration" OFF)
option(HALA_QUANTUM_BUILD_TESTS "Build quantum tests" ON)
option(HALA_QUANTUM_BUILD_EXAMPLES "Build quantum examples" ON)

# 源文件
set(QUANTUM_SOURCES
    core/qstate.c
    core/qgpu.c
    gates/qgates.c
    circuits/qcircuit.c
    algorithms/qalgorithms.c
    noise/qnoise.c
)

# 头文件
set(QUANTUM_HEADERS
    hala_quantum.h
)

# 创建量子计算库
add_library(hala_quantum STATIC ${QUANTUM_SOURCES})

# 包含目录
target_include_directories(hala_quantum PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

# 链接HaLa核心库
target_link_libraries(hala_quantum PUBLIC
    hala_core
    hala_linalg
)

# CUDA支持
if(HALA_QUANTUM_USE_CUDA)
    enable_language(CUDA)
    find_package(CUDAToolkit REQUIRED)

    target_compile_definitions(hala_quantum PRIVATE HALA_USE_CUDA)
    target_link_libraries(hala_quantum PRIVATE CUDA::cudart)

    # CUDA源文件
    set(CUDA_SOURCES
        core/qstate_cuda.cu
        gates/qgates_cuda.cu
    )

    target_sources(hala_quantum PRIVATE ${CUDA_SOURCES})
endif()

# OpenCL支持
if(HALA_QUANTUM_USE_OPENCL)
    find_package(OpenCL REQUIRED)

    target_compile_definitions(hala_quantum PRIVATE HALA_USE_OPENCL)
    target_link_libraries(hala_quantum PRIVATE OpenCL::OpenCL)
endif()

# Vulkan支持
if(HALA_QUANTUM_USE_VULKAN)
    find_package(Vulkan REQUIRED)

    target_compile_definitions(hala_quantum PRIVATE HALA_USE_VULKAN)
    target_link_libraries(hala_quantum PRIVATE Vulkan::Vulkan)
endif()

# 数学库
if(UNIX AND NOT APPLE)
    target_link_libraries(hala_quantum PRIVATE m)
endif()

# 编译标志
if(MSVC)
    target_compile_options(hala_quantum PRIVATE /W4 /O2)
else()
    target_compile_options(hala_quantum PRIVATE -Wall -Wextra -O3 -march=native)

    # OpenMP支持
    find_package(OpenMP)
    if(OpenMP_C_FOUND)
        target_link_libraries(hala_quantum PRIVATE OpenMP::OpenMP_C)
    endif()
endif()

# 安装
install(TARGETS hala_quantum
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES ${QUANTUM_HEADERS}
    DESTINATION include/hala
)

# 测试
if(HALA_QUANTUM_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# 示例
if(HALA_QUANTUM_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# 性能基准测试
add_subdirectory(benchmarks)

# 文档
find_package(Doxygen)
if(DOXYGEN_FOUND)
    set(DOXYGEN_IN ${CMAKE_CURRENT_SOURCE_DIR}/docs/Doxyfile.in)
    set(DOXYGEN_OUT ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile)

    configure_file(${DOXYGEN_IN} ${DOXYGEN_OUT} @ONLY)

    add_custom_target(quantum_docs
        COMMAND ${DOXYGEN_EXECUTABLE} ${DOXYGEN_OUT}
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMENT "Generating quantum module documentation"
        VERBATIM
    )
endif()

# 打印配置信息
message(STATUS "HaLa Quantum Computing Module Configuration:")
message(STATUS "  CUDA support: ${HALA_QUANTUM_USE_CUDA}")
message(STATUS "  OpenCL support: ${HALA_QUANTUM_USE_OPENCL}")
message(STATUS "  Vulkan support: ${HALA_QUANTUM_USE_VULKAN}")
message(STATUS "  Build tests: ${HALA_QUANTUM_BUILD_TESTS}")
message(STATUS "  Build examples: ${HALA_QUANTUM_BUILD_EXAMPLES}")
