#ifndef HALA_GIS_GEOMETRY_H
#define HALA_GIS_GEOMETRY_H

#include "../gis_types.h"

#ifdef __cplusplus
extern "C" {
#endif

hala_geometry_t* hala_geometry_create_point(double x, double y);
hala_geometry_t* hala_geometry_create_linestring(const hala_point3d_t* points, size_t count);
hala_geometry_t* hala_geometry_create_polygon(const hala_point3d_t* exterior, size_t ext_count,
                                               const hala_point3d_t** holes, const size_t* hole_counts,
                                               size_t num_holes);

void hala_geometry_destroy(hala_geometry_t* geom);

hala_bbox_t hala_geometry_get_bbox(const hala_geometry_t* geom);
double hala_geometry_get_area(const hala_geometry_t* geom);
double hala_geometry_get_length(const hala_geometry_t* geom);

bool hala_geometry_is_valid(const hala_geometry_t* geom);
bool hala_geometry_is_simple(const hala_geometry_t* geom);

hala_geometry_t* hala_geometry_buffer(const hala_geometry_t* geom, double distance);
hala_geometry_t* hala_geometry_convex_hull(const hala_geometry_t* geom);
hala_geometry_t* hala_geometry_simplify(const hala_geometry_t* geom, double tolerance);

#ifdef __cplusplus
}
#endif

#endif
