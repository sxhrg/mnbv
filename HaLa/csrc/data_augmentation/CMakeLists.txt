cmake_minimum_required(VERSION 3.15)

# Data Augmentation Library
project(hala_data_augmentation LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Header files
set(DATA_AUGMENTATION_HEADERS
    augmentation_base.hpp
    image_augmentation.hpp
    image_augmentation_advanced.hpp
    text_augmentation.hpp
    audio_augmentation.hpp
    auto_augment.hpp
    preprocessing.hpp
    sampling.hpp
    batch_processing.hpp
    data_augmentation.hpp
)

# Create interface library (header-only)
add_library(hala_data_augmentation INTERFACE)

target_include_directories(hala_data_augmentation INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include/hala/data_augmentation>
)

# Installation
install(FILES ${DATA_AUGMENTATION_HEADERS}
    DESTINATION include/hala/data_augmentation
)

install(TARGETS hala_data_augmentation
    EXPORT hala_data_augmentation_targets
)

install(EXPORT hala_data_augmentation_targets
    FILE hala_data_augmentation_targets.cmake
    NAMESPACE hala::
    DESTINATION lib/cmake/hala
)

# Examples (optional)
option(BUILD_DATA_AUGMENTATION_EXAMPLES "Build data augmentation examples" OFF)

if(BUILD_DATA_AUGMENTATION_EXAMPLES)
    add_subdirectory(examples)
endif()

# Tests (optional)
option(BUILD_DATA_AUGMENTATION_TESTS "Build data augmentation tests" OFF)

if(BUILD_DATA_AUGMENTATION_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
