set(hola_compositing_sources
    composition_asset.h
    composition_asset.cpp
    shot_container.h
    shot_container.cpp
    compositing_project_database.h
    compositing_project_database.cpp
    compositing_object_model.h
    compositing_object_model.cpp
    compositor.h
    compositor.cpp
    tracker_engine.h
    tracker_engine.cpp
    renderer_3d.h
    renderer_3d.cpp
    layer_stack.h
    layer_stack.cpp
)

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/planar_tracker.h AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/planar_tracker.cpp)
    list(APPEND hola_compositing_sources
        planar_tracker.h
        planar_tracker.cpp
    )
endif()

add_library(hola_compositing STATIC
    ${hola_compositing_sources}
)

target_include_directories(hola_compositing PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_compositing PUBLIC
    hola_core
    hola_algo
    hola_node
    hola_effects
    hola_img
)

target_compile_features(hola_compositing PUBLIC cxx_std_20)

if(HOLA_BUILD_TESTS)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/compositing_object_model_smoke.cpp)
        add_executable(hola_compositing_object_model_smoke
            compositing_object_model_smoke.cpp
        )

        target_include_directories(hola_compositing_object_model_smoke PRIVATE
            ${CMAKE_SOURCE_DIR}/src
        )

        target_link_libraries(hola_compositing_object_model_smoke PRIVATE
            hola_compositing
        )

        add_test(NAME hola_compositing_object_model_smoke COMMAND hola_compositing_object_model_smoke)
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/planar_tracker.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/planar_tracker.cpp AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/planar_tracker_smoke.cpp)
        add_executable(hola_planar_tracker_smoke
            planar_tracker_smoke.cpp
        )

        target_include_directories(hola_planar_tracker_smoke PRIVATE
            ${CMAKE_SOURCE_DIR}/src
        )

        target_link_libraries(hola_planar_tracker_smoke PRIVATE
            hola_compositing
        )

        add_test(NAME hola_planar_tracker_smoke COMMAND hola_planar_tracker_smoke)
    endif()
endif()
