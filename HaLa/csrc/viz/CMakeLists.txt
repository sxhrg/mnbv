# HaLa Visualization and Rendering Engine
# 可视化与渲染引擎

cmake_minimum_required(VERSION 3.15)

project(hala_viz C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)

# 源文件
set(VIZ_SOURCES
    viz_core.c
    2d/viz_2d.c
    3d/viz_3d.c
    render/viz_render.c
    interact/viz_interact.c
)

# 头文件
set(VIZ_HEADERS
    viz_core.h
    2d/viz_2d.h
    3d/viz_3d.h
    render/viz_render.h
    interact/viz_interact.h
)

# 创建静态库
add_library(hala_viz STATIC ${VIZ_SOURCES})

# 包含目录
target_include_directories(hala_viz PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# Windows平台特定设置
if(WIN32)
    # Direct3D/Direct2D支持
    target_compile_definitions(hala_viz PRIVATE
        HALA_VIZ_D3D11_SUPPORT
        HALA_VIZ_D2D_SUPPORT
    )

    # 链接Windows图形库
    target_link_libraries(hala_viz PRIVATE
        d3d11
        d2d1
        dwrite
        dxgi
    )
endif()

# OpenGL回退支持
option(HALA_VIZ_OPENGL_SUPPORT "Enable OpenGL backend" ON)
if(HALA_VIZ_OPENGL_SUPPORT)
    find_package(OpenGL)
    if(OPENGL_FOUND)
        target_compile_definitions(hala_viz PRIVATE HALA_VIZ_OPENGL_SUPPORT)
        target_link_libraries(hala_viz PRIVATE OpenGL::GL)
    endif()
endif()

# 优化选项
if(MSVC)
    target_compile_options(hala_viz PRIVATE
        /W4
        /O2
        /arch:AVX2
    )
else()
    target_compile_options(hala_viz PRIVATE
        -Wall
        -Wextra
        -O3
        -march=native
    )
endif()

# 安装
install(TARGETS hala_viz
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES ${VIZ_HEADERS}
    DESTINATION include/hala/viz
)
