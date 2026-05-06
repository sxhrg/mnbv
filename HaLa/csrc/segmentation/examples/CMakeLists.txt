cmake_minimum_required(VERSION 3.15)

project(SegmentationExamples)

# 查找OpenCV
find_package(OpenCV REQUIRED)

# 示例程序
add_executable(segmentation_examples
    segmentation_examples.cpp
)

target_link_libraries(segmentation_examples
    hala_segmentation
    ${OpenCV_LIBS}
)

# 设置输出目录
set_target_properties(segmentation_examples PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# 复制测试数据（如果存在）
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test_data)
    file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/test_data
         DESTINATION ${CMAKE_BINARY_DIR}/bin)
endif()
