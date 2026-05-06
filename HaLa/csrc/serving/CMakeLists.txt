cmake_minimum_required(VERSION 3.15)

# Serving模块
set(SERVING_SOURCES
    example.cpp
)

set(SERVING_HEADERS
    model_server.hpp
    load_balancer.hpp
    rest_server.hpp
    grpc_server.hpp
    websocket_server.hpp
    monitoring.hpp
    deployment.hpp
    optimization.hpp
    serving_server.hpp
)

# 创建serving库
add_library(hala_serving INTERFACE)
target_include_directories(hala_serving INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

# 示例可执行文件
add_executable(serving_example ${SERVING_SOURCES})
target_link_libraries(serving_example PRIVATE hala_serving)

# 设置C++标准
set_target_properties(serving_example PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

# 线程支持
find_package(Threads REQUIRED)
target_link_libraries(serving_example PRIVATE Threads::Threads)

# 可选依赖
# find_package(gRPC CONFIG)
# if(gRPC_FOUND)
#     target_link_libraries(serving_example PRIVATE gRPC::grpc++)
#     target_compile_definitions(serving_example PRIVATE HALA_USE_GRPC)
# endif()

# find_package(Boost COMPONENTS beast)
# if(Boost_FOUND)
#     target_link_libraries(serving_example PRIVATE Boost::beast)
#     target_compile_definitions(serving_example PRIVATE HALA_USE_BOOST_BEAST)
# endif()

# 安装
install(FILES ${SERVING_HEADERS} DESTINATION include/hala/serving)
install(TARGETS serving_example DESTINATION bin)

# 测试
if(BUILD_TESTING)
    add_executable(serving_test test_serving.cpp)
    target_link_libraries(serving_test PRIVATE hala_serving Threads::Threads)
    add_test(NAME serving_test COMMAND serving_test)
endif()
