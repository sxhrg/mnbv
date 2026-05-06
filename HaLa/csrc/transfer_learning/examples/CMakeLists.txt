cmake_minimum_required(VERSION 3.15)

# 迁移学习示例程序

# 基础迁移学习示例
add_executable(basic_transfer basic_transfer.cpp)
target_link_libraries(basic_transfer PRIVATE hala_transfer_learning)

# 持续学习示例
add_executable(continual_learning_demo continual_learning_demo.cpp)
target_link_libraries(continual_learning_demo PRIVATE hala_transfer_learning)

# 应用示例
add_executable(applications_demo applications_demo.cpp)
target_link_libraries(applications_demo PRIVATE hala_transfer_learning)

# 安装示例
install(TARGETS
    basic_transfer
    continual_learning_demo
    applications_demo
    RUNTIME DESTINATION bin/examples
)
