#ifndef HALA_GIS_TYPES_H
#define HALA_GIS_TYPES_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double x;
    double y;
    double z;
} hala_point3d_t;

typedef struct {
    double lon;
    double lat;
    double height;
} hala_geodetic_t;

typedef struct {
    double x;
    double y;
    double z;
} hala_cartesian_t;

typedef enum {
    HALA_ELLIPSOID_WGS84,
    HALA_ELLIPSOID_GRS80,
    HALA_ELLIPSOID_CGCS2000,
    HALA_ELLIPSOID_CUSTOM
} hala_ellipsoid_type_t;

typedef struct {
    double a;
    double f;
    hala_ellipsoid_type_t type;
} hala_ellipsoid_t;

typedef enum {
    HALA_PROJ_MERCATOR,
    HALA_PROJ_UTM,
    HALA_PROJ_GAUSS_KRUGER,
    HALA_PROJ_LAMBERT,
    HALA_PROJ_ALBERS
} hala_projection_type_t;

typedef struct {
    hala_projection_type_t type;
    double central_meridian;
    double scale_factor;
    double false_easting;
    double false_northing;
    double latitude_origin;
    int zone;
} hala_projection_t;

typedef enum {
    HALA_GEOM_POINT,
    HALA_GEOM_LINESTRING,
    HALA_GEOM_POLYGON,
    HALA_GEOM_MULTIPOINT,
    HALA_GEOM_MULTILINESTRING,
    HALA_GEOM_MULTIPOLYGON
} hala_geometry_type_t;

typedef struct {
    hala_geometry_type_t type;
    void* data;
    size_t size;
    int srid;
} hala_geometry_t;

typedef struct {
    double min_x;
    double min_y;
    double max_x;
    double max_y;
} hala_bbox_t;

typedef struct hala_spatial_index hala_spatial_index_t;

typedef enum {
    HALA_INDEX_RTREE,
    HALA_INDEX_QUADTREE,
    HALA_INDEX_KDTREE
} hala_index_type_t;

typedef enum {
    HALA_TOPO_INTERSECTS,
    HALA_TOPO_CONTAINS,
    HALA_TOPO_WITHIN,
    HALA_TOPO_TOUCHES,
    HALA_TOPO_CROSSES,
    HALA_TOPO_OVERLAPS,
    HALA_TOPO_DISJOINT
} hala_topology_relation_t;

#ifdef __cplusplus
}
#endif

#endif
