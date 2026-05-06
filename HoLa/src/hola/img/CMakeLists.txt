add_library(hola_img STATIC
    document.h document.cpp
    document_workspace_bridge.h document_workspace_bridge.cpp
    resolution.h resolution.cpp
    pixel.h pixel.cpp
    pixel_format.h pixel_format.cpp
    image.h image.cpp
    convert.h convert.cpp
    sampling.h sampling.cpp
    resize.h resize.cpp
    blend.h blend.cpp
    blend_mode.h blend_mode.cpp
    filter.h filter.cpp
    adjust.h adjust.cpp
    io.h io.cpp
    layer.h layer.cpp
    brush.h brush.cpp
    selection.h selection.cpp
    inpaint.h inpaint.cpp
)
target_include_directories(hola_img PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(hola_img PUBLIC hola_core hola_algo hola_geo)
target_compile_features(hola_img PUBLIC cxx_std_20)
