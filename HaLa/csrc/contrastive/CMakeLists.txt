cmake_minimum_required(VERSION 3.10)

# Contrastive Learning Module
set(CONTRASTIVE_SOURCES
    contrastive.hpp
    contrastive_loss.hpp
    simclr.hpp
    moco.hpp
    byol.hpp
    simsiam.hpp
    barlow_twins.hpp
    augmentation.hpp
    negative_sampling.hpp
    multimodal.hpp
)

# Add header files to project
add_library(hala_contrastive INTERFACE)
target_include_directories(hala_contrastive INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

# Test executable
add_executable(test_contrastive test_contrastive.cpp)
target_link_libraries(test_contrastive hala_contrastive)

# Set C++ standard
set_target_properties(test_contrastive PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

# Add test
enable_testing()
add_test(NAME ContrastiveLearningTest COMMAND test_contrastive)

# Installation
install(FILES ${CONTRASTIVE_SOURCES} DESTINATION include/hala/contrastive)

# Documentation
set(CONTRASTIVE_DOCS
    README.md
)

install(FILES ${CONTRASTIVE_DOCS} DESTINATION share/doc/hala/contrastive)
