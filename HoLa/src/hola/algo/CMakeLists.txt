add_library(hola_algo STATIC
    types.h
    descriptors.h
    descriptors.cpp
    vector_ops.h
    vector_ops.cpp
    special_functions.h
    special_functions.cpp
    interpolation.h
    interpolation.cpp
    integration.h
    integration.cpp
    random.h
    random.cpp
    statistics.h
    statistics.cpp
    math_utils.h
    vec.h
    matrix.h
    matrix.cpp
    half_float.h
    half_float.cpp
    fft.h
    fft.cpp
    timing.h
    timing.cpp
    polynomial.h
    polynomial.cpp
    sparse.h
    sparse.cpp
    # 04号方向: 线性代数、张量与稀疏计算
    dense_matrix.h
    dense_blas.h
    linalg_workspace.h
    decomposition.h
    eigensolvers.h
    least_squares.h
    sparse_matrix.h
    iterative_solvers.h
    tensor.h
    sparse_direct.h
    batch_block_linalg.h
    matrix_io.h
    matrix_functions.h
    graph_reorder.h
)

target_include_directories(hola_algo PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_compile_features(hola_algo PUBLIC cxx_std_20)

if(HOLA_BUILD_TESTS)
    add_executable(hola_algo_timing_smoke
        timing_smoke.cpp
    )

    target_include_directories(hola_algo_timing_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_link_libraries(hola_algo_timing_smoke PRIVATE
        hola_algo
    )

    add_test(NAME hola_algo_timing_smoke COMMAND hola_algo_timing_smoke)
endif()
