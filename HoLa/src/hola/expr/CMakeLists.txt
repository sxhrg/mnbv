if(HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD)
    add_library(hola_expr STATIC
        parameter.h parameter.cpp
        expression.h expression.cpp
        dependency.h dependency.cpp
        runtime.h runtime.cpp
        runtime_types.cpp
        runtime_report.h runtime_report.cpp
    )
else()
    add_library(hola_expr STATIC
        parameter.h parameter.cpp
        expression.h expression.cpp
        dependency.h dependency.cpp
        runtime.h runtime.cpp
        runtime_types.cpp
        runtime_report.h runtime_report.cpp
        presets.h presets.cpp
        debugger.h debugger.cpp
        editor_model.h editor_model.cpp
        node_schema.h node_schema.cpp
        eval_scheduler.h eval_scheduler.cpp
        asset_binding.h asset_binding.cpp
    )
endif()
target_include_directories(hola_expr PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(hola_expr PUBLIC hola_core hola_algo)
target_compile_features(hola_expr PUBLIC cxx_std_20)

if(HOLA_BUILD_TESTS)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/runtime_types_smoke.cpp AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/runtime.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/runtime_report.h)
        add_executable(hola_expr_runtime_types_smoke
            runtime_types_smoke.cpp
        )
        target_link_libraries(hola_expr_runtime_types_smoke PRIVATE hola_expr)
        add_test(NAME hola_expr_runtime_types_smoke
                 COMMAND hola_expr_runtime_types_smoke)
    endif()
endif()
