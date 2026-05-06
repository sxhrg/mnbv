# hola_media - media ingest, monitoring, transcoding, and caching

set(hola_media_sources)

foreach(source
        media_io.h
        media_io.cpp
        asset_relink.h
        asset_relink.cpp
        asset_monitor.h
        asset_monitor.cpp
        card_ingest.h
        card_ingest.cpp
        ingest_session.h
        ingest_session.cpp
        ingest_discovery.h
        ingest_discovery.cpp
        ingest_recovery.h
        ingest_recovery.cpp
        ingest_workflow.h
        ingest_workflow.cpp
        ingest_queue_runner.h
        ingest_queue_runner.cpp
        proxy_transcode.h
        proxy_transcode.cpp
        media_cache.h
        media_cache.cpp
        test_pattern_decoder.h
        test_pattern_decoder.cpp)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${source}")
        list(APPEND hola_media_sources "${CMAKE_CURRENT_SOURCE_DIR}/${source}")
    endif()
endforeach()

if(HOLA_WITH_FFMPEG)
    foreach(source
            ffmpeg_decoder.h
            ffmpeg_decoder.cpp
            ffmpeg_encoder.h
            ffmpeg_encoder.cpp)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${source}")
            list(APPEND hola_media_sources "${CMAKE_CURRENT_SOURCE_DIR}/${source}")
        endif()
    endforeach()
endif()

add_library(hola_media STATIC
    ${hola_media_sources}
)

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

if(HOLA_BUILD_TESTS)
    foreach(smoke_source
            asset_monitor_smoke.cpp
            asset_relink_smoke.cpp
            card_ingest_smoke.cpp
            ingest_discovery_smoke.cpp
            ingest_session_smoke.cpp
            ingest_workflow_smoke.cpp
            media_cache_smoke.cpp
            proxy_transcode_smoke.cpp)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${smoke_source}")
            get_filename_component(smoke_name "${smoke_source}" NAME_WE)
            set(target_name "hola_media_${smoke_name}")

            add_executable(${target_name}
                "${CMAKE_CURRENT_SOURCE_DIR}/${smoke_source}"
            )

            target_include_directories(${target_name} PRIVATE
                ${CMAKE_SOURCE_DIR}/src
            )

            target_link_libraries(${target_name} PRIVATE
                hola_media
            )

            add_test(NAME ${target_name} COMMAND ${target_name})
        endif()
    endforeach()
endif()
