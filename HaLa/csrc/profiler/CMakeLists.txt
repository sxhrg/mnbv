cmake_minimum_required(VERSION 3.15)

# Profiler库
add_library(hala_profiler STATIC
    profiler_types.hpp
    cpu_profiler.hpp
    cpu_profiler.cpp
    gpu_profiler.hpp
    gpu_profiler.cpp
    memory_profiler.hpp
    memory_profiler.cpp
    visualizer.hpp
    visualizer.cpp
    auto_tuner.hpp
    auto_tuner.cpp
    profiler.hpp
    profiler.cpp
)

target_include_directories(hala_profiler PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
)

# Windows特定设置
if(WIN32)
    target_link_libraries(hala_profiler PUBLIC
        pdh
        psapi
        dbghelp
    )
    target_compile_definitions(hala_profiler PRIVATE
        _WIN32_WINNT=0x0601
        NOMINMAX
    )
endif()

# 可选的NVML支持
find_library(NVML_LIBRARY nvml HINTS
    "C:/Program Files/NVIDIA Corporation/NVSMI"
    "$ENV{CUDA_PATH}/lib/x64"
)

if(NVML_LIBRARY)
    target_link_libraries(hala_profiler PUBLIC ${NVML_LIBRARY})
    target_compile_definitions(hala_profiler PUBLIC HALA_USE_NVML)
    message(STATUS "NVML found: ${NVML_LIBRARY}")
else()
    message(STATUS "NVML not found, GPU profiling will use fallback methods")
endif()

# C++17支持
target_compile_features(hala_profiler PUBLIC cxx_std_17)

# 优化标志
if(MSVC)
    target_compile_options(hala_profiler PRIVATE
        /W4
        /O2
        /arch:AVX2
    )
else()
    target_compile_options(hala_profiler PRIVATE
        -Wall
        -Wextra
        -O3
        -march=native
    )
endif()

# 安装
install(TARGETS hala_profiler
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)

install(FILES
    profiler_types.hpp
    cpu_profiler.hpp
    gpu_profiler.hpp
    memory_profiler.hpp
    visualizer.hpp
    auto_tuner.hpp
    profiler.hpp
    DESTINATION include/hala/profiler
)

# 示例程序
add_executable(profiler_example example.cpp)
target_link_libraries(profiler_example PRIVATE hala_profiler)

# 测试程序
enable_testing()
add_executable(test_profiler test_profiler.cpp)
target_link_libraries(test_profiler PRIVATE hala_profiler)
add_test(NAME test_profiler COMMAND test_profiler)
