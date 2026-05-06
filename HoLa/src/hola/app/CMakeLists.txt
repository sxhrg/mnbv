if(HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD)
    set(hola_app_sources
        workspace_restore.h
        workspace_restore.cpp
    )
else()
    set(hola_app_sources
        app_config.h
        application.h
        application.cpp
        forwarded_launch_contract.h
        forwarded_launch_contract.cpp
        launch_options.h
        launch_options.cpp
        session_runtime.h
        session_runtime.cpp
        workspace_restore.h
        workspace_restore.cpp
        media_pool.h
        media_pool.cpp
        project_manager.h
        project_manager.cpp
        shortcut.h
        shortcut.cpp
        undo_manager.h
        undo_manager.cpp
    )
endif()

if(NOT HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/plugin_catalog.h AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/plugin_catalog.cpp)
    list(APPEND hola_app_sources
        plugin_catalog.h
        plugin_catalog.cpp
    )
endif()

add_library(hola_app STATIC
    ${hola_app_sources}
)

target_include_directories(hola_app PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

if(HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD)
    target_link_libraries(hola_app PUBLIC
        hola_core
        hola_notebook
        hola_ide
        hola_animation
    )
else()
    target_link_libraries(hola_app PUBLIC
        hola_core
        hola_node
        hola_gpu
        hola_media
        hola_render
        hola_color
        hola_ofx
        hola_timeline
        hola_ui
        hola_automation
        hola_diag
        hola_security
        hola_notebook
        hola_ide
        hola_animation
    )
endif()

target_compile_features(hola_app PUBLIC cxx_std_20)

if(HOLA_BUILD_TESTS AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/workspace_restore_smoke.cpp)
    add_executable(hola_app_workspace_restore_smoke
        workspace_restore_smoke.cpp
    )
    target_link_libraries(hola_app_workspace_restore_smoke PRIVATE hola_app)
    add_test(NAME hola_app_workspace_restore_smoke
             COMMAND hola_app_workspace_restore_smoke)
endif()

if(HOLA_BUILD_TESTS AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/application_launch_smoke.cpp)
    add_executable(hola_app_application_launch_smoke
        application_launch_smoke.cpp
    )
    target_link_libraries(hola_app_application_launch_smoke PRIVATE hola_app)
    add_test(NAME hola_app_application_launch_smoke
             COMMAND hola_app_application_launch_smoke)
endif()

if(NOT HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD)
    add_executable(hola
        main.cpp
    )

    target_link_libraries(hola PRIVATE
        hola_app
    )

    if(WIN32)
        set_target_properties(hola PROPERTIES
            WIN32_EXECUTABLE $<CONFIG:Release>
        )
    endif()
endif()
