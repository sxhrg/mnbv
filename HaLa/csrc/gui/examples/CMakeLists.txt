cmake_minimum_required(VERSION 3.15)

# Simple App Example
add_executable(simple_app simple_app.cpp)
target_link_libraries(simple_app PRIVATE hala_gui)

# Drawing App Example
add_executable(drawing_app drawing_app.cpp)
target_link_libraries(drawing_app PRIVATE hala_gui)

# Menu App Example
add_executable(menu_app menu_app.cpp)
target_link_libraries(menu_app PRIVATE hala_gui)

# Set output directory
set_target_properties(simple_app drawing_app menu_app
    PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/examples"
)

# Windows subsystem
if(MSVC)
    set_target_properties(simple_app drawing_app menu_app
        PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
endif()
