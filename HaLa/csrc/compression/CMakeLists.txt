cmake_minimum_required(VERSION 3.15)

# Compression module
set(COMPRESSION_SOURCES
    test_compression.cpp
    test_extended_compression.cpp
)

set(COMPRESSION_HEADERS
    quantization.hpp
    pruning.hpp
    distillation.hpp
    decomposition.hpp
    model_compressor.hpp
    deployment.hpp
    nas_compression.hpp
    dynamic_network.hpp
    hardware_aware.hpp
    model_converter.hpp
    inference_optimizer.hpp
)

# Create compression library
add_library(hala_compression INTERFACE)
target_include_directories(hala_compression INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

# Create compression test executable
add_executable(test_compression test_compression.cpp)
target_link_libraries(test_compression PRIVATE hala_compression)

# Create extended compression test executable
add_executable(test_extended_compression test_extended_compression.cpp)
target_link_libraries(test_extended_compression PRIVATE hala_compression)

# Set C++ standard
set_target_properties(test_compression test_extended_compression PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

# Add compile options
if(MSVC)
    target_compile_options(test_compression PRIVATE /W4)
    target_compile_options(test_extended_compression PRIVATE /W4)
else()
    target_compile_options(test_compression PRIVATE -Wall -Wextra -pedantic)
    target_compile_options(test_extended_compression PRIVATE -Wall -Wextra -pedantic)
endif()

# Install headers
install(FILES ${COMPRESSION_HEADERS}
    DESTINATION include/hala/compression
)

# Install library
install(TARGETS hala_compression
    EXPORT HaLaTargets
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
    RUNTIME DESTINATION bin
    INCLUDES DESTINATION include
)

message(STATUS "Compression module configured")
