#ifndef HALA_GIS_ANALYSIS_H
#define HALA_GIS_ANALYSIS_H

#include "../gis_types.h"

#ifdef __cplusplus
extern "C" {
#endif

hala_geometry_t* hala_analysis_buffer(const hala_geometry_t* geom, double distance, int segments);

hala_geometry_t* hala_analysis_union(const hala_geometry_t* a, const hala_geometry_t* b);
hala_geometry_t* hala_analysis_intersection(const hala_geometry_t* a, const hala_geometry_t* b);
hala_geometry_t* hala_analysis_difference(const hala_geometry_t* a, const hala_geometry_t* b);
hala_geometry_t* hala_analysis_sym_difference(const hala_geometry_t* a, const hala_geometry_t* b);

typedef struct {
    double* distances;
    int* predecessors;
    size_t count;
} hala_shortest_path_result_t;

hala_shortest_path_result_t* hala_analysis_shortest_path(const hala_geometry_t* network,
                                                          size_t start,
                                                          size_t end);

void hala_shortest_path_result_destroy(hala_shortest_path_result_t* result);

typedef struct {
    double slope;
    double aspect;
    double curvature;
} hala_terrain_metrics_t;

hala_terrain_metrics_t hala_analysis_terrain_metrics(const double* dem,
                                                      size_t width,
                                                      size_t height,
                                                      double cell_size,
                                                      size_t x,
                                                      size_t y);

int hala_analysis_slope(const double* dem,
                        size_t width,
                        size_t height,
                        double cell_size,
                        double* slope_out);

int hala_analysis_aspect(const double* dem,
                         size_t width,
                         size_t height,
                         double cell_size,
                         double* aspect_out);

int hala_analysis_hillshade(const double* dem,
                             size_t width,
                             size_t height,
                             double cell_size,
                             double azimuth,
                             double altitude,
                             double* hillshade_out);

#ifdef __cplusplus
}
#endif

#endif
