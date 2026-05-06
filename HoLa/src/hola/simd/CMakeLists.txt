add_library(hola_simd STATIC
    cpu_info.h cpu_info.cpp
    cpu_detect.h cpu_detect.cpp
    dispatch.h dispatch.cpp
    batch_ops.h batch_ops.cpp
    img_kernels.h img_kernels.cpp
    dsp_kernels.h dsp_kernels.cpp
    image_ops.h image_ops.cpp
    audio_ops.h audio_ops.cpp
    math_ops.h math_ops.cpp
    color_ops.h color_ops.cpp
    simd_vec.h
    kernel_tuner.h kernel_tuner.cpp
)

target_include_directories(hola_simd PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(hola_simd PUBLIC hola_core)
target_compile_features(hola_simd PUBLIC cxx_std_20)

# Enable SIMD flags based on platform
if(MSVC)
    # MSVC enables SSE2 by default for x64
    target_compile_options(hola_simd PRIVATE /arch:AVX2)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(hola_simd PRIVATE -mavx2 -mfma)
endif()
