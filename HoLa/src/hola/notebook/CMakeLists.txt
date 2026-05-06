add_library(hola_notebook STATIC
    cell.h
    cell.cpp
    recovery_record.h
    recovery_record.cpp
    variable_snapshot.h
    variable_snapshot.cpp
    notebook_session.h
    notebook_session.cpp
    notebook_session_bridge.h
    notebook_session_bridge.cpp
)

target_include_directories(hola_notebook PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(hola_notebook PUBLIC hola_core)
target_compile_features(hola_notebook PUBLIC cxx_std_20)
