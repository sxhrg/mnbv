cmake_minimum_required(VERSION 3.15)

# 迁移学习测试

add_executable(test_transfer_learning test_transfer_learning.cpp)

target_link_libraries(test_transfer_learning PRIVATE
    hala_transfer_learning
)

# 添加测试
enable_testing()
add_test(NAME TransferLearningTests COMMAND test_transfer_learning)

# 安装测试
install(TARGETS test_transfer_learning
    RUNTIME DESTINATION bin/tests
)
