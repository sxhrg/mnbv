cmake_minimum_required(VERSION 3.10)

# Interpretability module
set(INTERPRETABILITY_SOURCES
    feature_importance.cpp
    model_visualization.cpp
    explainer.cpp
    debug_tools.cpp
)

set(INTERPRETABILITY_HEADERS
    feature_importance.h
    model_visualization.h
    explainer.h
    debug_tools.h
    interactive_tools.h
    adversarial.h
)

# Create interpretability library
add_library(hala_interpretability STATIC ${INTERPRETABILITY_SOURCES})

# Set C++ standard
target_compile_features(hala_interpretability PUBLIC cxx_std_17)

# Include directories
target_include_directories(hala_interpretability PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

# Compiler options
if(MSVC)
    target_compile_options(hala_interpretability PRIVATE /W4)
else()
    target_compile_options(hala_interpretability PRIVATE -Wall -Wextra -pedantic)
endif()

# Optional: Enable OpenMP for parallel processing
find_package(OpenMP)
if(OpenMP_CXX_FOUND)
    target_link_libraries(hala_interpretability PUBLIC OpenMP::OpenMP_CXX)
endif()

# Install targets
install(TARGETS hala_interpretability
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)

install(FILES ${INTERPRETABILITY_HEADERS}
    DESTINATION include/hala/interpretability
)

# Optional: Build examples
option(BUILD_INTERPRETABILITY_EXAMPLES "Build interpretability examples" OFF)

if(BUILD_INTERPRETABILITY_EXAMPLES)
    add_subdirectory(examples)
endif()

# Optional: Build tests
option(BUILD_INTERPRETABILITY_TESTS "Build interpretability tests" OFF)

if(BUILD_INTERPRETABILITY_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Print configuration
message(STATUS "Interpretability module configuration:")
message(STATUS "  C++ Standard: C++17")
message(STATUS "  OpenMP: ${OpenMP_CXX_FOUND}")
message(STATUS "  Build Examples: ${BUILD_INTERPRETABILITY_EXAMPLES}")
message(STATUS "  Build Tests: ${BUILD_INTERPRETABILITY_TESTS}")
