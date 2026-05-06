# HaLa CFD Module
# Document: HaLa-PLAN-17

set(HALA_CFD_SOURCES
    mesh.c
    field.c
    boundary.c
    turbulence.c
    solver.c
    navier_stokes.c
    fvm.c
)

add_library(hala_cfd STATIC ${HALA_CFD_SOURCES})

target_include_directories(hala_cfd PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../core
    ${CMAKE_CURRENT_SOURCE_DIR}/../sparse
    ${CMAKE_CURRENT_SOURCE_DIR}/../linalg
)

target_link_libraries(hala_cfd
    hala_core
    hala_sparse
    hala_linalg
)

if(MSVC)
    target_compile_options(hala_cfd PRIVATE /W4)
else()
    target_compile_options(hala_cfd PRIVATE -Wall -Wextra)
endif()
