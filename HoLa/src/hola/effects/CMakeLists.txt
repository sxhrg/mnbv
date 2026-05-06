# hola_effects - 内置效果节点库

add_library(hola_effects STATIC
    approval_governance.h
    approval_governance.cpp
    effects_common.h
    effects_common.cpp
    effects_registry.h
    effects_registry.cpp
    generate_effects.h
    generate_effects.cpp
    color_effects.h
    color_effects.cpp
    blur_effects.h
    blur_effects.cpp
    blend_effects.h
    blend_effects.cpp
    transform_effects.h
    transform_effects.cpp
    keying_effects.h
    keying_effects.cpp
    distortion_effects.h
    distortion_effects.cpp
    transition_effects.h
    transition_effects.cpp
    audio_effects.h
    audio_effects.cpp
    text_engine.h
    text_engine.cpp
    time_effects.h
    time_effects.cpp
    denoise.h
    denoise.cpp
    stabilizer.h
    stabilizer.cpp
    effect_pipeline.h
    effect_pipeline.cpp
    motion_graphics.h
    motion_graphics.cpp
    effect_impl.h
    effect_impl.cpp
)

target_include_directories(hola_effects PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_effects PUBLIC hola_core hola_node hola_algo hola_img hola_colorscience hola_expr)
