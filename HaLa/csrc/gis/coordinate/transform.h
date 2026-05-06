#ifndef HALA_GIS_TRANSFORM_H
#define HALA_GIS_TRANSFORM_H

#include "../gis_types.h"

#ifdef __cplusplus
extern "C" {
#endif

int hala_geodetic_to_cartesian(const hala_geodetic_t* geodetic,
                                const hala_ellipsoid_t* ellipsoid,
                                hala_cartesian_t* cartesian);

int hala_cartesian_to_geodetic(const hala_cartesian_t* cartesian,
                                const hala_ellipsoid_t* ellipsoid,
                                hala_geodetic_t* geodetic);

typedef struct {
    double dx, dy, dz;
    double rx, ry, rz;
    double scale;
} hala_seven_params_t;

int hala_seven_params_transform(const hala_cartesian_t* src,
                                 const hala_seven_params_t* params,
                                 hala_cartesian_t* dst);

int hala_geodetic_to_projected(const hala_geodetic_t* geodetic,
                                const hala_projection_t* proj,
                                const hala_ellipsoid_t* ellipsoid,
                                hala_point3d_t* projected);

int hala_projected_to_geodetic(const hala_point3d_t* projected,
                                const hala_projection_t* proj,
                                const hala_ellipsoid_t* ellipsoid,
                                hala_geodetic_t* geodetic);

#ifdef __cplusplus
}
#endif

#endif
