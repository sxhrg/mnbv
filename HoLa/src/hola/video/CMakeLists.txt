add_library(hola_video STATIC
    frame.h frame.cpp
    retime.h retime.cpp
    motion.h motion.cpp
    stabilize.h stabilize.cpp
    optical_flow.h optical_flow.cpp
    frame_interp.h frame_interp.cpp
    frame_cache.h frame_cache.cpp
    effect_chain.h effect_chain.cpp
    timeline_renderer.h timeline_renderer.cpp
)
target_include_directories(hola_video PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(hola_video PUBLIC hola_core hola_algo hola_img hola_effects hola_timeline hola_rhi)
target_compile_features(hola_video PUBLIC cxx_std_20)
