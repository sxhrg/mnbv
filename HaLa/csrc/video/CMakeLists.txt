# Video Module CMakeLists.txt

set(VIDEO_SOURCES
    optical_flow.cpp
    action_recognition.cpp
    video_detection.cpp
    temporal_action_localization.cpp
    video_understanding.cpp
)

set(VIDEO_HEADERS
    optical_flow.hpp
    action_recognition.hpp
    video_detection.hpp
    temporal_action_localization.hpp
    video_understanding.hpp
)

# 创建视频库
add_library(hala_video STATIC ${VIDEO_SOURCES})

# 包含目录
target_include_directories(hala_video PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
)

# 链接OpenCV
find_package(OpenCV REQUIRED)
target_link_libraries(hala_video PUBLIC ${OpenCV_LIBS})

# C++17标准
target_compile_features(hala_video PUBLIC cxx_std_17)

# 编译选项
if(MSVC)
    target_compile_options(hala_video PRIVATE /W4)
else()
    target_compile_options(hala_video PRIVATE -Wall -Wextra -pedantic)
endif()

# 安装
install(TARGETS hala_video
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES ${VIDEO_HEADERS}
    DESTINATION include/hala/video
)

# 测试
if(BUILD_TESTS)
    add_subdirectory(tests)
endif()
