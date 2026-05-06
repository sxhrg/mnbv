cmake_minimum_required(VERSION 3.15)

# 图像分割模块
project(HaLa_Segmentation LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 查找依赖
find_package(OpenCV REQUIRED)

# 头文件
set(SEGMENTATION_HEADERS
    segmentation_base.hpp
    segmentation.hpp
    semantic/fcn.hpp
    semantic/unet.hpp
    semantic/deeplab.hpp
    instance/mask_rcnn.hpp
    instance/solov2.hpp
    panoptic/panoptic_segmentation.hpp
    medical/medical_segmentation.hpp
    applications/segmentation_applications.hpp
    utils/segmentation_utils.hpp
)

# 创建接口库
add_library(hala_segmentation INTERFACE)

target_include_directories(hala_segmentation INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${OpenCV_INCLUDE_DIRS}
)

target_link_libraries(hala_segmentation INTERFACE
    ${OpenCV_LIBS}
)

# 编译选项
if(MSVC)
    target_compile_options(hala_segmentation INTERFACE /W4)
else()
    target_compile_options(hala_segmentation INTERFACE -Wall -Wextra -pedantic)
endif()

# 启用GPU支持
option(SEGMENTATION_USE_CUDA "Enable CUDA support for segmentation" OFF)
if(SEGMENTATION_USE_CUDA)
    find_package(CUDA REQUIRED)
    target_compile_definitions(hala_segmentation INTERFACE USE_CUDA)
    target_include_directories(hala_segmentation INTERFACE ${CUDA_INCLUDE_DIRS})
    target_link_libraries(hala_segmentation INTERFACE ${CUDA_LIBRARIES})
endif()

# 示例程序
option(BUILD_SEGMENTATION_EXAMPLES "Build segmentation examples" ON)
if(BUILD_SEGMENTATION_EXAMPLES)
    add_subdirectory(examples)
endif()

# 测试
option(BUILD_SEGMENTATION_TESTS "Build segmentation tests" ON)
if(BUILD_SEGMENTATION_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# 安装
install(FILES ${SEGMENTATION_HEADERS} DESTINATION include/hala/segmentation)
