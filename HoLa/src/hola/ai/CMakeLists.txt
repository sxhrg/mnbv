add_library(hola_ai STATIC
    content_detect.h
    content_detect.cpp
    content_understanding.h
    content_understanding.cpp
    denoise.h
    denoise.cpp
    denoise_bridge.h
    enhance.h
    enhance.cpp
    matting.h
    matting.cpp
    runtime.h
    runtime.cpp
    runtime_workspace.h
    segmentation.h
    segmentation.cpp
    stabilizer_bridge.h
    super_res.h
    super_res.cpp
    video_analysis.h
    video_analysis.cpp
)

target_include_directories(hola_ai PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_ai PUBLIC
    hola_core
    hola_algo
    hola_img
    hola_ml
    hola_node
    hola_effects
)

target_compile_features(hola_ai PUBLIC cxx_std_20)

add_executable(hola_ai_content_understanding_probe
    content_understanding_probe.cpp
)

target_link_libraries(hola_ai_content_understanding_probe PRIVATE
    hola_ai
)

target_compile_features(hola_ai_content_understanding_probe PRIVATE cxx_std_20)
