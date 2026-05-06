cmake_minimum_required(VERSION 3.10)

# Recommendation System Module
set(RECSYS_SOURCES
    hala_recsys.c
    hala_recsys_deep.c
    hala_recsys_sequential.c
)

set(RECSYS_HEADERS
    hala_recsys.h
)

# Create recommendation system library
add_library(hala_recsys STATIC ${RECSYS_SOURCES})

target_include_directories(hala_recsys PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

target_link_libraries(hala_recsys
    hala_core
    m
)

# Installation
install(TARGETS hala_recsys
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES ${RECSYS_HEADERS}
    DESTINATION include/hala
)

# Optional: Build examples
option(BUILD_RECSYS_EXAMPLES "Build recommendation system examples" OFF)

if(BUILD_RECSYS_EXAMPLES)
    add_executable(recsys_example_cf examples/example_collaborative_filtering.c)
    target_link_libraries(recsys_example_cf hala_recsys hala_core)

    add_executable(recsys_example_mf examples/example_matrix_factorization.c)
    target_link_libraries(recsys_example_mf hala_recsys hala_core)

    add_executable(recsys_example_ncf examples/example_ncf.c)
    target_link_libraries(recsys_example_ncf hala_recsys hala_core)

    add_executable(recsys_example_gru4rec examples/example_gru4rec.c)
    target_link_libraries(recsys_example_gru4rec hala_recsys hala_core)
endif()

# Optional: Build tests
option(BUILD_RECSYS_TESTS "Build recommendation system tests" OFF)

if(BUILD_RECSYS_TESTS)
    enable_testing()

    add_executable(test_user_cf tests/test_user_cf.c)
    target_link_libraries(test_user_cf hala_recsys hala_core)
    add_test(NAME test_user_cf COMMAND test_user_cf)

    add_executable(test_svd tests/test_svd.c)
    target_link_libraries(test_svd hala_recsys hala_core)
    add_test(NAME test_svd COMMAND test_svd)

    add_executable(test_als tests/test_als.c)
    target_link_libraries(test_als hala_recsys hala_core)
    add_test(NAME test_als COMMAND test_als)

    add_executable(test_metrics tests/test_metrics.c)
    target_link_libraries(test_metrics hala_recsys hala_core)
    add_test(NAME test_metrics COMMAND test_metrics)
endif()
