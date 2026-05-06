# HaLa图计算模块CMake配置

cmake_minimum_required(VERSION 3.15)

# 图计算模块源文件
set(HALA_GRAPH_SOURCES
    # 核心数据结构
    ${CMAKE_CURRENT_SOURCE_DIR}/core/graph_storage.c
    ${CMAKE_CURRENT_SOURCE_DIR}/core/dynamic_graph.c

    # 图算法
    ${CMAKE_CURRENT_SOURCE_DIR}/algorithms/traversal.c
    ${CMAKE_CURRENT_SOURCE_DIR}/algorithms/shortest_path.c
    ${CMAKE_CURRENT_SOURCE_DIR}/algorithms/centrality.c
    ${CMAKE_CURRENT_SOURCE_DIR}/algorithms/community.c
    ${CMAKE_CURRENT_SOURCE_DIR}/algorithms/connectivity.c

    # 网络分析
    ${CMAKE_CURRENT_SOURCE_DIR}/network/metrics.c

    # 存储与I/O
    ${CMAKE_CURRENT_SOURCE_DIR}/storage/io.c

    # 并行计算
    ${CMAKE_CURRENT_SOURCE_DIR}/parallel/parallel_config.c
)

# 添加到父项目
if(DEFINED HALA_SOURCES)
    list(APPEND HALA_SOURCES ${HALA_GRAPH_SOURCES})
    set(HALA_SOURCES ${HALA_SOURCES} PARENT_SCOPE)
endif()

# 独立编译选项（可选）
if(BUILD_GRAPH_MODULE_STANDALONE)
    add_library(hala_graph STATIC ${HALA_GRAPH_SOURCES})

    target_include_directories(hala_graph PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/..
    )

    target_compile_options(hala_graph PRIVATE
        -Wall -Wextra -O3 -march=native
    )

    # 链接数学库
    target_link_libraries(hala_graph PRIVATE m)

    # 安装
    install(TARGETS hala_graph
        ARCHIVE DESTINATION lib
        LIBRARY DESTINATION lib
    )

    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/hala_graph.h
        DESTINATION include/hala
    )
endif()
