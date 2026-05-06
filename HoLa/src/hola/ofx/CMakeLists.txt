# hola_ofx - OpenFX 宿主

add_library(hola_ofx STATIC
    ofx_host.h
    ofx_host.cpp
    plugin_scanner.h
    plugin_scanner.cpp
    plugin_instance.h
    plugin_instance.cpp
    preset_manager.h
    preset_manager.cpp
    effect_bridge.h
    effect_bridge.cpp
)

target_include_directories(hola_ofx PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_ofx PUBLIC hola_core hola_img hola_expr hola_gpu hola_effects)

if(HOLA_WITH_OFX)
    target_compile_definitions(hola_ofx PUBLIC HOLA_WITH_OFX)
endif()
