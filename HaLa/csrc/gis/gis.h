#ifndef HALA_GIS_H
#define HALA_GIS_H

#include "gis_types.h"
#include "coordinate/ellipsoid.h"
#include "coordinate/transform.h"
#include "geometry/geometry.h"
#include "spatial/spatial_index.h"
#include "spatial/topology.h"
#include "analysis/analysis.h"
#include "formats/geojson.h"
#include "formats/shapefile.h"
#include "formats/geotiff.h"

#ifdef __cplusplus
extern "C" {
#endif

int hala_gis_init(void);
void hala_gis_cleanup(void);

const char* hala_gis_version(void);

#ifdef __cplusplus
}
#endif

#endif
