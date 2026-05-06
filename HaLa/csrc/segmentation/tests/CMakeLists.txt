cmake_minimum_required(VERSION 3.15)

project(SegmentationTests)

# 查找OpenCV
find_package(OpenCV REQUIRED)

# 测试程序
add_executable(segmentation_tests
    segmentation_tests.cpp
)

target_link_libraries(segmentation_tests
    hala_segmentation
    ${OpenCV_LIBS}
)

# 设置输出目录
set_target_properties(segmentation_tests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# 添加测试
add_test(NAME SegmentationTests COMMAND segmentation_tests)
