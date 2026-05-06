cmake_minimum_required(VERSION 3.15)

# 异常检测模块
add_library(anomaly_detection INTERFACE)

target_include_directories(anomaly_detection INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_sources(anomaly_detection INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/anomaly_base.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/statistical_detectors.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/ml_detectors.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/deep_learning_detectors.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/timeseries_detectors.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/advanced_detectors.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/applications.hpp
    ${CMAKE_CURRENT_SOURCE_DIR}/anomaly_detection.hpp
)

# 测试可执行文件
add_executable(test_anomaly_detection
    test_anomaly_detection.cpp
)

target_link_libraries(test_anomaly_detection
    PRIVATE
    anomaly_detection
)

# 设置C++标准
target_compile_features(test_anomaly_detection PRIVATE cxx_std_17)

# 添加编译选项
if(MSVC)
    target_compile_options(test_anomaly_detection PRIVATE /W4)
else()
    target_compile_options(test_anomaly_detection PRIVATE -Wall -Wextra -pedantic)
endif()

# 安装
install(TARGETS test_anomaly_detection
    RUNTIME DESTINATION bin
)

install(FILES
    anomaly_base.hpp
    statistical_detectors.hpp
    ml_detectors.hpp
    deep_learning_detectors.hpp
    timeseries_detectors.hpp
    advanced_detectors.hpp
    applications.hpp
    anomaly_detection.hpp
    DESTINATION include/hala/anomaly_detection
)
