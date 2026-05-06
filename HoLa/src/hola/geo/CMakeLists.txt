set(hola_geo_sources
    path.h path.cpp
    layout_region.h layout_region.cpp
    curve.h curve.cpp
    boolean.h boolean.cpp
    mesh.h mesh.cpp
    triangulate.h triangulate.cpp
    curve_fit.h curve_fit.cpp
    mesh_topology.h mesh_topology.cpp
)

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/layout_semantics.h AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/layout_semantics.cpp)
    list(APPEND hola_geo_sources
        layout_semantics.h layout_semantics.cpp
    )
endif()

add_library(hola_geo STATIC
    ${hola_geo_sources}
)
target_include_directories(hola_geo PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(hola_geo PUBLIC hola_core hola_algo)
target_compile_features(hola_geo PUBLIC cxx_std_20)

if(HOLA_BUILD_TESTS AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/layout_semantics_smoke.cpp AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/layout_semantics.h AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/layout_semantics.cpp)
    add_executable(hola_geo_layout_semantics_smoke
        layout_semantics_smoke.cpp
    )

    target_include_directories(hola_geo_layout_semantics_smoke PRIVATE
        ${CMAKE_SOURCE_DIR}/src
    )

    target_link_libraries(hola_geo_layout_semantics_smoke PRIVATE
        hola_geo
        hola_core
        hola_algo
    )

    add_test(NAME hola_geo_layout_semantics_smoke COMMAND hola_geo_layout_semantics_smoke)
endif()
