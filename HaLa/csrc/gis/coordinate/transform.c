#include "transform.h"
#include "ellipsoid.h"
#include <math.h>

int hala_geodetic_to_cartesian(const hala_geodetic_t* geodetic,
                                const hala_ellipsoid_t* ellipsoid,
                                hala_cartesian_t* cartesian) {
    double lat = geodetic->lat;
    double lon = geodetic->lon;
    double h = geodetic->height;

    double N = hala_ellipsoid_prime_vertical_radius(ellipsoid, lat);

    cartesian->x = (N + h) * cos(lat) * cos(lon);
    cartesian->y = (N + h) * cos(lat) * sin(lon);

    double e2 = hala_ellipsoid_get_e2(ellipsoid);
    cartesian->z = (N * (1.0 - e2) + h) * sin(lat);

    return 0;
}

int hala_cartesian_to_geodetic(const hala_cartesian_t* cartesian,
                                const hala_ellipsoid_t* ellipsoid,
                                hala_geodetic_t* geodetic) {
    double x = cartesian->x;
    double y = cartesian->y;
    double z = cartesian->z;

    double a = ellipsoid->a;
    double e2 = hala_ellipsoid_get_e2(ellipsoid);

    double p = sqrt(x*x + y*y);
    geodetic->lon = atan2(y, x);

    double lat = atan2(z, p * (1.0 - e2));
    double N;

    for (int i = 0; i < 5; i++) {
        N = hala_ellipsoid_prime_vertical_radius(ellipsoid, lat);
        double sin_lat = sin(lat);
        lat = atan2(z + e2 * N * sin_lat, p);
    }

    geodetic->lat = lat;
    geodetic->height = p / cos(lat) - N;

    return 0;
}

int hala_seven_params_transform(const hala_cartesian_t* src,
                                 const hala_seven_params_t* params,
                                 hala_cartesian_t* dst) {
    double s = 1.0 + params->scale * 1e-6;

    double rx = params->rx * M_PI / 648000.0;
    double ry = params->ry * M_PI / 648000.0;
    double rz = params->rz * M_PI / 648000.0;

    dst->x = params->dx + s * (src->x - rz * src->y + ry * src->z);
    dst->y = params->dy + s * (rz * src->x + src->y - rx * src->z);
    dst->z = params->dz + s * (-ry * src->x + rx * src->y + src->z);

    return 0;
}

static int mercator_forward(const hala_geodetic_t* geodetic,
                             const hala_projection_t* proj,
                             const hala_ellipsoid_t* ellipsoid,
                             hala_point3d_t* projected) {
    double lon = geodetic->lon;
    double lat = geodetic->lat;

    double e = sqrt(hala_ellipsoid_get_e2(ellipsoid));
    double sin_lat = sin(lat);

    projected->x = ellipsoid->a * (lon - proj->central_meridian) + proj->false_easting;

    double t = tan(M_PI/4.0 + lat/2.0) * pow((1.0 - e*sin_lat)/(1.0 + e*sin_lat), e/2.0);
    projected->y = ellipsoid->a * log(t) + proj->false_northing;
    projected->z = geodetic->height;

    return 0;
}

static int utm_forward(const hala_geodetic_t* geodetic,
                       const hala_projection_t* proj,
                       const hala_ellipsoid_t* ellipsoid,
                       hala_point3d_t* projected) {
    double lat = geodetic->lat;
    double lon = geodetic->lon - proj->central_meridian;

    double N = hala_ellipsoid_prime_vertical_radius(ellipsoid, lat);
    double T = tan(lat) * tan(lat);
    double C = hala_ellipsoid_get_ep2(ellipsoid) * cos(lat) * cos(lat);
    double A = lon * cos(lat);
    double M = hala_ellipsoid_meridian_arc(ellipsoid, lat);

    double k0 = proj->scale_factor;

    projected->x = proj->false_easting + k0 * N * (A + (1.0-T+C)*A*A*A/6.0 +
                   (5.0-18.0*T+T*T+72.0*C-58.0*hala_ellipsoid_get_ep2(ellipsoid))*A*A*A*A*A/120.0);

    projected->y = proj->false_northing + k0 * (M + N*tan(lat)*(A*A/2.0 +
                   (5.0-T+9.0*C+4.0*C*C)*A*A*A*A/24.0 +
                   (61.0-58.0*T+T*T+600.0*C-330.0*hala_ellipsoid_get_ep2(ellipsoid))*A*A*A*A*A*A/720.0));

    projected->z = geodetic->height;

    return 0;
}

int hala_geodetic_to_projected(const hala_geodetic_t* geodetic,
                                const hala_projection_t* proj,
                                const hala_ellipsoid_t* ellipsoid,
                                hala_point3d_t* projected) {
    switch (proj->type) {
        case HALA_PROJ_MERCATOR:
            return mercator_forward(geodetic, proj, ellipsoid, projected);
        case HALA_PROJ_UTM:
        case HALA_PROJ_GAUSS_KRUGER:
            return utm_forward(geodetic, proj, ellipsoid, projected);
        default:
            return -1;
    }
}

int hala_projected_to_geodetic(const hala_point3d_t* projected,
                                const hala_projection_t* proj,
                                const hala_ellipsoid_t* ellipsoid,
                                hala_geodetic_t* geodetic) {
    return -1;
}
