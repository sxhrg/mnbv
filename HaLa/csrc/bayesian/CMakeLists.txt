cmake_minimum_required(VERSION 3.15)

# Bayesian Inference Module
set(BAYESIAN_SOURCES
    bayesian_network.cpp
    markov_network.cpp
    mcmc.cpp
    variational_inference.cpp
    bayesian_optimization.cpp
    bayesian_applications.cpp
)

set(BAYESIAN_HEADERS
    bayesian_network.hpp
    markov_network.hpp
    mcmc.hpp
    variational_inference.hpp
    bayesian_optimization.hpp
    bayesian_applications.hpp
)

# Create bayesian library
add_library(hala_bayesian ${BAYESIAN_SOURCES} ${BAYESIAN_HEADERS})

target_include_directories(hala_bayesian
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${EIGEN3_INCLUDE_DIR}
)

target_link_libraries(hala_bayesian
    PUBLIC
        Eigen3::Eigen
)

# Set C++ standard
target_compile_features(hala_bayesian PUBLIC cxx_std_17)

# Compiler warnings
if(MSVC)
    target_compile_options(hala_bayesian PRIVATE /W4)
else()
    target_compile_options(hala_bayesian PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Install targets
install(TARGETS hala_bayesian
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
    RUNTIME DESTINATION bin
)

install(FILES ${BAYESIAN_HEADERS}
    DESTINATION include/hala/bayesian
)

# Examples (optional)
option(BUILD_BAYESIAN_EXAMPLES "Build Bayesian inference examples" OFF)

if(BUILD_BAYESIAN_EXAMPLES)
    add_subdirectory(examples)
endif()

# Tests (optional)
option(BUILD_BAYESIAN_TESTS "Build Bayesian inference tests" OFF)

if(BUILD_BAYESIAN_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
