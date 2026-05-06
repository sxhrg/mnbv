# hola_workflow - 专业工作流（协作/套底/交换格式/脚本桥接/审计/事件）

add_library(hola_workflow STATIC
    collaboration.h
    collaboration.cpp
    conform.h
    conform.cpp
    edl_parser.h
    edl_parser.cpp
    xml_exchange.h
    xml_exchange.cpp
    scene_detect.h
    scene_detect.cpp
    relink.h
    relink.cpp
    script_bridge.h
    script_bridge.cpp
    audit_trail.h
    audit_trail.cpp
    event_bus.h
    event_bus.cpp
)

target_include_directories(hola_workflow PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_workflow PUBLIC hola_core hola_img hola_timeline)
