# hola_color - 色彩管理

add_library(hola_color STATIC
    color_manager.h
    color_manager.cpp
    color_grading.h
    color_grading.cpp
    scopes.h
    scopes.cpp
    lut_manager.h
    lut_manager.cpp
    hdr_pipeline.h
    hdr_pipeline.cpp
    grading_engine.h
    grading_engine.cpp
    scope_renderer.h
    scope_renderer.cpp
    working_color_pipeline.h
    working_color_capability.h
    working_color_workflow.h
    working_color_workspace.h
    working_color_production.h
    color_space_registry.h
    color_space_registry.cpp
    aces_transform.h
    aces_transform.cpp
    color_match.h
    color_match.cpp
)

target_include_directories(hola_color PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_color PUBLIC hola_core hola_gpu hola_algo hola_img hola_node hola_automation)

if(HOLA_WITH_OCIO)
    target_compile_definitions(hola_color PUBLIC HOLA_WITH_OCIO)
    # find_package(OpenColorIO REQUIRED)
    # target_link_libraries(hola_color PUBLIC OpenColorIO::OpenColorIO)
endif()
