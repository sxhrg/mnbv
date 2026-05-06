if(HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD)
    set(hola_animation_sources
        curve_editor.h
        curve_editor.cpp
        document.h
        document.cpp
        keyframe.h
        keyframe.cpp
        production_session.h
        production_session.cpp
    )

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/motion_graphics_bridge.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/motion_graphics_bridge.cpp)
        list(APPEND hola_animation_sources
            motion_graphics_bridge.h
            motion_graphics_bridge.cpp
        )
    endif()
else()
    set(hola_animation_sources
        animator.h
        animator.cpp
        curve_editor.h
        curve_editor.cpp
        document.h
        document.cpp
        keyframe.h
        keyframe.cpp
        preset.h
        preset.cpp
        production_session.h
        production_session.cpp
    )

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/motion_graphics_bridge.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/motion_graphics_bridge.cpp)
        list(APPEND hola_animation_sources
            motion_graphics_bridge.h
            motion_graphics_bridge.cpp
        )
    endif()
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/object_model.h AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/object_model.cpp)
    list(APPEND hola_animation_sources
        object_model.h
        object_model.cpp
        object_model_missing.cpp
    )

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/object_model_io.cpp)
        list(APPEND hola_animation_sources
            object_model_io.cpp
        )
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/object_model_runtime.cpp)
        list(APPEND hola_animation_sources
            object_model_runtime.cpp
        )
    endif()
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/production_runtime.h AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/production_runtime.cpp)
    list(APPEND hola_animation_sources
        production_runtime.h
        production_runtime.cpp
    )
endif()

add_library(hola_animation STATIC
    ${hola_animation_sources}
)

target_include_directories(hola_animation PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_animation PUBLIC
    hola_core
    hola_expr
    hola_node
    hola_timeline
    hola_effects
)

target_compile_features(hola_animation PUBLIC cxx_std_20)

if(HOLA_BUILD_TESTS)
    if(HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/keyframe_binding_smoke.cpp AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/keyframe.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/document.h)
        add_executable(hola_animation_keyframe_binding_smoke
            keyframe_binding_smoke.cpp
        )
        target_link_libraries(hola_animation_keyframe_binding_smoke PRIVATE hola_animation)
        add_test(NAME hola_animation_keyframe_binding_smoke
                 COMMAND hola_animation_keyframe_binding_smoke)
    endif()

    if(HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/animation_production_session_smoke.cpp AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/production_session.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/production_session.cpp)
        add_executable(hola_animation_production_session_smoke
            animation_production_session_smoke.cpp
        )
        target_link_libraries(hola_animation_production_session_smoke PRIVATE
            hola_animation
            hola_app
        )
        add_test(NAME hola_animation_production_session_smoke
                 COMMAND hola_animation_production_session_smoke)
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/object_model_smoke.cpp AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/object_model.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/object_model.cpp)
        add_executable(hola_animation_object_model_smoke
            object_model_smoke.cpp
        )
        target_link_libraries(hola_animation_object_model_smoke PRIVATE hola_animation)
        add_test(NAME hola_animation_object_model_smoke COMMAND hola_animation_object_model_smoke)
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/object_model_types_smoke.cpp AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/object_model.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/object_model_runtime.cpp)
        add_executable(hola_animation_object_model_types_smoke
            object_model_types_smoke.cpp
        )
        target_link_libraries(hola_animation_object_model_types_smoke PRIVATE hola_animation)
        add_test(NAME hola_animation_object_model_types_smoke
                 COMMAND hola_animation_object_model_types_smoke)
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/production_types_smoke.cpp AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/production_session.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/production_runtime.cpp)
        add_executable(hola_animation_production_types_smoke
            production_types_smoke.cpp
        )
        target_link_libraries(hola_animation_production_types_smoke PRIVATE hola_animation)
        add_test(NAME hola_animation_production_types_smoke
                 COMMAND hola_animation_production_types_smoke)
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/motion_graphics_bridge_smoke.cpp AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/motion_graphics_bridge.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/motion_graphics_bridge.cpp)
        add_executable(hola_animation_motion_graphics_bridge_smoke
            motion_graphics_bridge_smoke.cpp
        )
        target_link_libraries(hola_animation_motion_graphics_bridge_smoke PRIVATE hola_animation)
        add_test(NAME hola_animation_motion_graphics_bridge_smoke
                 COMMAND hola_animation_motion_graphics_bridge_smoke)
    endif()

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/motion_graphics_production_session_smoke.cpp AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/motion_graphics_bridge.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/production_session.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/production_session.cpp)
        add_executable(hola_animation_motion_graphics_production_session_smoke
            motion_graphics_production_session_smoke.cpp
        )
        target_link_libraries(hola_animation_motion_graphics_production_session_smoke PRIVATE
            hola_animation
        )
        add_test(NAME hola_animation_motion_graphics_production_session_smoke
                 COMMAND hola_animation_motion_graphics_production_session_smoke)
    endif()
endif()
