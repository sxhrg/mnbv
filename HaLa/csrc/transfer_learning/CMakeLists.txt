cmake_minimum_required(VERSION 3.15)

# 迁移学习和域适应模块

set(TRANSFER_LEARNING_SOURCES
    transfer_learning.cpp
    domain_adaptation.cpp
    zero_shot_learning.cpp
    continual_learning.cpp
    applications.cpp
)

set(TRANSFER_LEARNING_HEADERS
    transfer_learning.h
    domain_adaptation.h
    zero_shot_learning.h
    continual_learning.h
    applications.h
)

# 创建迁移学习库
add_library(hala_transfer_learning STATIC ${TRANSFER_LEARNING_SOURCES})

target_include_directories(hala_transfer_learning PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
)

# 链接依赖
target_link_libraries(hala_transfer_learning PUBLIC
    hala_core
    hala_autograd
    hala_optim
)

# 编译选项
target_compile_features(hala_transfer_learning PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(hala_transfer_learning PRIVATE /W4 /O2)
else()
    target_compile_options(hala_transfer_learning PRIVATE -Wall -Wextra -O3 -march=native)
endif()

# 安装
install(TARGETS hala_transfer_learning
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES ${TRANSFER_LEARNING_HEADERS}
    DESTINATION include/hala/transfer_learning
)

# 示例程序
if(BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# 测试
if(BUILD_TESTS)
    add_subdirectory(tests)
endif()
