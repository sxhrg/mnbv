#include "topology.h"
#include "../geometry/geometry.h"
#include <math.h>

static bool bbox_intersects(const hala_bbox_t* a, const hala_bbox_t* b) {
    return !(a->max_x < b->min_x || a->min_x > b->max_x ||
             a->max_y < b->min_y || a->min_y > b->max_y);
}

static bool bbox_contains(const hala_bbox_t* a, const hala_bbox_t* b) {
    return a->min_x <= b->min_x && a->max_x >= b->max_x &&
           a->min_y <= b->min_y && a->max_y >= b->max_y;
}

static bool point_in_bbox(double x, double y, const hala_bbox_t* bbox) {
    return x >= bbox->min_x && x <= bbox->max_x &&
           y >= bbox->min_y && y <= bbox->max_y;
}

bool hala_topology_intersects(const hala_geometry_t* a, const hala_geometry_t* b) {
    if (!a || !b) return false;

    hala_bbox_t bbox_a = hala_geometry_get_bbox(a);
    hala_bbox_t bbox_b = hala_geometry_get_bbox(b);

    return bbox_intersects(&bbox_a, &bbox_b);
}

bool hala_topology_contains(const hala_geometry_t* a, const hala_geometry_t* b) {
    if (!a || !b) return false;

    hala_bbox_t bbox_a = hala_geometry_get_bbox(a);
    hala_bbox_t bbox_b = hala_geometry_get_bbox(b);

    return bbox_contains(&bbox_a, &bbox_b);
}

bool hala_topology_within(const hala_geometry_t* a, const hala_geometry_t* b) {
    return hala_topology_contains(b, a);
}

bool hala_topology_touches(const hala_geometry_t* a, const hala_geometry_t* b) {
    return false;
}

bool hala_topology_crosses(const hala_geometry_t* a, const hala_geometry_t* b) {
    return false;
}

bool hala_topology_overlaps(const hala_geometry_t* a, const hala_geometry_t* b) {
    if (!a || !b) return false;

    hala_bbox_t bbox_a = hala_geometry_get_bbox(a);
    hala_bbox_t bbox_b = hala_geometry_get_bbox(b);

    return bbox_intersects(&bbox_a, &bbox_b) &&
           !bbox_contains(&bbox_a, &bbox_b) &&
           !bbox_contains(&bbox_b, &bbox_a);
}

bool hala_topology_disjoint(const hala_geometry_t* a, const hala_geometry_t* b) {
    return !hala_topology_intersects(a, b);
}

hala_topology_relation_t hala_topology_relate(const hala_geometry_t* a, const hala_geometry_t* b) {
    if (hala_topology_contains(a, b)) return HALA_TOPO_CONTAINS;
    if (hala_topology_within(a, b)) return HALA_TOPO_WITHIN;
    if (hala_topology_intersects(a, b)) return HALA_TOPO_INTERSECTS;
    return HALA_TOPO_DISJOINT;
}
