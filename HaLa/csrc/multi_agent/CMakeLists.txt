cmake_minimum_required(VERSION 3.14)
project(HaLa_MultiAgent)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 包含目录
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/..)

# 多智能体系统库
add_library(hala_multi_agent INTERFACE)
target_include_directories(hala_multi_agent INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# 头文件列表
set(MULTI_AGENT_HEADERS
    agent_base.hpp
    environment.hpp
    communication.hpp
    coordination.hpp
    maddpg.hpp
    qmix.hpp
    coma.hpp
    competitive.hpp
    applications.hpp
    multi_agent_system.hpp
)

# 安装头文件
install(FILES ${MULTI_AGENT_HEADERS}
    DESTINATION include/hala/multi_agent
)

# 测试可执行文件
add_executable(test_multi_agent test_multi_agent.cpp)
target_link_libraries(test_multi_agent hala_multi_agent)

# 启用测试
enable_testing()
add_test(NAME MultiAgentTest COMMAND test_multi_agent)

# 编译选项
if(MSVC)
    target_compile_options(test_multi_agent PRIVATE /W4)
else()
    target_compile_options(test_multi_agent PRIVATE -Wall -Wextra -pedantic)
endif()

# 优化选项
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    if(MSVC)
        target_compile_options(test_multi_agent PRIVATE /O2)
    else()
        target_compile_options(test_multi_agent PRIVATE -O3 -march=native)
    endif()
endif()
