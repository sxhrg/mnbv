set(hola_editing_dir "${CMAKE_SOURCE_DIR}/src/hola/editing")
set(hola_editing_sources)

foreach(source
        subtitle.h
        subtitle.cpp
        audio_waveform.h
        audio_waveform.cpp
        color_pipeline.h
        color_pipeline.cpp
        selection.h
        selection.cpp
        edit_history.h
        edit_history.cpp
        audio_sync.h
        audio_sync.cpp
        ingress_validation.h
        timeline_ingress.h
        timeline_ingress.cpp
        sequence_nesting.h
        sequence_nesting.cpp
        edit_tools.h
        edit_tools.cpp)
    if(EXISTS "${hola_editing_dir}/${source}")
        list(APPEND hola_editing_sources "${hola_editing_dir}/${source}")
    endif()
endforeach()

add_library(hola_editing STATIC ${hola_editing_sources})

target_include_directories(hola_editing PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_editing PUBLIC
    hola_core
    hola_algo
    hola_automation
    hola_dsp
    hola_expr
    hola_geo
    hola_img
    hola_media
    hola_media_fmt
    hola_node
    hola_timeline
)

if(TARGET hola_colorscience)
    target_link_libraries(hola_editing PUBLIC hola_colorscience)
endif()

target_compile_features(hola_editing PUBLIC cxx_std_20)
