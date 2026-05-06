add_library(hola_colorscience STATIC
    convert.h
    convert.cpp
    display.h
    display.cpp
    effects_bridge.h
    gamut.h
    gamut.cpp
    gamut_map.h
    gamut_map.cpp
    grading.h
    grading.cpp
    icc.h
    icc.cpp
    lut.h
    lut.cpp
    pipeline_bridge.h
    pipeline_bridge.cpp
    tonemap.h
    tonemap.cpp
    transfer.h
    transfer.cpp
    working_color_capability.h
    working_color_capability.cpp
    working_color_pipeline.h
    working_color_pipeline.cpp
    working_color_production.h
    working_color_production.cpp
    working_color_workflow.h
    working_color_workflow.cpp
    working_color_workspace.h
    working_color_workspace.cpp
)

target_include_directories(hola_colorscience PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_colorscience PUBLIC
    hola_core
    hola_algo
    hola_img
    hola_node
    hola_automation
)

# The top-level project currently adds color/render/rhi before colorscience.
# Re-attach those dependencies here once the concrete colorscience target exists.
foreach(hola_colorscience_consumer IN ITEMS hola_color hola_render hola_rhi)
    if(TARGET ${hola_colorscience_consumer})
        target_link_libraries(${hola_colorscience_consumer} PUBLIC hola_colorscience)
    endif()
endforeach()
