cmake_minimum_required(VERSION 3.15)

project(HaLaGUI LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# GUI Framework sources
set(GUI_SOURCES
    window.cpp
    renderer.cpp
    widgets.cpp
    layout.cpp
    event.cpp
    theme.cpp
    application.cpp
    dialog.cpp
    menu.cpp
    clipboard.cpp
)

set(GUI_HEADERS
    window.hpp
    renderer.hpp
    widgets.hpp
    layout.hpp
    event.hpp
    theme.hpp
    application.hpp
    dialog.hpp
    menu.hpp
    clipboard.hpp
    gui.hpp
)

# Create GUI library
add_library(hala_gui STATIC ${GUI_SOURCES} ${GUI_HEADERS})

target_include_directories(hala_gui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# Link Windows libraries
target_link_libraries(hala_gui PUBLIC
    d2d1
    dwrite
    windowscodecs
    shcore
    comctl32
    comdlg32
    shell32
    ole32
)

# Compiler options
if(MSVC)
    target_compile_options(hala_gui PRIVATE /W4 /WX-)
    target_compile_definitions(hala_gui PRIVATE
        _UNICODE
        UNICODE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
    )
else()
    target_compile_options(hala_gui PRIVATE -Wall -Wextra)
endif()

# Example application (optional)
option(BUILD_GUI_EXAMPLES "Build GUI examples" ON)

if(BUILD_GUI_EXAMPLES)
    add_subdirectory(examples)
endif()
