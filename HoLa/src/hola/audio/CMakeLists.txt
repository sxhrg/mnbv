set(hola_audio_sources
    audio_project_model_internal.h
    audio_project_model.h
    audio_project_model.cpp
    audio_format.h
    audio_format.cpp
    audio_render_plan.h
    audio_render_plan.cpp
    audio_transport.h
    audio_transport.cpp
    audio_project_database.h
    audio_project_database.cpp
    routing.h
    routing.cpp
    loudness.h
    loudness.cpp
)

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_session_renderer.h AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_session_renderer.cpp)
    list(APPEND hola_audio_sources
        audio_session_renderer.h
        audio_session_renderer.cpp
    )
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_mixer.h AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_mixer.cpp)
    list(APPEND hola_audio_sources
        audio_mixer.h
        audio_mixer.cpp
    )
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_advanced.h AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_advanced.cpp)
    list(APPEND hola_audio_sources
        audio_advanced.h
        audio_advanced.cpp
    )
endif()

add_library(hola_audio STATIC
    ${hola_audio_sources}
)

target_include_directories(hola_audio PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_audio PUBLIC
    hola_core
    hola_algo
    hola_dsp
)

target_compile_features(hola_audio PUBLIC cxx_std_20)

if(HOLA_BUILD_TESTS)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_format_smoke.cpp)
        add_executable(hola_audio_format_smoke
            audio_format_smoke.cpp
        )

        target_include_directories(hola_audio_format_smoke PRIVATE
            ${CMAKE_SOURCE_DIR}/src
        )

        target_link_libraries(hola_audio_format_smoke PRIVATE
            hola_audio
        )

        add_test(NAME hola_audio_format_smoke COMMAND hola_audio_format_smoke)
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_project_database_smoke.cpp)
        add_executable(hola_audio_project_database_smoke
            audio_project_database_smoke.cpp
        )

        target_include_directories(hola_audio_project_database_smoke PRIVATE
            ${CMAKE_SOURCE_DIR}/src
        )

        target_link_libraries(hola_audio_project_database_smoke PRIVATE
            hola_audio
        )

        add_test(NAME hola_audio_project_database_smoke COMMAND hola_audio_project_database_smoke)
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_export_manifest_file_smoke.cpp)
        add_executable(hola_audio_export_manifest_file_smoke
            audio_export_manifest_file_smoke.cpp
        )

        target_include_directories(hola_audio_export_manifest_file_smoke PRIVATE
            ${CMAKE_SOURCE_DIR}/src
        )

        target_link_libraries(hola_audio_export_manifest_file_smoke PRIVATE
            hola_audio
        )

        add_test(NAME hola_audio_export_manifest_file_smoke COMMAND hola_audio_export_manifest_file_smoke)
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_project_session_update_smoke.cpp)
        add_executable(hola_audio_project_session_update_smoke
            audio_project_session_update_smoke.cpp
        )

        target_include_directories(hola_audio_project_session_update_smoke PRIVATE
            ${CMAKE_SOURCE_DIR}/src
        )

        target_link_libraries(hola_audio_project_session_update_smoke PRIVATE
            hola_audio
        )

        add_test(NAME hola_audio_project_session_update_smoke COMMAND hola_audio_project_session_update_smoke)
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_transport_smoke.cpp)
        add_executable(hola_audio_transport_smoke
            audio_transport_smoke.cpp
        )

        target_include_directories(hola_audio_transport_smoke PRIVATE
            ${CMAKE_SOURCE_DIR}/src
        )

        target_link_libraries(hola_audio_transport_smoke PRIVATE
            hola_audio
        )

        add_test(NAME hola_audio_transport_smoke COMMAND hola_audio_transport_smoke)
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_render_plan_smoke.cpp)
        add_executable(hola_audio_render_plan_smoke
            audio_render_plan_smoke.cpp
        )

        target_include_directories(hola_audio_render_plan_smoke PRIVATE
            ${CMAKE_SOURCE_DIR}/src
        )

        target_link_libraries(hola_audio_render_plan_smoke PRIVATE
            hola_audio
        )

        add_test(NAME hola_audio_render_plan_smoke COMMAND hola_audio_render_plan_smoke)
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_session_renderer.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_session_renderer.cpp AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_session_renderer_smoke.cpp)
        add_executable(hola_audio_session_renderer_smoke
            audio_session_renderer_smoke.cpp
        )

        target_include_directories(hola_audio_session_renderer_smoke PRIVATE
            ${CMAKE_SOURCE_DIR}/src
        )

        target_link_libraries(hola_audio_session_renderer_smoke PRIVATE
            hola_audio
        )

        add_test(NAME hola_audio_session_renderer_smoke COMMAND hola_audio_session_renderer_smoke)
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_mixer.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_mixer.cpp AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_mixer_smoke.cpp)
        add_executable(hola_audio_mixer_smoke
            audio_mixer_smoke.cpp
        )

        target_include_directories(hola_audio_mixer_smoke PRIVATE
            ${CMAKE_SOURCE_DIR}/src
        )

        target_link_libraries(hola_audio_mixer_smoke PRIVATE
            hola_audio
        )

        add_test(NAME hola_audio_mixer_smoke COMMAND hola_audio_mixer_smoke)
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_advanced.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_advanced.cpp AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/audio_advanced_smoke.cpp)
        add_executable(hola_audio_advanced_smoke
            audio_advanced_smoke.cpp
        )

        target_include_directories(hola_audio_advanced_smoke PRIVATE
            ${CMAKE_SOURCE_DIR}/src
        )

        target_link_libraries(hola_audio_advanced_smoke PRIVATE
            hola_audio
        )

        add_test(NAME hola_audio_advanced_smoke COMMAND hola_audio_advanced_smoke)
    endif()
endif()
