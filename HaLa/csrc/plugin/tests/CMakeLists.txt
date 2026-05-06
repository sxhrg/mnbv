cmake_minimum_required(VERSION 3.15)

# Plugin system tests
add_executable(test_plugin
    test_plugin.cpp
)

target_link_libraries(test_plugin PRIVATE
    hala_plugin
)

target_compile_features(test_plugin PRIVATE cxx_std_17)

# Add test
enable_testing()
add_test(NAME PluginSystemTest COMMAND test_plugin)

# Install test executable
install(TARGETS test_plugin
    RUNTIME DESTINATION bin/tests
)
