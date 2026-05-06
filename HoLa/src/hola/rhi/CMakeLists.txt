add_library(hola_rhi STATIC
    render_graph.h render_graph.cpp
    compute.h compute.cpp
    resource_pool.h resource_pool.cpp
    pipeline.h pipeline.cpp
    compositor.h compositor.cpp
    multi_output.h multi_output.cpp
    resource_lifecycle.h resource_lifecycle.cpp
    descriptor.h descriptor.cpp
    pipeline_state.h pipeline_state.cpp
    command_buffer.h command_buffer.cpp
    sync.h sync.cpp
)
target_include_directories(hola_rhi PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(hola_rhi PUBLIC hola_core hola_algo hola_img hola_colorscience)
target_compile_features(hola_rhi PUBLIC cxx_std_20)
