# hola_node - node graph system

if(HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD)
    set(hola_node_sources
        object_model.h
        object_model.cpp
    )
else()
    set(hola_node_sources
        object_model.h
        object_model.cpp
        node.h
        node.cpp
        traverser.h
        traverser.cpp
        graph.h
        graph.cpp
        node_registry.h
        node_registry.cpp
        node_serializer.h
        node_serializer.cpp
        node_evaluator.h
        node_evaluator.cpp
        node_clipboard.h
        node_clipboard.cpp
        node_presets.h
        node_presets.cpp
    )

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/graph_document.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/graph_document.cpp)
        list(APPEND hola_node_sources
            graph_document.h
            graph_document.cpp
        )
    endif()
endif()

add_library(hola_node STATIC
    ${hola_node_sources}
)

target_include_directories(hola_node PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_node PUBLIC
    hola_core
    hola_expr
)

if(NOT HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD)
    target_link_libraries(hola_node PUBLIC
        hola_img
    )
endif()

if(HOLA_BUILD_TESTS AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/object_model_smoke.cpp AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/object_model.h AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/object_model.cpp)
    add_executable(hola_node_object_model_smoke
        object_model_smoke.cpp
    )

    target_include_directories(hola_node_object_model_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_link_libraries(hola_node_object_model_smoke PRIVATE
        hola_node
    )

    add_test(NAME hola_node_object_model_smoke COMMAND hola_node_object_model_smoke)
endif()

if(HOLA_BUILD_TESTS AND NOT HOLA_DIRECTION09_OBJECT_MODEL_VERIFY_BUILD)
    add_executable(hola_node_connection_smoke
        node_connection_smoke.cpp
    )

    target_include_directories(hola_node_connection_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_link_libraries(hola_node_connection_smoke PRIVATE
        hola_node
    )

    add_test(NAME hola_node_connection_smoke COMMAND hola_node_connection_smoke)

    add_executable(hola_node_runtime_smoke
        node_runtime_smoke.cpp
    )

    target_include_directories(hola_node_runtime_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_link_libraries(hola_node_runtime_smoke PRIVATE
        hola_node
    )

    add_test(NAME hola_node_runtime_smoke COMMAND hola_node_runtime_smoke)

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/graph_document_smoke.cpp AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/graph_document.h AND
       EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/graph_document.cpp)
        add_executable(hola_graph_document_smoke
            graph_document_smoke.cpp
        )

        target_include_directories(hola_graph_document_smoke PRIVATE
            ${CMAKE_SOURCE_DIR}/src
        )

        target_link_libraries(hola_graph_document_smoke PRIVATE
            hola_node
        )

        add_test(NAME hola_graph_document_smoke COMMAND hola_graph_document_smoke)
    endif()
endif()
