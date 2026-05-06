#include "ellipsoid.h"
#include <math.h>

hala_ellipsoid_t hala_ellipsoid_wgs84(void) {
    hala_ellipsoid_t e;
    e.a = 6378137.0;
    e.f = 1.0 / 298.257223563;
    e.type = HALA_ELLIPSOID_WGS84;
    return e;
}

hala_ellipsoid_t hala_ellipsoid_grs80(void) {
    hala_ellipsoid_t e;
    e.a = 6378137.0;
    e.f = 1.0 / 298.257222101;
    e.type = HALA_ELLIPSOID_GRS80;
    return e;
}

hala_ellipsoid_t hala_ellipsoid_cgcs2000(void) {
    hala_ellipsoid_t e;
    e.a = 6378137.0;
    e.f = 1.0 / 298.257222101;
    e.type = HALA_ELLIPSOID_CGCS2000;
    return e;
}

hala_ellipsoid_t hala_ellipsoid_custom(double a, double f) {
    hala_ellipsoid_t e;
    e.a = a;
    e.f = f;
    e.type = HALA_ELLIPSOID_CUSTOM;
    return e;
}

double hala_ellipsoid_get_b(const hala_ellipsoid_t* ellipsoid) {
    return ellipsoid->a * (1.0 - ellipsoid->f);
}

double hala_ellipsoid_get_e2(const hala_ellipsoid_t* ellipsoid) {
    return 2.0 * ellipsoid->f - ellipsoid->f * ellipsoid->f;
}

double hala_ellipsoid_get_ep2(const hala_ellipsoid_t* ellipsoid) {
    double e2 = hala_ellipsoid_get_e2(ellipsoid);
    return e2 / (1.0 - e2);
}

double hala_ellipsoid_meridian_radius(const hala_ellipsoid_t* ellipsoid, double lat) {
    double e2 = hala_ellipsoid_get_e2(ellipsoid);
    double sin_lat = sin(lat);
    double w = sqrt(1.0 - e2 * sin_lat * sin_lat);
    return ellipsoid->a * (1.0 - e2) / (w * w * w);
}

double hala_ellipsoid_prime_vertical_radius(const hala_ellipsoid_t* ellipsoid, double lat) {
    double e2 = hala_ellipsoid_get_e2(ellipsoid);
    double sin_lat = sin(lat);
    return ellipsoid->a / sqrt(1.0 - e2 * sin_lat * sin_lat);
}

double hala_ellipsoid_meridian_arc(const hala_ellipsoid_t* ellipsoid, double lat) {
    double e2 = hala_ellipsoid_get_e2(ellipsoid);
    double e4 = e2 * e2;
    double e6 = e4 * e2;
    double e8 = e4 * e4;

    double A0 = 1.0 - e2/4.0 - 3.0*e4/64.0 - 5.0*e6/256.0;
    double A2 = 3.0/8.0 * (e2 + e4/4.0 + 15.0*e6/128.0);
    double A4 = 15.0/256.0 * (e4 + 3.0*e6/4.0);
    double A6 = 35.0*e6/3072.0;

    return ellipsoid->a * (A0*lat - A2*sin(2.0*lat) + A4*sin(4.0*lat) - A6*sin(6.0*lat));
}
