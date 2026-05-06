cmake_minimum_required(VERSION 3.15)

# GAN模块
set(GAN_SOURCES
    gan_base.cpp
    vanilla_gan.cpp
    dcgan.cpp
    wgan.cpp
    conditional_gan.cpp
    image_translation_gan.cpp
    advanced_gan.cpp
    gan_applications.cpp
    gan_training_tricks.cpp
)

set(GAN_HEADERS
    gan_base.hpp
    vanilla_gan.hpp
    dcgan.hpp
    wgan.hpp
    conditional_gan.hpp
    image_translation_gan.hpp
    advanced_gan.hpp
    gan_applications.hpp
    gan_training_tricks.hpp
)

# 创建GAN库
add_library(hala_gan STATIC ${GAN_SOURCES})

target_include_directories(hala_gan PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

# 链接依赖
target_link_libraries(hala_gan PUBLIC
    hala_core
    hala_linalg
)

# 设置编译选项
target_compile_features(hala_gan PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(hala_gan PRIVATE /W4 /WX-)
else()
    target_compile_options(hala_gan PRIVATE -Wall -Wextra -Wpedantic)
endif()

# 安装
install(TARGETS hala_gan
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)

install(FILES ${GAN_HEADERS}
    DESTINATION include/hala/gan
)

# 测试
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
