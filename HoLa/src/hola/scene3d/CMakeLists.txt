set(hola_scene3d_sources
    scene.h
    renderer_bridge.h
    renderer_bridge.cpp
    scene_graph.h
    scene_graph.cpp
    camera.h
    camera.cpp
    light.h
    light.cpp
    mesh.h
    mesh.cpp
    renderer3d.h
    renderer3d.cpp
    scene_serializer.h
    scene_serializer.cpp
    material_lib.h
    material_lib.cpp
    particles.h
    particles.cpp
    device_backend_production.h
)

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/device_backend_production.cpp)
    list(APPEND hola_scene3d_sources device_backend_production.cpp)
endif()

add_library(hola_scene3d STATIC
    ${hola_scene3d_sources}
)

target_include_directories(hola_scene3d PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(hola_scene3d PUBLIC hola_core hola_algo hola_img hola_compositing hola_render)
target_compile_features(hola_scene3d PUBLIC cxx_std_20)
