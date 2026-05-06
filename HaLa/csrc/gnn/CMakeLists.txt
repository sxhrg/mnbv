# GNN模块 CMakeLists.txt

cmake_minimum_required(VERSION 3.15)

# 源文件
set(GNN_SOURCES
    graph_structure.cpp
    gnn_layers.cpp
    advanced_gnn.cpp
    advanced_layers.cpp
    chebnet.cpp
    graph_pooling.cpp
    graph_tasks.cpp
    spatiotemporal_gnn.cpp
    social_network_analysis.cpp
)

# 头文件
set(GNN_HEADERS
    graph_structure.hpp
    gnn_layers.hpp
    advanced_gnn.hpp
    advanced_layers.hpp
    chebnet.hpp
    graph_pooling.hpp
    graph_tasks.hpp
    gnn_applications.hpp
    spatiotemporal_gnn.hpp
    social_network_analysis.hpp
)

# 创建GNN库
add_library(hala_gnn STATIC ${GNN_SOURCES})

# 包含目录
target_include_directories(hala_gnn PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
    ${EIGEN3_INCLUDE_DIR}
)

# 链接依赖
target_link_libraries(hala_gnn PUBLIC
    hala_core
    hala_linalg
)

# 编译选项
target_compile_features(hala_gnn PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(hala_gnn PRIVATE /W4 /WX)
else()
    target_compile_options(hala_gnn PRIVATE -Wall -Wextra -Wpedantic)
endif()

# 安装
install(TARGETS hala_gnn
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)

install(FILES ${GNN_HEADERS}
    DESTINATION include/hala/gnn
)

# 测试
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

# 示例
if(BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
