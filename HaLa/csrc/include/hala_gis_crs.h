#ifndef HALA_GIS_CRS_PUBLIC_H
#define HALA_GIS_CRS_PUBLIC_H

/*
 * Public shim for the GIS CRS foundation native header.
 *
 * Source-tree builds resolve this wrapper back to the legacy implementation
 * header, while installs ship the same relative layout via CMake.
 */

#include "../legacy/gis/hala_gis_crs.h"

#endif /* HALA_GIS_CRS_PUBLIC_H */
