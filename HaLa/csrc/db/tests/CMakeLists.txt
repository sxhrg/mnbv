cmake_minimum_required(VERSION 3.15)

project(hala_db_tests)

# 测试可执行文件
add_executable(test_db test_db.cpp)

target_link_libraries(test_db PRIVATE hala_db)

# 添加测试
enable_testing()
add_test(NAME db_tests COMMAND test_db)
