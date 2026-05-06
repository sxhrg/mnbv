#include "analysis.h"
#include <stdlib.h>
#include <math.h>
#include <float.h>

hala_geometry_t* hala_analysis_buffer(const hala_geometry_t* geom, double distance, int segments) {
    return NULL;
}

hala_geometry_t* hala_analysis_union(const hala_geometry_t* a, const hala_geometry_t* b) {
    return NULL;
}

hala_geometry_t* hala_analysis_intersection(const hala_geometry_t* a, const hala_geometry_t* b) {
    return NULL;
}

hala_geometry_t* hala_analysis_difference(const hala_geometry_t* a, const hala_geometry_t* b) {
    return NULL;
}

hala_geometry_t* hala_analysis_sym_difference(const hala_geometry_t* a, const hala_geometry_t* b) {
    return NULL;
}

hala_shortest_path_result_t* hala_analysis_shortest_path(const hala_geometry_t* network,
                                                          size_t start,
                                                          size_t end) {
    return NULL;
}

void hala_shortest_path_result_destroy(hala_shortest_path_result_t* result) {
    if (!result) return;
    free(result->distances);
    free(result->predecessors);
    free(result);
}

static double get_dem_value(const double* dem, size_t width, size_t height, int x, int y) {
    if (x < 0 || x >= (int)width || y < 0 || y >= (int)height) {
        return NAN;
    }
    return dem[y * width + x];
}

hala_terrain_metrics_t hala_analysis_terrain_metrics(const double* dem,
                                                      size_t width,
                                                      size_t height,
                                                      double cell_size,
                                                      size_t x,
                                                      size_t y) {
    hala_terrain_metrics_t metrics = {0.0, 0.0, 0.0};

    double z = get_dem_value(dem, width, height, x, y);
    double z_left = get_dem_value(dem, width, height, x-1, y);
    double z_right = get_dem_value(dem, width, height, x+1, y);
    double z_top = get_dem_value(dem, width, height, x, y-1);
    double z_bottom = get_dem_value(dem, width, height, x, y+1);

    if (!isnan(z_left) && !isnan(z_right)) {
        double dzdx = (z_right - z_left) / (2.0 * cell_size);
        double dzdy = 0.0;
        if (!isnan(z_top) && !isnan(z_bottom)) {
            dzdy = (z_bottom - z_top) / (2.0 * cell_size);
        }

        metrics.slope = atan(sqrt(dzdx*dzdx + dzdy*dzdy)) * 180.0 / M_PI;
        metrics.aspect = atan2(dzdy, -dzdx) * 180.0 / M_PI;
        if (metrics.aspect < 0) metrics.aspect += 360.0;
    }

    return metrics;
}

int hala_analysis_slope(const double* dem,
                        size_t width,
                        size_t height,
                        double cell_size,
                        double* slope_out) {
    if (!dem || !slope_out) return -1;

    for (size_t y = 0; y < height; y++) {
        for (size_t x = 0; x < width; x++) {
            hala_terrain_metrics_t metrics = hala_analysis_terrain_metrics(dem, width, height, cell_size, x, y);
            slope_out[y * width + x] = metrics.slope;
        }
    }

    return 0;
}

int hala_analysis_aspect(const double* dem,
                         size_t width,
                         size_t height,
                         double cell_size,
                         double* aspect_out) {
    if (!dem || !aspect_out) return -1;

    for (size_t y = 0; y < height; y++) {
        for (size_t x = 0; x < width; x++) {
            hala_terrain_metrics_t metrics = hala_analysis_terrain_metrics(dem, width, height, cell_size, x, y);
            aspect_out[y * width + x] = metrics.aspect;
        }
    }

    return 0;
}

int hala_analysis_hillshade(const double* dem,
                             size_t width,
                             size_t height,
                             double cell_size,
                             double azimuth,
                             double altitude,
                             double* hillshade_out) {
    if (!dem || !hillshade_out) return -1;

    double azimuth_rad = azimuth * M_PI / 180.0;
    double altitude_rad = altitude * M_PI / 180.0;

    for (size_t y = 0; y < height; y++) {
        for (size_t x = 0; x < width; x++) {
            hala_terrain_metrics_t metrics = hala_analysis_terrain_metrics(dem, width, height, cell_size, x, y);

            double slope_rad = metrics.slope * M_PI / 180.0;
            double aspect_rad = metrics.aspect * M_PI / 180.0;

            double hillshade = 255.0 * ((cos(altitude_rad) * cos(slope_rad)) +
                                        (sin(altitude_rad) * sin(slope_rad) * cos(azimuth_rad - aspect_rad)));

            if (hillshade < 0) hillshade = 0;
            if (hillshade > 255) hillshade = 255;

            hillshade_out[y * width + x] = hillshade;
        }
    }

    return 0;
}
