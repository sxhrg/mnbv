add_library(hola_ui STATIC
    dialogs.h
    dialogs.cpp
    glfw_window.h
    glfw_window.cpp
    menu.h
    menu.cpp
    ui_framework.h
    ui_framework.cpp
    ui_panels.h
    ui_panels.cpp
    workbench.h
    workbench.cpp
    workbench_automation.h
    workbench_automation.cpp
    workbench_batch_catalog.h
    workbench_batch_catalog.cpp
    workbench_bridge.h
    workbench_bridge.cpp
    workbench_collaboration.h
    workbench_collaboration.cpp
    workbench_control_plane.h
    workbench_control_plane.cpp
    workbench_manifest.h
    workbench_manifest.cpp
    workbench_report.h
    workbench_report.cpp
    workbench_script_api.h
    workbench_script_api.cpp
    workbench_session.h
    workbench_session.cpp
    ${CMAKE_SOURCE_DIR}/src/hola/vis/result_card.h
    ${CMAKE_SOURCE_DIR}/src/hola/vis/result_card.cpp
)

target_include_directories(hola_ui PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_ui PUBLIC
    hola_automation
    hola_core
    hola_gpu
    hola_img
    hola_node
)

target_link_libraries(hola_ui PRIVATE
    glfw
    imgui_lib
)

target_compile_features(hola_ui PUBLIC cxx_std_20)

if(HOLA_BUILD_TESTS)
    add_executable(hola_workbench_control_plane_script_api_smoke
        workbench_control_plane_script_api_smoke.cpp
    )

    target_link_libraries(hola_workbench_control_plane_script_api_smoke PRIVATE
        hola_ui
    )

    add_test(
        NAME hola_workbench_control_plane_script_api_smoke
        COMMAND hola_workbench_control_plane_script_api_smoke
    )

    add_executable(hola_workbench_recovery_governance_smoke
        workbench_recovery_governance_smoke.cpp
    )

    target_link_libraries(hola_workbench_recovery_governance_smoke PRIVATE
        hola_ui
    )

    add_test(
        NAME hola_workbench_recovery_governance_smoke
        COMMAND hola_workbench_recovery_governance_smoke
    )

    add_executable(hola_workbench_session_recovery_cycle_smoke
        workbench_session_recovery_cycle_smoke.cpp
    )

    target_link_libraries(hola_workbench_session_recovery_cycle_smoke PRIVATE
        hola_ui
    )

    add_test(
        NAME hola_workbench_session_recovery_cycle_smoke
        COMMAND hola_workbench_session_recovery_cycle_smoke
    )

    add_executable(hola_workbench_scene_switch_runtime_smoke
        workbench_scene_switch_runtime_smoke.cpp
    )

    target_link_libraries(hola_workbench_scene_switch_runtime_smoke PRIVATE
        hola_ui
    )

    add_test(
        NAME hola_workbench_scene_switch_runtime_smoke
        COMMAND hola_workbench_scene_switch_runtime_smoke
    )

    add_executable(hola_workbench_manifest_non_destructive_smoke
        workbench_manifest_non_destructive_smoke.cpp
    )

    target_link_libraries(hola_workbench_manifest_non_destructive_smoke PRIVATE
        hola_ui
    )

    add_test(
        NAME hola_workbench_manifest_non_destructive_smoke
        COMMAND hola_workbench_manifest_non_destructive_smoke
    )

    add_executable(hola_workbench_collaboration_workspace_governance_smoke
        workbench_collaboration_workspace_governance_smoke.cpp
    )

    target_link_libraries(hola_workbench_collaboration_workspace_governance_smoke PRIVATE
        hola_ui
    )

    add_test(
        NAME hola_workbench_collaboration_workspace_governance_smoke
        COMMAND hola_workbench_collaboration_workspace_governance_smoke
    )

    add_executable(hola_workbench_script_api_batch_runtime_smoke
        workbench_script_api_batch_runtime_smoke.cpp
    )

    target_link_libraries(hola_workbench_script_api_batch_runtime_smoke PRIVATE
        hola_ui
    )

    add_test(
        NAME hola_workbench_script_api_batch_runtime_smoke
        COMMAND hola_workbench_script_api_batch_runtime_smoke
    )

    add_executable(hola_workbench_surface_registration_atomic_smoke
        workbench_surface_registration_atomic_smoke.cpp
    )

    target_link_libraries(hola_workbench_surface_registration_atomic_smoke PRIVATE
        hola_ui
    )

    add_test(
        NAME hola_workbench_surface_registration_atomic_smoke
        COMMAND hola_workbench_surface_registration_atomic_smoke
    )
endif()
