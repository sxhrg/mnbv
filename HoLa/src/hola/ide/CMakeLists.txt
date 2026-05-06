set(hola_ide_sources
    document_model.h
    document_model.cpp
    dirty_tracker.h
    dirty_tracker.cpp
    save_audit.h
    rich_document.h
    rich_document.cpp
    command_palette.h
    command_palette.cpp
    debugger.h
    debugger.cpp
)

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/save_audit.cpp)
    list(APPEND hola_ide_sources
        save_audit.cpp
    )
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/editor.h)
    list(APPEND hola_ide_sources
        editor.h
    )

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/editor.cpp)
        list(APPEND hola_ide_sources
            editor.cpp
        )
    endif()
endif()

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/editor.h AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/editor_session_bridge.h AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/editor_session_bridge.cpp)
    list(APPEND hola_ide_sources
        editor_session_bridge.h
        editor_session_bridge.cpp
    )
endif()

add_library(hola_ide STATIC
    ${hola_ide_sources}
)

target_include_directories(hola_ide PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_ide PUBLIC
    hola_core
)

target_compile_features(hola_ide PUBLIC cxx_std_20)
