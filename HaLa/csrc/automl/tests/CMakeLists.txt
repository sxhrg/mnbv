cmake_minimum_required(VERSION 3.10)

# Test executable
add_executable(test_automl test_automl.c)

# Link with AutoML library
target_link_libraries(test_automl hala_automl m)

# Include directories
target_include_directories(test_automl PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

# Add test
add_test(NAME AutoMLTests COMMAND test_automl)
