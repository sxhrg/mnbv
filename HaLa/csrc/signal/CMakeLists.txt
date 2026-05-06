# Signal Processing Module CMakeLists.txt

# Signal processing source files
set(SIGNAL_SOURCES
    signal/adaptive_filter.cpp
    signal/advanced_signal_processing.cpp
    signal/blind_source_separation.cpp
    signal/convolution.cpp
    signal/filter_design.cpp
    signal/resampling.cpp
    signal/signal_generators.cpp
    signal/signal_object.cpp
    signal/signal_ops.cpp
    signal/signal_units.cpp
    signal/spectral.cpp
    signal/stft.cpp
    signal/wavelet.cpp
    signal/window.cpp
    signal/window_functions.cpp
)

# Add signal processing library
add_library(hala_signal STATIC ${SIGNAL_SOURCES})

target_include_directories(hala_signal PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(hala_signal PUBLIC
    hala_core
    hala_fft
)

# Enable optimizations
if(MSVC)
    target_compile_options(hala_signal PRIVATE /O2 /arch:AVX2)
else()
    target_compile_options(hala_signal PRIVATE -O3 -march=native -ffast-math)
endif()

# SIMD support
if(ENABLE_SIMD)
    if(MSVC)
        target_compile_definitions(hala_signal PRIVATE HALA_USE_SIMD)
    else()
        target_compile_options(hala_signal PRIVATE -mavx2 -mfma)
        target_compile_definitions(hala_signal PRIVATE HALA_USE_SIMD)
    endif()
endif()

# Examples
add_executable(signal_examples signal/signal_processing_examples.cpp)
target_link_libraries(signal_examples hala_signal hala_fft hala_core)

# Install targets
install(TARGETS hala_signal
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES
    include/hala_signal.h
    include/hala_signal_advanced.h
    DESTINATION include
)

# Tests (if testing is enabled)
if(BUILD_TESTING)
    add_executable(test_adaptive_filter tests/test_adaptive_filter.cpp)
    target_link_libraries(test_adaptive_filter hala_signal hala_core)
    add_test(NAME AdaptiveFilter COMMAND test_adaptive_filter)

    add_executable(test_stft tests/test_stft.cpp)
    target_link_libraries(test_stft hala_signal hala_fft hala_core)
    add_test(NAME STFT COMMAND test_stft)

    add_executable(test_wavelet tests/test_wavelet.cpp)
    target_link_libraries(test_wavelet hala_signal hala_core)
    add_test(NAME Wavelet COMMAND test_wavelet)

    add_executable(test_ica tests/test_ica.cpp)
    target_link_libraries(test_ica hala_signal hala_core)
    add_test(NAME ICA COMMAND test_ica)

    add_executable(test_resampling tests/test_resampling.cpp)
    target_link_libraries(test_resampling hala_signal hala_core)
    add_test(NAME Resampling COMMAND test_resampling)
endif()
