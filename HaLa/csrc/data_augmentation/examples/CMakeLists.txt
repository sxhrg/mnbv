cmake_minimum_required(VERSION 3.15)

project(data_augmentation_examples)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find parent library
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/..)

# Example executables
add_executable(image_example image_example.cpp)
add_executable(text_example text_example.cpp)
add_executable(audio_example audio_example.cpp)
add_executable(preprocessing_example preprocessing_example.cpp)
add_executable(dataloader_example dataloader_example.cpp)
add_executable(sampling_example sampling_example.cpp)

# Link with data augmentation library
target_link_libraries(image_example hala_data_augmentation)
target_link_libraries(text_example hala_data_augmentation)
target_link_libraries(audio_example hala_data_augmentation)
target_link_libraries(preprocessing_example hala_data_augmentation)
target_link_libraries(dataloader_example hala_data_augmentation)
target_link_libraries(sampling_example hala_data_augmentation)

# Install examples
install(TARGETS
    image_example
    text_example
    audio_example
    preprocessing_example
    dataloader_example
    sampling_example
    DESTINATION bin/examples
)
