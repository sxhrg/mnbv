cmake_minimum_required(VERSION 3.18)

# 因果推断模块
set(CAUSAL_SOURCES
    causal_graph.cpp
    causal_discovery.cpp
    causal_inference.cpp
    causal_effect.cpp
    deep_causal.cpp
)

set(CAUSAL_HEADERS
    causal_graph.hpp
    causal_discovery.hpp
    causal_inference.hpp
    causal_effect.hpp
    deep_causal.hpp
)

# 创建因果推断库
add_library(hala_causal STATIC ${CAUSAL_SOURCES})

# 包含目录
target_include_directories(hala_causal PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
    ${EIGEN3_INCLUDE_DIR}
)

# 链接依赖
target_link_libraries(hala_causal PUBLIC
    Eigen3::Eigen
    ${TORCH_LIBRARIES}
)

# 编译选项
target_compile_features(hala_causal PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(hala_causal PRIVATE /W4 /O2)
else()
    target_compile_options(hala_causal PRIVATE -Wall -Wextra -O3 -march=native)
endif()

# 安装
install(TARGETS hala_causal
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)

install(FILES ${CAUSAL_HEADERS}
    DESTINATION include/hala/causal
)

# 测试
if(BUILD_TESTS)
    add_subdirectory(tests)
endif()

# 示例
if(BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
