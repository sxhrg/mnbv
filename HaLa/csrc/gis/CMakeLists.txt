cmake_minimum_required(VERSION 3.15)

set(GIS_SOURCES
    gis.c
    coordinate/ellipsoid.c
    coordinate/transform.c
    geometry/geometry.c
    spatial/spatial_index.c
    spatial/topology.c
    analysis/analysis.c
    formats/geojson.c
    formats/shapefile.c
    formats/geotiff.c
)

set(GIS_HEADERS
    gis.h
    gis_types.h
    coordinate/ellipsoid.h
    coordinate/transform.h
    geometry/geometry.h
    spatial/spatial_index.h
    spatial/topology.h
    analysis/analysis.h
    formats/geojson.h
    formats/shapefile.h
    formats/geotiff.h
)

add_library(hala_gis STATIC ${GIS_SOURCES})

target_include_directories(hala_gis PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_link_libraries(hala_gis PRIVATE m)

if(BUILD_SHARED_LIBS)
    add_library(hala_gis_shared SHARED ${GIS_SOURCES})
    target_include_directories(hala_gis_shared PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/..
    )
    target_link_libraries(hala_gis_shared PRIVATE m)
    set_target_properties(hala_gis_shared PROPERTIES OUTPUT_NAME hala_gis)
endif()

install(TARGETS hala_gis
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES ${GIS_HEADERS} DESTINATION include/hala/gis)
