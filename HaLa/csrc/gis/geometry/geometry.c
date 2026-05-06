#include "geometry.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct {
    hala_point3d_t point;
} point_data_t;

typedef struct {
    hala_point3d_t* points;
    size_t count;
} linestring_data_t;

typedef struct {
    hala_point3d_t* exterior;
    size_t ext_count;
    hala_point3d_t** holes;
    size_t* hole_counts;
    size_t num_holes;
} polygon_data_t;

hala_geometry_t* hala_geometry_create_point(double x, double y) {
    hala_geometry_t* geom = (hala_geometry_t*)malloc(sizeof(hala_geometry_t));
    if (!geom) return NULL;

    point_data_t* data = (point_data_t*)malloc(sizeof(point_data_t));
    if (!data) {
        free(geom);
        return NULL;
    }

    data->point.x = x;
    data->point.y = y;
    data->point.z = 0.0;

    geom->type = HALA_GEOM_POINT;
    geom->data = data;
    geom->size = sizeof(point_data_t);
    geom->srid = 4326;

    return geom;
}

hala_geometry_t* hala_geometry_create_linestring(const hala_point3d_t* points, size_t count) {
    if (!points || count < 2) return NULL;

    hala_geometry_t* geom = (hala_geometry_t*)malloc(sizeof(hala_geometry_t));
    if (!geom) return NULL;

    linestring_data_t* data = (linestring_data_t*)malloc(sizeof(linestring_data_t));
    if (!data) {
        free(geom);
        return NULL;
    }

    data->points = (hala_point3d_t*)malloc(sizeof(hala_point3d_t) * count);
    if (!data->points) {
        free(data);
        free(geom);
        return NULL;
    }

    memcpy(data->points, points, sizeof(hala_point3d_t) * count);
    data->count = count;

    geom->type = HALA_GEOM_LINESTRING;
    geom->data = data;
    geom->size = sizeof(linestring_data_t) + sizeof(hala_point3d_t) * count;
    geom->srid = 4326;

    return geom;
}

hala_geometry_t* hala_geometry_create_polygon(const hala_point3d_t* exterior, size_t ext_count,
                                               const hala_point3d_t** holes, const size_t* hole_counts,
                                               size_t num_holes) {
    if (!exterior || ext_count < 3) return NULL;

    hala_geometry_t* geom = (hala_geometry_t*)malloc(sizeof(hala_geometry_t));
    if (!geom) return NULL;

    polygon_data_t* data = (polygon_data_t*)malloc(sizeof(polygon_data_t));
    if (!data) {
        free(geom);
        return NULL;
    }

    data->exterior = (hala_point3d_t*)malloc(sizeof(hala_point3d_t) * ext_count);
    if (!data->exterior) {
        free(data);
        free(geom);
        return NULL;
    }
    memcpy(data->exterior, exterior, sizeof(hala_point3d_t) * ext_count);
    data->ext_count = ext_count;

    data->num_holes = num_holes;
    if (num_holes > 0) {
        data->holes = (hala_point3d_t**)malloc(sizeof(hala_point3d_t*) * num_holes);
        data->hole_counts = (size_t*)malloc(sizeof(size_t) * num_holes);

        for (size_t i = 0; i < num_holes; i++) {
            data->holes[i] = (hala_point3d_t*)malloc(sizeof(hala_point3d_t) * hole_counts[i]);
            memcpy(data->holes[i], holes[i], sizeof(hala_point3d_t) * hole_counts[i]);
            data->hole_counts[i] = hole_counts[i];
        }
    } else {
        data->holes = NULL;
        data->hole_counts = NULL;
    }

    geom->type = HALA_GEOM_POLYGON;
    geom->data = data;
    geom->size = sizeof(polygon_data_t);
    geom->srid = 4326;

    return geom;
}

void hala_geometry_destroy(hala_geometry_t* geom) {
    if (!geom) return;

    if (geom->type == HALA_GEOM_LINESTRING) {
        linestring_data_t* data = (linestring_data_t*)geom->data;
        free(data->points);
    } else if (geom->type == HALA_GEOM_POLYGON) {
        polygon_data_t* data = (polygon_data_t*)geom->data;
        free(data->exterior);
        for (size_t i = 0; i < data->num_holes; i++) {
            free(data->holes[i]);
        }
        free(data->holes);
        free(data->hole_counts);
    }

    free(geom->data);
    free(geom);
}

hala_bbox_t hala_geometry_get_bbox(const hala_geometry_t* geom) {
    hala_bbox_t bbox = {INFINITY, INFINITY, -INFINITY, -INFINITY};

    if (geom->type == HALA_GEOM_POINT) {
        point_data_t* data = (point_data_t*)geom->data;
        bbox.min_x = bbox.max_x = data->point.x;
        bbox.min_y = bbox.max_y = data->point.y;
    } else if (geom->type == HALA_GEOM_LINESTRING) {
        linestring_data_t* data = (linestring_data_t*)geom->data;
        for (size_t i = 0; i < data->count; i++) {
            if (data->points[i].x < bbox.min_x) bbox.min_x = data->points[i].x;
            if (data->points[i].x > bbox.max_x) bbox.max_x = data->points[i].x;
            if (data->points[i].y < bbox.min_y) bbox.min_y = data->points[i].y;
            if (data->points[i].y > bbox.max_y) bbox.max_y = data->points[i].y;
        }
    }

    return bbox;
}

double hala_geometry_get_area(const hala_geometry_t* geom) {
    if (geom->type != HALA_GEOM_POLYGON) return 0.0;

    polygon_data_t* data = (polygon_data_t*)geom->data;
    double area = 0.0;

    for (size_t i = 0; i < data->ext_count - 1; i++) {
        area += data->exterior[i].x * data->exterior[i+1].y;
        area -= data->exterior[i+1].x * data->exterior[i].y;
    }

    return fabs(area) / 2.0;
}

double hala_geometry_get_length(const hala_geometry_t* geom) {
    if (geom->type != HALA_GEOM_LINESTRING) return 0.0;

    linestring_data_t* data = (linestring_data_t*)geom->data;
    double length = 0.0;

    for (size_t i = 0; i < data->count - 1; i++) {
        double dx = data->points[i+1].x - data->points[i].x;
        double dy = data->points[i+1].y - data->points[i].y;
        length += sqrt(dx*dx + dy*dy);
    }

    return length;
}

bool hala_geometry_is_valid(const hala_geometry_t* geom) {
    return geom != NULL && geom->data != NULL;
}

bool hala_geometry_is_simple(const hala_geometry_t* geom) {
    return true;
}

hala_geometry_t* hala_geometry_buffer(const hala_geometry_t* geom, double distance) {
    return NULL;
}

hala_geometry_t* hala_geometry_convex_hull(const hala_geometry_t* geom) {
    return NULL;
}

hala_geometry_t* hala_geometry_simplify(const hala_geometry_t* geom, double tolerance) {
    return NULL;
}
