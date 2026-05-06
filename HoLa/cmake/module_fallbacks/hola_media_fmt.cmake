set(hola_media_fmt_dir "${CMAKE_SOURCE_DIR}/src/hola/media_fmt")
set(hola_media_fmt_sources)

foreach(source
        format_detect.h
        format_detect.cpp
        image_sequence.h
        image_sequence.cpp
        exif.h
        exif.cpp
        thumbnail.h
        thumbnail.cpp
        batch_probe.h
        batch_probe.cpp
        sha256.h
        volume_layout.h
        media_cache.h
        media_cache.cpp
        metadata.h
        metadata.cpp)
    if(EXISTS "${hola_media_fmt_dir}/${source}")
        list(APPEND hola_media_fmt_sources "${hola_media_fmt_dir}/${source}")
    endif()
endforeach()

add_library(hola_media_fmt STATIC ${hola_media_fmt_sources})

target_include_directories(hola_media_fmt PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_media_fmt PUBLIC
    hola_core
    hola_algo
    hola_geo
    hola_img
)

target_compile_features(hola_media_fmt PUBLIC cxx_std_20)

if(HOLA_BUILD_TESTS AND EXISTS "${hola_media_fmt_dir}/metadata_smoke.cpp")
    add_executable(hola_media_fmt_metadata_smoke
        "${hola_media_fmt_dir}/metadata_smoke.cpp"
    )

    target_include_directories(hola_media_fmt_metadata_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_link_libraries(hola_media_fmt_metadata_smoke PRIVATE
        hola_media_fmt
    )

    add_test(NAME hola_media_fmt_metadata_smoke COMMAND hola_media_fmt_metadata_smoke)
endif()
