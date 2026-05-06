cmake_minimum_required(VERSION 3.15)

# Bayesian examples
set(EXAMPLES
    bayesian_network_example
    mcmc_example
    bayesian_optimization_example
)

foreach(EXAMPLE ${EXAMPLES})
    add_executable(${EXAMPLE} ${EXAMPLE}.cpp)

    target_link_libraries(${EXAMPLE}
        PRIVATE
            hala_bayesian
            Eigen3::Eigen
    )

    target_compile_features(${EXAMPLE} PRIVATE cxx_std_17)

    # Install examples
    install(TARGETS ${EXAMPLE}
        RUNTIME DESTINATION bin/examples/bayesian
    )
endforeach()
