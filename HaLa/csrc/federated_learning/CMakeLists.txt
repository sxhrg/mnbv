cmake_minimum_required(VERSION 3.15)

project(HaLa_FederatedLearning LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 编译选项
if(MSVC)
    add_compile_options(/W4 /WX-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# 包含目录
include_directories(${CMAKE_CURRENT_SOURCE_DIR})

# 联邦学习库
add_library(federated_learning INTERFACE)
target_include_directories(federated_learning INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# 头文件
set(FEDERATED_HEADERS
    federated_types.h
    tensor.h
    federated_learning.h
    algorithms/fedavg.h
    algorithms/fedprox.h
    algorithms/fedadam.h
    algorithms/fedbn.h
    algorithms/scaffold.h
    personalized/personalized_fl.h
    privacy/privacy_mechanisms.h
    communication/compression.h
    security/secure_aggregation.h
    server/federated_server.h
    client/federated_client.h
    coordinator/federated_coordinator.h
)

# 示例程序
add_executable(federated_examples examples.cpp)
target_link_libraries(federated_examples federated_learning)

# 测试（如果启用）
option(BUILD_TESTS "Build tests" ON)
if(BUILD_TESTS)
    add_executable(federated_tests tests.cpp)
    target_link_libraries(federated_tests federated_learning)
    add_test(NAME FederatedLearningTests COMMAND federated_tests)
endif()

# 安装
install(FILES ${FEDERATED_HEADERS}
    DESTINATION include/hala/federated_learning
)

# 文档
option(BUILD_DOCS "Build documentation" OFF)
if(BUILD_DOCS)
    find_package(Doxygen)
    if(DOXYGEN_FOUND)
        set(DOXYGEN_IN ${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile.in)
        set(DOXYGEN_OUT ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile)

        configure_file(${DOXYGEN_IN} ${DOXYGEN_OUT} @ONLY)

        add_custom_target(doc_federated ALL
            COMMAND ${DOXYGEN_EXECUTABLE} ${DOXYGEN_OUT}
            WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
            COMMENT "Generating API documentation with Doxygen"
            VERBATIM
        )
    endif()
endif()

# 打印配置信息
message(STATUS "Federated Learning Module Configuration:")
message(STATUS "  C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "  Build Tests: ${BUILD_TESTS}")
message(STATUS "  Build Docs: ${BUILD_DOCS}")
