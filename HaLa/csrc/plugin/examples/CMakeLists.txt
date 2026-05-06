cmake_minimum_required(VERSION 3.15)

# Example plugin (shared library)
add_library(example_plugin SHARED
    example_plugin.cpp
)

target_include_directories(example_plugin PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_compile_features(example_plugin PRIVATE cxx_std_17)

# Set output name without lib prefix on all platforms for consistency
set_target_properties(example_plugin PROPERTIES
    PREFIX ""
    OUTPUT_NAME "example_plugin"
)

# Define HALA_PLUGIN_EXPORTS for Windows DLL export
target_compile_definitions(example_plugin PRIVATE HALA_PLUGIN_EXPORTS)

# Example application
add_executable(plugin_example
    plugin_example.cpp
)

target_link_libraries(plugin_example PRIVATE
    hala_plugin
)

target_compile_features(plugin_example PRIVATE cxx_std_17)

# Install targets
install(TARGETS example_plugin plugin_example
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)
