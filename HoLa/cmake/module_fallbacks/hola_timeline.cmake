set(hola_timeline_dir "${CMAKE_SOURCE_DIR}/src/hola/timeline")
set(hola_timeline_sources)

foreach(source
        timeline.h
        timeline.cpp
        timebase.h
        timebase.cpp
        sequence.h
        sequence.cpp
        sequence_governance.h
        sequence_governance.cpp
        sequence_nesting.h
        sequence_nesting.cpp
        collection_ingress.h
        collection_ingress.cpp
        markers.h
        markers.cpp
        multicam.h
        multicam.cpp
        clip_ops.h
        clip_ops.cpp
        playback.h
        playback.cpp
        export_pipeline.h
        export_pipeline.cpp
        asset_ingest.h
        asset_ingest.cpp)
    if(EXISTS "${hola_timeline_dir}/${source}")
        list(APPEND hola_timeline_sources "${hola_timeline_dir}/${source}")
    endif()
endforeach()

add_library(hola_timeline STATIC ${hola_timeline_sources})

target_include_directories(hola_timeline PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_timeline PUBLIC
    hola_core
    hola_algo
    hola_expr
    hola_geo
    hola_img
    hola_media
    hola_node
)

target_compile_features(hola_timeline PUBLIC cxx_std_20)
