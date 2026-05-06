# hola_render - 渲染管线

add_library(hola_render STATIC
    device_backend_capability.h
    device_backend_capability.cpp
    device_backend_system.h
    device_backend_system.cpp
    device_backend_document.h
    device_backend_document.cpp
    device_backend_document_ext.cpp
    device_backend_document_io.cpp
    device_backend_workspace.h
    device_backend_workspace.cpp
    device_backend_production.h
    device_backend_production.cpp
    device_backend_catalog.h
    device_backend_catalog.cpp
    device_backend_session.h
    device_backend_session.cpp
    scene3d_backend_bridge.h
    render_ticket.h
    render_ticket.cpp
    render_cache.h
    render_cache.cpp
    render_manager.h
    render_manager.cpp
    cpu_renderer.h
    cpu_renderer.cpp
    render_engine.h
    render_engine.cpp
    preview_renderer.h
    preview_renderer.cpp
    export_renderer.h
    export_renderer.cpp
)

target_include_directories(hola_render PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(hola_render PUBLIC
    hola_core
    hola_node
    hola_gpu
    hola_media
    hola_img
    hola_colorscience
    hola_rhi
    hola_automation
    hola_security
)
