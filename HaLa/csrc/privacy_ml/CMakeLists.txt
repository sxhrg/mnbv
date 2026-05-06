cmake_minimum_required(VERSION 3.15)
project(HaLa_PrivacyML LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 隐私保护机器学习模块
add_library(privacy_ml INTERFACE)

target_include_directories(privacy_ml INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# 头文件
set(PRIVACY_ML_HEADERS
    differential_privacy.hpp
    secure_multiparty.hpp
    homomorphic_encryption.hpp
    federated_privacy.hpp
    attack_defense.hpp
    privacy_ml.hpp
)

# 安装头文件
install(FILES ${PRIVACY_ML_HEADERS}
    DESTINATION include/hala/privacy_ml
)

# 示例和测试
option(BUILD_PRIVACY_ML_EXAMPLES "Build privacy ML examples" ON)
option(BUILD_PRIVACY_ML_TESTS "Build privacy ML tests" ON)

if(BUILD_PRIVACY_ML_EXAMPLES)
    add_executable(privacy_ml_examples examples.cpp)
    target_link_libraries(privacy_ml_examples PRIVATE privacy_ml)
endif()

if(BUILD_PRIVACY_ML_TESTS)
    add_executable(privacy_ml_tests tests.cpp)
    target_link_libraries(privacy_ml_tests PRIVATE privacy_ml)
endif()
