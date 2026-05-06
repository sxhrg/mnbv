cmake_minimum_required(VERSION 3.15)

# 实验管理模块
set(EXPERIMENTS_SOURCES
    experiment.cpp
    tracker.cpp
    backends.cpp
    analysis.cpp
    distributed.cpp
)

set(EXPERIMENTS_HEADERS
    experiment.h
    tracker.h
    backends.h
    analysis.h
    distributed.h
)

# 创建实验管理库
add_library(hala_experiments STATIC ${EXPERIMENTS_SOURCES})

target_include_directories(hala_experiments PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
)

# 链接依赖
target_link_libraries(hala_experiments PUBLIC
    jsoncpp
    pthread
)

# 设置C++标准
target_compile_features(hala_experiments PUBLIC cxx_std_17)

# 编译选项
target_compile_options(hala_experiments PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    $<$<CONFIG:Release>:-O3>
    $<$<CONFIG:Debug>:-g -O0>
)

# 安装规则
install(TARGETS hala_experiments
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES ${EXPERIMENTS_HEADERS}
    DESTINATION include/hala/experiments
)

# Python绑定
install(FILES experiments.py
    DESTINATION lib/python/hala
)

# 测试程序
if(BUILD_TESTING)
    add_executable(test_experiments test_experiments.cpp)
    target_link_libraries(test_experiments PRIVATE hala_experiments)

    add_test(NAME ExperimentsTest COMMAND test_experiments)
endif()

# 示例程序
add_executable(experiments_example examples.py)
set_target_properties(experiments_example PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/examples
)
