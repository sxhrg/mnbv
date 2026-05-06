cmake_minimum_required(VERSION 3.15)

# Bayesian tests
set(TESTS
    test_bayesian_network
    test_mcmc
    test_bayesian_optimization
)

foreach(TEST ${TESTS})
    add_executable(${TEST} ${TEST}.cpp)

    target_link_libraries(${TEST}
        PRIVATE
            hala_bayesian
            Eigen3::Eigen
    )

    target_compile_features(${TEST} PRIVATE cxx_std_17)

    # Add test to CTest
    add_test(NAME ${TEST} COMMAND ${TEST})

    # Install tests
    install(TARGETS ${TEST}
        RUNTIME DESTINATION bin/tests/bayesian
    )
endforeach()
