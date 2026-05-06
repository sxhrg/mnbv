set(hola_media_dir "${CMAKE_SOURCE_DIR}/src/hola/media")
set(hola_media_sources)

foreach(source
        media_io.h
        media_io.cpp
        asset_relink.h
        asset_relink.cpp
        card_ingest.h
        card_ingest.cpp
        ingest_session.h
        ingest_session.cpp
        ingest_discovery.h
        ingest_discovery.cpp
        ingest_workflow.h
        ingest_workflow.cpp
        proxy_transcode.h
        proxy_transcode.cpp
        media_cache.h
        media_cache.cpp
        test_pattern_decoder.h
        test_pattern_decoder.cpp)
    if(EXISTS "${hola_media_dir}/${source}")
        list(APPEND hola_media_sources "${hola_media_dir}/${source}")
    endif()
endforeach()

if(HOLA_WITH_FFMPEG)
    foreach(source
            ffmpeg_decoder.h
            ffmpeg_decoder.cpp
            ffmpeg_encoder.h
            ffmpeg_encoder.cpp)
        if(EXISTS "${hola_media_dir}/${source}")
            list(APPEND hola_media_sources "${hola_media_dir}/${source}")
        endif()
    endforeach()
endif()

add_library(hola_media STATIC ${hola_media_sources})

target_include_directories(hola_media PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_media PUBLIC
    hola_core
    hola_img
    hola_media_fmt
)

if(HOLA_WITH_FFMPEG)
    target_compile_definitions(hola_media PUBLIC HOLA_WITH_FFMPEG)
endif()

target_compile_features(hola_media PUBLIC cxx_std_20)
