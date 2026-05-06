cmake_minimum_required(VERSION 3.15)

# Plugin system library
add_library(hala_plugin STATIC
    plugin_loader.cpp
    plugin_manager.cpp
    plugin_extensions.cpp
    plugin_marketplace.cpp
)

target_include_directories(hala_plugin PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

# Platform-specific libraries
if(WIN32)
    # Windows: no additional libraries needed for LoadLibrary
else()
    # Unix: need dl for dlopen
    target_link_libraries(hala_plugin PRIVATE ${CMAKE_DL_LIBS})
endif()

# C++17 required for filesystem
target_compile_features(hala_plugin PUBLIC cxx_std_17)

# Export headers
set(PLUGIN_HEADERS
    plugin_api.h
    plugin_loader.h
    plugin_manager.h
    plugin_extensions.h
    plugin_marketplace.h
)

# Install targets
install(TARGETS hala_plugin
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)

install(FILES ${PLUGIN_HEADERS}
    DESTINATION include/hala/plugin
)

# Example plugin
add_subdirectory(examples)

# Tests
if(BUILD_TESTS)
    add_subdirectory(tests)
endif()
