#ifndef HALA_GIS_TOPOLOGY_H
#define HALA_GIS_TOPOLOGY_H

#include "../gis_types.h"

#ifdef __cplusplus
extern "C" {
#endif

bool hala_topology_intersects(const hala_geometry_t* a, const hala_geometry_t* b);
bool hala_topology_contains(const hala_geometry_t* a, const hala_geometry_t* b);
bool hala_topology_within(const hala_geometry_t* a, const hala_geometry_t* b);
bool hala_topology_touches(const hala_geometry_t* a, const hala_geometry_t* b);
bool hala_topology_crosses(const hala_geometry_t* a, const hala_geometry_t* b);
bool hala_topology_overlaps(const hala_geometry_t* a, const hala_geometry_t* b);
bool hala_topology_disjoint(const hala_geometry_t* a, const hala_geometry_t* b);

hala_topology_relation_t hala_topology_relate(const hala_geometry_t* a, const hala_geometry_t* b);

#ifdef __cplusplus
}
#endif

#endif
