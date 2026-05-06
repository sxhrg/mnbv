cmake_minimum_required(VERSION 3.10)

project(HaLa_AutoML VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)

# AutoML source files
set(AUTOML_SOURCES
    automl.c
    feature_engineering.c
)

# AutoML header files
set(AUTOML_HEADERS
    automl.h
    automl_types.h
    feature_engineering.h
    model_selection.h
    ensemble_learning.h
    pipeline_optimization.h
    automl_applications.h
)

# Create AutoML library
add_library(hala_automl STATIC ${AUTOML_SOURCES})

# Include directories
target_include_directories(hala_automl PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../core
)

# Link with math library
target_link_libraries(hala_automl PUBLIC m)

# Installation
install(TARGETS hala_automl
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES ${AUTOML_HEADERS}
    DESTINATION include/hala/automl
)

# Optional: Build examples
option(BUILD_AUTOML_EXAMPLES "Build AutoML examples" OFF)

if(BUILD_AUTOML_EXAMPLES)
    add_subdirectory(examples)
endif()

# Optional: Build tests
option(BUILD_AUTOML_TESTS "Build AutoML tests" OFF)

if(BUILD_AUTOML_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
