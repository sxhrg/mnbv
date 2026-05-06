set(hola_text_sources
    font.h font.cpp
    shaper.h shaper.cpp
    layout.h layout.cpp
    rasterizer.h rasterizer.cpp
    rich_text.h rich_text.cpp
    text_animation.h text_animation.cpp
    text_flow.h text_flow.cpp
    text_template.h text_template.cpp
    path_text.h path_text.cpp
    subtitle.h subtitle.cpp
    engine_bridge.h
    subtitle_bridge.h
    publication_manifest.h publication_manifest.cpp
    publication_model.h publication_model.cpp
    publication_workspace_bridge.h publication_workspace_bridge.cpp
)

add_library(hola_text STATIC
    ${hola_text_sources}
)

target_include_directories(hola_text PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_text PUBLIC
    hola_core
    hola_algo
    hola_effects
    hola_geo
    hola_img
    hola_node
)

target_compile_features(hola_text PUBLIC cxx_std_20)

if(HOLA_BUILD_TESTS)
    add_executable(hola_text_text_flow_smoke
        text_flow_smoke.cpp
    )

    add_executable(hola_text_path_text_smoke
        path_text_smoke.cpp
    )

    add_executable(hola_text_text_template_smoke
        text_template_smoke.cpp
    )

    add_executable(hola_text_text_animation_smoke
        text_animation_smoke.cpp
    )

    add_executable(hola_text_publication_model_smoke
        publication_model_smoke.cpp
    )

    add_executable(hola_text_publication_manifest_smoke
        publication_manifest_smoke.cpp
    )

    add_executable(hola_text_subtitle_smoke
        subtitle_smoke.cpp
    )

    add_executable(hola_text_publication_workspace_bridge_smoke
        publication_workspace_bridge_smoke.cpp
    )

    target_include_directories(hola_text_text_flow_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_include_directories(hola_text_path_text_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_include_directories(hola_text_text_template_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_include_directories(hola_text_text_animation_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_include_directories(hola_text_publication_model_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_include_directories(hola_text_publication_manifest_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_include_directories(hola_text_subtitle_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_include_directories(hola_text_publication_workspace_bridge_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_link_libraries(hola_text_text_flow_smoke PRIVATE
        hola_text
    )

    target_link_libraries(hola_text_path_text_smoke PRIVATE
        hola_text
    )

    target_link_libraries(hola_text_text_template_smoke PRIVATE
        hola_text
    )

    target_link_libraries(hola_text_text_animation_smoke PRIVATE
        hola_text
    )

    target_link_libraries(hola_text_publication_model_smoke PRIVATE
        hola_text
    )

    target_link_libraries(hola_text_publication_manifest_smoke PRIVATE
        hola_text
    )

    target_link_libraries(hola_text_subtitle_smoke PRIVATE
        hola_text
    )

    target_link_libraries(hola_text_publication_workspace_bridge_smoke PRIVATE
        hola_text
    )

    add_test(NAME hola_text_text_flow_smoke COMMAND hola_text_text_flow_smoke)
    add_test(NAME hola_text_path_text_smoke COMMAND hola_text_path_text_smoke)
    add_test(NAME hola_text_text_template_smoke COMMAND hola_text_text_template_smoke)
    add_test(NAME hola_text_text_animation_smoke COMMAND hola_text_text_animation_smoke)
    add_test(NAME hola_text_publication_model_smoke COMMAND hola_text_publication_model_smoke)
    add_test(NAME hola_text_publication_manifest_smoke COMMAND hola_text_publication_manifest_smoke)
    add_test(NAME hola_text_subtitle_smoke COMMAND hola_text_subtitle_smoke)
    add_test(NAME hola_text_publication_workspace_bridge_smoke
        COMMAND hola_text_publication_workspace_bridge_smoke)
endif()
