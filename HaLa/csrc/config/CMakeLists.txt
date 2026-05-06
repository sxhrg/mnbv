cmake_minimum_required(VERSION 3.15)

# Configuration library
add_library(hala_config
    config_manager.cpp
    json_parser.cpp
    yaml_parser.cpp
    ini_parser.cpp
    config_tools.cpp
)

target_include_directories(hala_config
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_compile_features(hala_config PUBLIC cxx_std_17)

# Link with filesystem library if needed
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9.0)
    target_link_libraries(hala_config PUBLIC stdc++fs)
endif()

# Installation
install(TARGETS hala_config
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
)

install(FILES
    config.hpp
    config_types.hpp
    config_manager.hpp
    config_helpers.hpp
    config_tools.hpp
    json_parser.hpp
    yaml_parser.hpp
    ini_parser.hpp
    DESTINATION include/hala/config
)
