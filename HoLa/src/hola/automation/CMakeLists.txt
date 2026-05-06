add_library(hola_automation STATIC
    command.h command.cpp
    macro.h macro.cpp
    task_queue.h task_queue.cpp
    task_runner.h task_runner.cpp
    edit_commands.h edit_commands.cpp
    macro_player.h macro_player.cpp
    batch_template.h batch_template.cpp
    script_api.h script_api.cpp
    script_engine.h script_engine.cpp
)
target_include_directories(hola_automation PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(hola_automation PUBLIC hola_core)
target_compile_features(hola_automation PUBLIC cxx_std_20)

if(HOLA_BUILD_TESTS)
    add_executable(hola_automation_script_engine_smoke
        script_engine_smoke.cpp
    )

    target_include_directories(hola_automation_script_engine_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_link_libraries(hola_automation_script_engine_smoke PRIVATE
        hola_automation
        hola_core
    )

    add_test(NAME hola_automation_script_engine_smoke COMMAND hola_automation_script_engine_smoke)
endif()
