# HaLa Thermal Analysis Module
# Document: HaLa-PLAN-17

set(HALA_THERMAL_SOURCES
    material.c
    field.c
    boundary.c
    solver.c
    conduction.c
    coupling.c
    convection.c
    radiation.c
    phase_change.c
)

add_library(hala_thermal STATIC ${HALA_THERMAL_SOURCES})

target_include_directories(hala_thermal PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../core
    ${CMAKE_CURRENT_SOURCE_DIR}/../sparse
    ${CMAKE_CURRENT_SOURCE_DIR}/../cfd
)

target_link_libraries(hala_thermal
    hala_core
    hala_sparse
    hala_cfd
)

if(MSVC)
    target_compile_options(hala_thermal PRIVATE /W4)
else()
    target_compile_options(hala_thermal PRIVATE -Wall -Wextra)
endif()
