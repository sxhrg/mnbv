#ifndef HALA_GIS_ELLIPSOID_H
#define HALA_GIS_ELLIPSOID_H

#include "../gis_types.h"

#ifdef __cplusplus
extern "C" {
#endif

hala_ellipsoid_t hala_ellipsoid_wgs84(void);
hala_ellipsoid_t hala_ellipsoid_grs80(void);
hala_ellipsoid_t hala_ellipsoid_cgcs2000(void);
hala_ellipsoid_t hala_ellipsoid_custom(double a, double f);

double hala_ellipsoid_get_b(const hala_ellipsoid_t* ellipsoid);
double hala_ellipsoid_get_e2(const hala_ellipsoid_t* ellipsoid);
double hala_ellipsoid_get_ep2(const hala_ellipsoid_t* ellipsoid);

double hala_ellipsoid_meridian_radius(const hala_ellipsoid_t* ellipsoid, double lat);
double hala_ellipsoid_prime_vertical_radius(const hala_ellipsoid_t* ellipsoid, double lat);
double hala_ellipsoid_meridian_arc(const hala_ellipsoid_t* ellipsoid, double lat);

#ifdef __cplusplus
}
#endif

#endif
