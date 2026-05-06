/******************************************************************************
 * hala_geometry.c - Comprehensive Computational Geometry Library
 *
 * Covers: Primitives, Distances, Intersections, Transformations,
 *         Curves (Bezier, B-spline, NURBS, Hermite, Catmull-Rom),
 *         Algorithms (Delaunay, Voronoi, ear-clipping, Sutherland-Hodgman,
 *                     closest pair, k-d tree, minimum bounding rectangle,
 *                     boolean ops),
 *         Mesh operations (normals, area, volume)
 *
 * Pure C, no external dependencies beyond math.h/stdlib.h/string.h.
 ******************************************************************************/

#include "../include/hala_memory.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>

#define malloc(size) hala_alloc(size)
#define calloc(count, size) hala_calloc((count), (size))
#define realloc(ptr, size) hala_realloc((ptr), (size))
#define free(ptr) hala_free(ptr)

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HALA_GEOM_EPS       1e-12
#define HALA_GEOM_MAX_PTS   8192
#define HALA_GEOM_MAX_TRIS  16384
#define HALA_GEOM_MAX_CTRL  256
#define HALA_GEOM_MAX_KNOTS 512

/* ============================================================
 *  SECTION 1: PRIMITIVE STRUCTS
 * ============================================================ */

typedef struct { double x, y; }       HGPoint2;
typedef struct { double x, y, z; }    HGPoint3;

typedef struct { HGPoint2 point; HGPoint2 dir; } HGLine2;
typedef struct { HGPoint3 point; HGPoint3 dir; } HGLine3;
typedef struct { HGPoint2 p1, p2; } HGSeg2;
typedef struct { HGPoint3 p1, p2; } HGSeg3;
typedef struct { HGPoint2 origin; HGPoint2 dir; } HGRay2;
typedef struct { HGPoint3 origin; HGPoint3 dir; } HGRay3;

typedef struct { HGPoint2 center; double radius; } HGCircle;
typedef struct { HGPoint2 center; double a, b, angle; } HGEllipse;
typedef struct { HGPoint2 p1, p2, p3; } HGTri2;
typedef struct { HGPoint3 p1, p2, p3; } HGTri3;
typedef struct { HGPoint2 min_pt, max_pt; } HGAABB2;
typedef struct { HGPoint3 min_pt, max_pt; } HGAABB3;
typedef struct { HGPoint3 point; HGPoint3 normal; } HGPlane;
typedef struct { HGPoint3 center; double radius; } HGSphere;

typedef struct HalaKDNode {
    double point[2];
    int axis;
    struct HalaKDNode *left;
    struct HalaKDNode *right;
} HalaKDNode;

typedef struct {
    HalaKDNode *root;
    HalaKDNode *pool;
    int pool_size;
} HalaKDTree;

/* ============================================================
 *  SECTION 2: 2D VECTOR OPERATIONS
 * ============================================================ */

static HGPoint2 hg_v2(double x, double y) {
    HGPoint2 r = {x, y}; return r;
}
static HGPoint3 hg_v3(double x, double y, double z) {
    HGPoint3 r = {x, y, z}; return r;
}
static HGPoint2 hg_v2_add(HGPoint2 a, HGPoint2 b) {
    return hg_v2(a.x+b.x, a.y+b.y);
}
static HGPoint2 hg_v2_sub(HGPoint2 a, HGPoint2 b) {
    return hg_v2(a.x-b.x, a.y-b.y);
}
static HGPoint2 hg_v2_scale(HGPoint2 a, double s) {
    return hg_v2(a.x*s, a.y*s);
}
static double hg_v2_dot(HGPoint2 a, HGPoint2 b) {
    return a.x*b.x + a.y*b.y;
}
static double hg_v2_cross(HGPoint2 a, HGPoint2 b) {
    return a.x*b.y - a.y*b.x;
}
static double hg_v2_len(HGPoint2 a) {
    return sqrt(a.x*a.x + a.y*a.y);
}
static double hg_v2_len2(HGPoint2 a) {
    return a.x*a.x + a.y*a.y;
}
static HGPoint2 hg_v2_norm(HGPoint2 a) {
    double l = hg_v2_len(a);
    if (l < HALA_GEOM_EPS) return hg_v2(0,0);
    return hg_v2(a.x/l, a.y/l);
}
static double hg_v2_dist(HGPoint2 a, HGPoint2 b) {
    return hg_v2_len(hg_v2_sub(a, b));
}
static double hg_v2_dist2(HGPoint2 a, HGPoint2 b) {
    return hg_v2_len2(hg_v2_sub(a, b));
}
static HGPoint2 hg_v2_rotate(HGPoint2 p, double angle) {
    double c = cos(angle), s = sin(angle);
    return hg_v2(c*p.x - s*p.y, s*p.x + c*p.y);
}
static HGPoint2 hg_v2_lerp(HGPoint2 a, HGPoint2 b, double t) {
    return hg_v2(a.x + t*(b.x-a.x), a.y + t*(b.y-a.y));
}

/* ============================================================
 *  SECTION 3: 3D VECTOR OPERATIONS
 * ============================================================ */

static HGPoint3 hg_v3_add(HGPoint3 a, HGPoint3 b) {
    return hg_v3(a.x+b.x, a.y+b.y, a.z+b.z);
}
static HGPoint3 hg_v3_sub(HGPoint3 a, HGPoint3 b) {
    return hg_v3(a.x-b.x, a.y-b.y, a.z-b.z);
}
static HGPoint3 hg_v3_scale(HGPoint3 a, double s) {
    return hg_v3(a.x*s, a.y*s, a.z*s);
}
static double hg_v3_dot(HGPoint3 a, HGPoint3 b) {
    return a.x*b.x + a.y*b.y + a.z*b.z;
}
static HGPoint3 hg_v3_cross(HGPoint3 a, HGPoint3 b) {
    return hg_v3(a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x);
}
static double hg_v3_len(HGPoint3 a) {
    return sqrt(a.x*a.x + a.y*a.y + a.z*a.z);
}
static double hg_v3_len2(HGPoint3 a) {
    return a.x*a.x + a.y*a.y + a.z*a.z;
}
static HGPoint3 hg_v3_norm(HGPoint3 a) {
    double l = hg_v3_len(a);
    if (l < HALA_GEOM_EPS) return hg_v3(0,0,0);
    return hg_v3(a.x/l, a.y/l, a.z/l);
}
static double hg_v3_dist(HGPoint3 a, HGPoint3 b) {
    return hg_v3_len(hg_v3_sub(a, b));
}
static double hg_v3_dist2(HGPoint3 a, HGPoint3 b) {
    return hg_v3_len2(hg_v3_sub(a, b));
}
static HGPoint3 hg_v3_lerp(HGPoint3 a, HGPoint3 b, double t) {
    return hg_v3(a.x+t*(b.x-a.x), a.y+t*(b.y-a.y), a.z+t*(b.z-a.z));
}

/* ============================================================
 *  SECTION 4: DISTANCE FUNCTIONS
 * ============================================================ */

/* Point to infinite line (2D) */
double hg_dist_point_line2(HGPoint2 p, HGLine2 line) {
    HGPoint2 v = hg_v2_sub(p, line.point);
    double proj = hg_v2_dot(v, line.dir);
    HGPoint2 perp = hg_v2_sub(v, hg_v2_scale(line.dir, proj));
    return hg_v2_len(perp);
}

/* Point to segment (2D) */
double hg_dist_point_seg2(HGPoint2 p, HGSeg2 seg) {
    HGPoint2 v = hg_v2_sub(seg.p2, seg.p1);
    HGPoint2 w = hg_v2_sub(p, seg.p1);
    double c1 = hg_v2_dot(w, v);
    if (c1 <= 0.0) return hg_v2_dist(p, seg.p1);
    double c2 = hg_v2_dot(v, v);
    if (c2 <= c1) return hg_v2_dist(p, seg.p2);
    double t = c1 / c2;
    HGPoint2 proj = hg_v2_add(seg.p1, hg_v2_scale(v, t));
    return hg_v2_dist(p, proj);
}

/* Point to infinite line (3D) */
double hg_dist_point_line3(HGPoint3 p, HGLine3 line) {
    HGPoint3 v = hg_v3_sub(p, line.point);
    double proj = hg_v3_dot(v, line.dir);
    HGPoint3 perp = hg_v3_sub(v, hg_v3_scale(line.dir, proj));
    return hg_v3_len(perp);
}

/* Point to segment (3D) */
double hg_dist_point_seg3(HGPoint3 p, HGSeg3 seg) {
    HGPoint3 v = hg_v3_sub(seg.p2, seg.p1);
    HGPoint3 w = hg_v3_sub(p, seg.p1);
    double c1 = hg_v3_dot(w, v);
    if (c1 <= 0.0) return hg_v3_dist(p, seg.p1);
    double c2 = hg_v3_dot(v, v);
    if (c2 <= c1) return hg_v3_dist(p, seg.p2);
    double t = c1 / c2;
    HGPoint3 proj = hg_v3_add(seg.p1, hg_v3_scale(v, t));
    return hg_v3_dist(p, proj);
}

/* Point to plane */
double hg_dist_point_plane(HGPoint3 p, HGPlane plane) {
    return hg_v3_dot(hg_v3_sub(p, plane.point), plane.normal);
}

/* Line to line distance (3D) */
double hg_dist_line_line3(HGLine3 l1, HGLine3 l2) {
    HGPoint3 w0 = hg_v3_sub(l1.point, l2.point);
    double a = hg_v3_dot(l1.dir, l1.dir);
    double b = hg_v3_dot(l1.dir, l2.dir);
    double c = hg_v3_dot(l2.dir, l2.dir);
    double d = hg_v3_dot(l1.dir, w0);
    double e = hg_v3_dot(l2.dir, w0);
    double denom = a*c - b*b;
    double t1, t2;
    if (fabs(denom) < HALA_GEOM_EPS) {
        t1 = 0.0;
        t2 = (fabs(c) > HALA_GEOM_EPS) ? e/c : 0.0;
    } else {
        t1 = (b*e - c*d) / denom;
        t2 = (a*e - b*d) / denom;
    }
    HGPoint3 p1 = hg_v3_add(l1.point, hg_v3_scale(l1.dir, t1));
    HGPoint3 p2 = hg_v3_add(l2.point, hg_v3_scale(l2.dir, t2));
    return hg_v3_dist(p1, p2);
}

/* ============================================================
 *  SECTION 5: INTERSECTION TESTS
 * ============================================================ */

/* Line-line intersection (2D), returns 1 if found */
int hg_intersect_line2(HGLine2 l1, HGLine2 l2, HGPoint2 *out) {
    double cross = hg_v2_cross(l1.dir, l2.dir);
    if (fabs(cross) < HALA_GEOM_EPS) return 0;
    HGPoint2 dp = hg_v2_sub(l2.point, l1.point);
    double t = hg_v2_cross(dp, l2.dir) / cross;
    *out = hg_v2_add(l1.point, hg_v2_scale(l1.dir, t));
    return 1;
}

/* Segment-segment intersection (2D) */
int hg_intersect_seg2(HGSeg2 s1, HGSeg2 s2, HGPoint2 *out) {
    HGPoint2 d1 = hg_v2_sub(s1.p2, s1.p1);
    HGPoint2 d2 = hg_v2_sub(s2.p2, s2.p1);
    HGPoint2 d3 = hg_v2_sub(s2.p1, s1.p1);
    double cross = hg_v2_cross(d1, d2);
    if (fabs(cross) < HALA_GEOM_EPS) return 0;
    double t = hg_v2_cross(d3, d2) / cross;
    double s = hg_v2_cross(d3, d1) / cross;
    if (t >= 0.0 && t <= 1.0 && s >= 0.0 && s <= 1.0) {
        *out = hg_v2_add(s1.p1, hg_v2_scale(d1, t));
        return 1;
    }
    return 0;
}

/* Circle-circle intersection, returns count (0,1,2) */
int hg_intersect_circles(HGCircle c1, HGCircle c2, HGPoint2 *out) {
    double d = hg_v2_dist(c1.center, c2.center);
    double r1 = c1.radius, r2 = c2.radius;
    if (d > r1+r2+1e-10 || d < fabs(r1-r2)-1e-10 || d < HALA_GEOM_EPS)
        return 0;
    double a = (r1*r1 - r2*r2 + d*d) / (2.0*d);
    double h2 = r1*r1 - a*a;
    if (h2 < 0.0) h2 = 0.0;
    double h = sqrt(h2);
    double dx = c2.center.x - c1.center.x;
    double dy = c2.center.y - c1.center.y;
    double mx = c1.center.x + a*dx/d;
    double my = c1.center.y + a*dy/d;
    if (h < 1e-10) {
        out[0] = hg_v2(mx, my);
        return 1;
    }
    out[0] = hg_v2(mx + h*dy/d, my - h*dx/d);
    out[1] = hg_v2(mx - h*dy/d, my + h*dx/d);
    return 2;
}

/* Ray-sphere intersection (3D), returns 1 if hit */
int hg_intersect_ray_sphere(HGRay3 ray, HGSphere sphere,
                             double *t1, double *t2) {
    HGPoint3 oc = hg_v3_sub(ray.origin, sphere.center);
    double a = hg_v3_dot(ray.dir, ray.dir);
    double b = 2.0 * hg_v3_dot(oc, ray.dir);
    double c = hg_v3_dot(oc, oc) - sphere.radius*sphere.radius;
    double disc = b*b - 4*a*c;
    if (disc < 0) return 0;
    double sq = sqrt(disc);
    *t1 = (-b - sq) / (2*a);
    *t2 = (-b + sq) / (2*a);
    return 1;
}

/* Ray-triangle intersection (Moller-Trumbore) */
int hg_intersect_ray_tri3(HGRay3 ray, HGTri3 tri,
                           double *t_out, double *u_out, double *v_out) {
    HGPoint3 e1 = hg_v3_sub(tri.p2, tri.p1);
    HGPoint3 e2 = hg_v3_sub(tri.p3, tri.p1);
    HGPoint3 h = hg_v3_cross(ray.dir, e2);
    double a = hg_v3_dot(e1, h);
    if (fabs(a) < HALA_GEOM_EPS) return 0;
    double f = 1.0 / a;
    HGPoint3 s = hg_v3_sub(ray.origin, tri.p1);
    double u = f * hg_v3_dot(s, h);
    if (u < 0.0 || u > 1.0) return 0;
    HGPoint3 q = hg_v3_cross(s, e1);
    double v = f * hg_v3_dot(ray.dir, q);
    if (v < 0.0 || u+v > 1.0) return 0;
    double t = f * hg_v3_dot(e2, q);
    if (t <= HALA_GEOM_EPS) return 0;
    *t_out = t; *u_out = u; *v_out = v;
    return 1;
}

/* Ray-AABB intersection (3D slab method) */
int hg_intersect_ray_aabb3(HGRay3 ray, HGAABB3 box,
                            double *tmin_out, double *tmax_out) {
    double t0 = 0.0, t1 = 1e30;
    double o[3] = {ray.origin.x, ray.origin.y, ray.origin.z};
    double d[3] = {ray.dir.x, ray.dir.y, ray.dir.z};
    double mn[3] = {box.min_pt.x, box.min_pt.y, box.min_pt.z};
    double mx[3] = {box.max_pt.x, box.max_pt.y, box.max_pt.z};
    for (int i = 0; i < 3; i++) {
        if (fabs(d[i]) < HALA_GEOM_EPS) {
            if (o[i] < mn[i] || o[i] > mx[i]) return 0;
        } else {
            double inv = 1.0 / d[i];
            double tn = (mn[i] - o[i]) * inv;
            double tf = (mx[i] - o[i]) * inv;
            if (tn > tf) { double tmp = tn; tn = tf; tf = tmp; }
            if (tn > t0) t0 = tn;
            if (tf < t1) t1 = tf;
            if (t0 > t1) return 0;
        }
    }
    *tmin_out = t0; *tmax_out = t1;
    return 1;
}

/* Ray-plane intersection */
int hg_intersect_ray_plane(HGRay3 ray, HGPlane plane, double *t_out) {
    double denom = hg_v3_dot(ray.dir, plane.normal);
    if (fabs(denom) < HALA_GEOM_EPS) return 0;
    double t = hg_v3_dot(hg_v3_sub(plane.point, ray.origin), plane.normal) / denom;
    if (t < -1e-10) return 0;
    *t_out = t > 0 ? t : 0;
    return 1;
}

/* Sphere-sphere intersection test */
int hg_intersect_sphere_sphere(HGSphere s1, HGSphere s2) {
    double d = hg_v3_dist(s1.center, s2.center);
    return d <= s1.radius + s2.radius + 1e-10;
}

/* AABB-AABB intersection test (2D) */
int hg_intersect_aabb2(HGAABB2 a, HGAABB2 b) {
    return !(a.max_pt.x < b.min_pt.x || b.max_pt.x < a.min_pt.x ||
             a.max_pt.y < b.min_pt.y || b.max_pt.y < a.min_pt.y);
}

/* AABB-AABB intersection test (3D) */
int hg_intersect_aabb3(HGAABB3 a, HGAABB3 b) {
    return !(a.max_pt.x < b.min_pt.x || b.max_pt.x < a.min_pt.x ||
             a.max_pt.y < b.min_pt.y || b.max_pt.y < a.min_pt.y ||
             a.max_pt.z < b.min_pt.z || b.max_pt.z < a.min_pt.z);
}

/* Plane-plane intersection -> line */
int hg_intersect_plane_plane(HGPlane p1, HGPlane p2,
                              HGPoint3 *line_pt, HGPoint3 *line_dir) {
    HGPoint3 d = hg_v3_cross(p1.normal, p2.normal);
    if (hg_v3_len(d) < 1e-10) return 0;
    *line_dir = hg_v3_norm(d);
    double d1 = hg_v3_dot(p1.normal, p1.point);
    double d2 = hg_v3_dot(p2.normal, p2.point);
    double abs_d[3] = {fabs(line_dir->x), fabs(line_dir->y), fabs(line_dir->z)};
    int ax = (abs_d[0] >= abs_d[1] && abs_d[0] >= abs_d[2]) ? 0 :
             (abs_d[1] >= abs_d[2]) ? 1 : 2;
    double n1[3] = {p1.normal.x, p1.normal.y, p1.normal.z};
    double n2[3] = {p2.normal.x, p2.normal.y, p2.normal.z};
    if (ax == 0) {
        double det = n1[1]*n2[2] - n1[2]*n2[1];
        if (fabs(det) < HALA_GEOM_EPS) return 0;
        *line_pt = hg_v3(0, (d1*n2[2]-d2*n1[2])/det, (n1[1]*d2-n2[1]*d1)/det);
    } else if (ax == 1) {
        double det = n1[0]*n2[2] - n1[2]*n2[0];
        if (fabs(det) < HALA_GEOM_EPS) return 0;
        *line_pt = hg_v3((d1*n2[2]-d2*n1[2])/det, 0, (n1[0]*d2-n2[0]*d1)/det);
    } else {
        double det = n1[0]*n2[1] - n1[1]*n2[0];
        if (fabs(det) < HALA_GEOM_EPS) return 0;
        *line_pt = hg_v3((d1*n2[1]-d2*n1[1])/det, (n1[0]*d2-n2[0]*d1)/det, 0);
    }
    return 1;
}

/* ============================================================
 *  SECTION 6: POLYGON / TRIANGLE PROPERTIES
 * ============================================================ */

/* Signed area of polygon (2D, CCW positive) */
double hg_polygon_area_signed(const HGPoint2 *pts, int n) {
    double area = 0.0;
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        area += pts[i].x * pts[j].y - pts[j].x * pts[i].y;
    }
    return area * 0.5;
}

double hg_polygon_area(const HGPoint2 *pts, int n) {
    return fabs(hg_polygon_area_signed(pts, n));
}

/* Polygon centroid */
HGPoint2 hg_polygon_centroid(const HGPoint2 *pts, int n) {
    double cx = 0, cy = 0, a = 0;
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        double cross = pts[i].x * pts[j].y - pts[j].x * pts[i].y;
        cx += (pts[i].x + pts[j].x) * cross;
        cy += (pts[i].y + pts[j].y) * cross;
        a += cross;
    }
    a *= 0.5;
    if (fabs(a) < HALA_GEOM_EPS) return hg_v2(0, 0);
    double inv = 1.0 / (6.0 * a);
    return hg_v2(cx * inv, cy * inv);
}

/* Polygon perimeter */
double hg_polygon_perimeter(const HGPoint2 *pts, int n) {
    double p = 0;
    for (int i = 0; i < n; i++)
        p += hg_v2_dist(pts[i], pts[(i+1)%n]);
    return p;
}

/* Is polygon convex? */
int hg_polygon_is_convex(const HGPoint2 *pts, int n) {
    if (n < 3) return 0;
    int sign = 0;
    for (int i = 0; i < n; i++) {
        HGPoint2 d1 = hg_v2_sub(pts[(i+1)%n], pts[i]);
        HGPoint2 d2 = hg_v2_sub(pts[(i+2)%n], pts[(i+1)%n]);
        double cross = hg_v2_cross(d1, d2);
        if (fabs(cross) < HALA_GEOM_EPS) continue;
        int s = cross > 0 ? 1 : -1;
        if (sign == 0) sign = s;
        else if (sign != s) return 0;
    }
    return 1;
}

/* Triangle area (2D) */
double hg_tri2_area(HGTri2 t) {
    return 0.5 * fabs(hg_v2_cross(hg_v2_sub(t.p2, t.p1), hg_v2_sub(t.p3, t.p1)));
}

/* Triangle area (3D) */
double hg_tri3_area(HGTri3 t) {
    HGPoint3 e1 = hg_v3_sub(t.p2, t.p1);
    HGPoint3 e2 = hg_v3_sub(t.p3, t.p1);
    return 0.5 * hg_v3_len(hg_v3_cross(e1, e2));
}

/* Triangle normal (3D) */
HGPoint3 hg_tri3_normal(HGTri3 t) {
    HGPoint3 e1 = hg_v3_sub(t.p2, t.p1);
    HGPoint3 e2 = hg_v3_sub(t.p3, t.p1);
    return hg_v3_norm(hg_v3_cross(e1, e2));
}

/* Barycentric coordinates of point in triangle (2D) */
void hg_tri2_barycentric(HGTri2 tri, HGPoint2 p,
                          double *u, double *v, double *w) {
    HGPoint2 v0 = hg_v2_sub(tri.p2, tri.p1);
    HGPoint2 v1 = hg_v2_sub(tri.p3, tri.p1);
    HGPoint2 v2 = hg_v2_sub(p, tri.p1);
    double d00 = hg_v2_dot(v0, v0);
    double d01 = hg_v2_dot(v0, v1);
    double d11 = hg_v2_dot(v1, v1);
    double d20 = hg_v2_dot(v2, v0);
    double d21 = hg_v2_dot(v2, v1);
    double denom = d00 * d11 - d01 * d01;
    if (fabs(denom) < HALA_GEOM_EPS) { *u = *v = *w = 1.0/3.0; return; }
    *v = (d11 * d20 - d01 * d21) / denom;
    *w = (d00 * d21 - d01 * d20) / denom;
    *u = 1.0 - *v - *w;
}

/* ============================================================
 *  SECTION 7: CONTAINMENT TESTS
 * ============================================================ */

/* Point in triangle (2D) */
int hg_point_in_tri2(HGPoint2 p, HGTri2 tri) {
    double u, v, w;
    hg_tri2_barycentric(tri, p, &u, &v, &w);
    return u >= -1e-10 && v >= -1e-10 && w >= -1e-10;
}

/* Point in polygon (2D, ray casting) */
int hg_point_in_polygon(HGPoint2 p, const HGPoint2 *poly, int n) {
    int inside = 0;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        if (((poly[i].y > p.y) != (poly[j].y > p.y)) &&
            (p.x < (poly[j].x - poly[i].x) * (p.y - poly[i].y) /
                    (poly[j].y - poly[i].y) + poly[i].x))
            inside = !inside;
    }
    return inside;
}

/* Point in circle */
int hg_point_in_circle(HGPoint2 p, HGCircle c) {
    return hg_v2_dist2(p, c.center) <= c.radius * c.radius + 1e-10;
}

/* Point in sphere */
int hg_point_in_sphere(HGPoint3 p, HGSphere s) {
    return hg_v3_dist2(p, s.center) <= s.radius * s.radius + 1e-10;
}

/* Point in AABB (2D) */
int hg_point_in_aabb2(HGPoint2 p, HGAABB2 box) {
    return p.x >= box.min_pt.x - 1e-10 && p.x <= box.max_pt.x + 1e-10 &&
           p.y >= box.min_pt.y - 1e-10 && p.y <= box.max_pt.y + 1e-10;
}

/* Point in AABB (3D) */
int hg_point_in_aabb3(HGPoint3 p, HGAABB3 box) {
    return p.x >= box.min_pt.x - 1e-10 && p.x <= box.max_pt.x + 1e-10 &&
           p.y >= box.min_pt.y - 1e-10 && p.y <= box.max_pt.y + 1e-10 &&
           p.z >= box.min_pt.z - 1e-10 && p.z <= box.max_pt.z + 1e-10;
}

/* ============================================================
 *  SECTION 8: CONVEX HULL (Andrew's monotone chain)
 * ============================================================ */

static int hg_cmp_points(const void *a, const void *b) {
    const HGPoint2 *pa = (const HGPoint2 *)a;
    const HGPoint2 *pb = (const HGPoint2 *)b;
    if (pa->x != pb->x) return (pa->x < pb->x) ? -1 : 1;
    return (pa->y < pb->y) ? -1 : (pa->y > pb->y) ? 1 : 0;
}

int hg_convex_hull(const HGPoint2 *pts, int n, HGPoint2 *hull) {
    if (n < 3) {
        for (int i = 0; i < n; i++) hull[i] = pts[i];
        return n;
    }
    HGPoint2 *sorted = (HGPoint2 *)malloc(n * sizeof(HGPoint2));
    memcpy(sorted, pts, n * sizeof(HGPoint2));
    qsort(sorted, n, sizeof(HGPoint2), hg_cmp_points);

    int k = 0;
    /* Lower hull */
    for (int i = 0; i < n; i++) {
        while (k >= 2 && hg_v2_cross(hg_v2_sub(hull[k-1], hull[k-2]),
                                       hg_v2_sub(sorted[i], hull[k-2])) <= 0)
            k--;
        hull[k++] = sorted[i];
    }
    /* Upper hull */
    int lower_size = k + 1;
    for (int i = n - 2; i >= 0; i--) {
        while (k >= lower_size && hg_v2_cross(hg_v2_sub(hull[k-1], hull[k-2]),
                                                hg_v2_sub(sorted[i], hull[k-2])) <= 0)
            k--;
        hull[k++] = sorted[i];
    }
    free(sorted);
    return k - 1;
}

/* ============================================================
 *  SECTION 9: AFFINE TRANSFORMS (2D)
 * ============================================================ */

static void hg_affine2_identity(double m[9]) {
    memset(m, 0, 9 * sizeof(double));
    m[0] = m[4] = m[8] = 1.0;
}

static void hg_affine2_mul(const double a[9], const double b[9], double out[9]) {
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            out[i*3+j] = 0;
            for (int k = 0; k < 3; k++)
                out[i*3+j] += a[i*3+k] * b[k*3+j];
        }
}

void hg_affine2_translate(double m[9], double tx, double ty) {
    double t[9]; hg_affine2_identity(t);
    t[2] = tx; t[5] = ty;
    double r[9]; hg_affine2_mul(t, m, r);
    memcpy(m, r, 9 * sizeof(double));
}

void hg_affine2_rotate(double m[9], double angle) {
    double c = cos(angle), s = sin(angle);
    double t[9]; hg_affine2_identity(t);
    t[0] = c; t[1] = -s; t[3] = s; t[4] = c;
    double r[9]; hg_affine2_mul(t, m, r);
    memcpy(m, r, 9 * sizeof(double));
}

void hg_affine2_scale(double m[9], double sx, double sy) {
    double t[9]; hg_affine2_identity(t);
    t[0] = sx; t[4] = sy;
    double r[9]; hg_affine2_mul(t, m, r);
    memcpy(m, r, 9 * sizeof(double));
}

HGPoint2 hg_affine2_apply(const double m[9], HGPoint2 p) {
    double x = m[0]*p.x + m[1]*p.y + m[2];
    double y = m[3]*p.x + m[4]*p.y + m[5];
    return hg_v2(x, y);
}

/* ============================================================
 *  SECTION 10: AFFINE TRANSFORMS (3D)
 * ============================================================ */

static void hg_affine3_identity(double m[16]) {
    memset(m, 0, 16 * sizeof(double));
    m[0] = m[5] = m[10] = m[15] = 1.0;
}

static void hg_affine3_mul(const double a[16], const double b[16], double out[16]) {
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            out[i*4+j] = 0;
            for (int k = 0; k < 4; k++)
                out[i*4+j] += a[i*4+k] * b[k*4+j];
        }
}

void hg_affine3_translate(double m[16], double tx, double ty, double tz) {
    double t[16]; hg_affine3_identity(t);
    t[3] = tx; t[7] = ty; t[11] = tz;
    double r[16]; hg_affine3_mul(t, m, r);
    memcpy(m, r, 16 * sizeof(double));
}

void hg_affine3_scale(double m[16], double sx, double sy, double sz) {
    double t[16]; hg_affine3_identity(t);
    t[0] = sx; t[5] = sy; t[10] = sz;
    double r[16]; hg_affine3_mul(t, m, r);
    memcpy(m, r, 16 * sizeof(double));
}

void hg_affine3_rotate_x(double m[16], double angle) {
    double c = cos(angle), s = sin(angle);
    double t[16]; hg_affine3_identity(t);
    t[5] = c; t[6] = -s; t[9] = s; t[10] = c;
    double r[16]; hg_affine3_mul(t, m, r);
    memcpy(m, r, 16 * sizeof(double));
}

void hg_affine3_rotate_y(double m[16], double angle) {
    double c = cos(angle), s = sin(angle);
    double t[16]; hg_affine3_identity(t);
    t[0] = c; t[2] = s; t[8] = -s; t[10] = c;
    double r[16]; hg_affine3_mul(t, m, r);
    memcpy(m, r, 16 * sizeof(double));
}

void hg_affine3_rotate_z(double m[16], double angle) {
    double c = cos(angle), s = sin(angle);
    double t[16]; hg_affine3_identity(t);
    t[0] = c; t[1] = -s; t[4] = s; t[5] = c;
    double r[16]; hg_affine3_mul(t, m, r);
    memcpy(m, r, 16 * sizeof(double));
}

/* Rodrigues rotation about arbitrary axis */
void hg_affine3_rotate_axis(double m[16], HGPoint3 axis, double angle) {
    axis = hg_v3_norm(axis);
    double c = cos(angle), s = sin(angle), t = 1.0 - c;
    double x = axis.x, y = axis.y, z = axis.z;
    double rot[16]; hg_affine3_identity(rot);
    rot[0]  = t*x*x + c;   rot[1]  = t*x*y - s*z; rot[2]  = t*x*z + s*y;
    rot[4]  = t*x*y + s*z; rot[5]  = t*y*y + c;   rot[6]  = t*y*z - s*x;
    rot[8]  = t*x*z - s*y; rot[9]  = t*y*z + s*x; rot[10] = t*z*z + c;
    double r[16]; hg_affine3_mul(rot, m, r);
    memcpy(m, r, 16 * sizeof(double));
}

HGPoint3 hg_affine3_apply(const double m[16], HGPoint3 p) {
    double x = m[0]*p.x + m[1]*p.y + m[2]*p.z  + m[3];
    double y = m[4]*p.x + m[5]*p.y + m[6]*p.z  + m[7];
    double z = m[8]*p.x + m[9]*p.y + m[10]*p.z + m[11];
    return hg_v3(x, y, z);
}

/* ============================================================
 *  SECTION 11: BEZIER CURVES (de Casteljau)
 * ============================================================ */

/* Evaluate Bezier curve at parameter t using de Casteljau */
void hg_bezier_eval(const double *ctrl, int n_ctrl, int dim, double t,
                     double *out) {
    double tmp[HALA_GEOM_MAX_CTRL * 3];
    memcpy(tmp, ctrl, n_ctrl * dim * sizeof(double));
    for (int r = 1; r < n_ctrl; r++)
        for (int i = 0; i < n_ctrl - r; i++)
            for (int d = 0; d < dim; d++)
                tmp[i*dim+d] = (1.0-t)*tmp[i*dim+d] + t*tmp[(i+1)*dim+d];
    for (int d = 0; d < dim; d++)
        out[d] = tmp[d];
}

/* Bezier derivative at t */
void hg_bezier_deriv(const double *ctrl, int n_ctrl, int dim, double t,
                      double *out) {
    if (n_ctrl < 2) { for (int d = 0; d < dim; d++) out[d] = 0; return; }
    double dctrl[HALA_GEOM_MAX_CTRL * 3];
    int nd = n_ctrl - 1;
    for (int i = 0; i < nd; i++)
        for (int d = 0; d < dim; d++)
            dctrl[i*dim+d] = (double)nd * (ctrl[(i+1)*dim+d] - ctrl[i*dim+d]);
    hg_bezier_eval(dctrl, nd, dim, t, out);
}

/* Split Bezier at t into two curves */
void hg_bezier_split(const double *ctrl, int n_ctrl, int dim, double t,
                      double *left, double *right) {
    double tmp[HALA_GEOM_MAX_CTRL * HALA_GEOM_MAX_CTRL * 3];
    memcpy(tmp, ctrl, n_ctrl * dim * sizeof(double));
    /* Store de Casteljau pyramid */
    for (int d = 0; d < dim; d++)
        left[d] = ctrl[d];
    for (int d = 0; d < dim; d++)
        right[(n_ctrl-1)*dim+d] = ctrl[(n_ctrl-1)*dim+d];

    double cur[HALA_GEOM_MAX_CTRL * 3];
    memcpy(cur, ctrl, n_ctrl * dim * sizeof(double));
    for (int d = 0; d < dim; d++) left[d] = cur[d];
    for (int d = 0; d < dim; d++) right[(n_ctrl-1)*dim+d] = cur[(n_ctrl-1)*dim+d];

    for (int r = 1; r < n_ctrl; r++) {
        for (int i = 0; i < n_ctrl - r; i++)
            for (int d = 0; d < dim; d++)
                cur[i*dim+d] = (1.0-t)*cur[i*dim+d] + t*cur[(i+1)*dim+d];
        for (int d = 0; d < dim; d++)
            left[r*dim+d] = cur[d];
        for (int d = 0; d < dim; d++)
            right[(n_ctrl-1-r)*dim+d] = cur[(n_ctrl-1-r)*dim+d];
    }
}

/* Approximate Bezier arc length by subdivision */
double hg_bezier_arc_length(const double *ctrl, int n_ctrl, int dim, int steps) {
    double len = 0;
    double prev[3], cur[3];
    hg_bezier_eval(ctrl, n_ctrl, dim, 0.0, prev);
    for (int i = 1; i <= steps; i++) {
        double t = (double)i / steps;
        hg_bezier_eval(ctrl, n_ctrl, dim, t, cur);
        double d2 = 0;
        for (int d = 0; d < dim; d++) d2 += (cur[d]-prev[d])*(cur[d]-prev[d]);
        len += sqrt(d2);
        memcpy(prev, cur, dim * sizeof(double));
    }
    return len;
}

/* ============================================================
 *  SECTION 12: B-SPLINE / NURBS (Cox-de Boor)
 * ============================================================ */

/* Find knot span index */
static int hg_bspline_find_span(const double *knots, int n_knots, int degree,
                                 int n_ctrl, double t) {
    if (t >= knots[n_ctrl]) return n_ctrl - 1;
    if (t <= knots[degree]) return degree;
    int lo = degree, hi = n_ctrl;
    int mid = (lo + hi) / 2;
    while (t < knots[mid] || t >= knots[mid+1]) {
        if (t < knots[mid]) hi = mid;
        else lo = mid;
        mid = (lo + hi) / 2;
    }
    return mid;
}

/* Compute basis functions */
static void hg_bspline_basis(const double *knots, int span, int degree,
                              double t, double *N) {
    double left[32], right[32];
    N[0] = 1.0;
    for (int j = 1; j <= degree; j++) {
        left[j]  = t - knots[span+1-j];
        right[j] = knots[span+j] - t;
        double saved = 0.0;
        for (int r = 0; r < j; r++) {
            double denom = right[r+1] + left[j-r];
            double temp = (fabs(denom) < HALA_GEOM_EPS) ? 0.0 : N[r] / denom;
            N[r] = saved + right[r+1] * temp;
            saved = left[j-r] * temp;
        }
        N[j] = saved;
    }
}

/* Evaluate B-spline (non-rational) */
void hg_bspline_eval(const double *ctrl, const double *knots,
                      int n_ctrl, int n_knots, int degree, int dim,
                      double t, double *out) {
    int span = hg_bspline_find_span(knots, n_knots, degree, n_ctrl, t);
    double N[32];
    hg_bspline_basis(knots, span, degree, t, N);
    for (int d = 0; d < dim; d++) out[d] = 0;
    for (int i = 0; i <= degree; i++) {
        int idx = span - degree + i;
        for (int d = 0; d < dim; d++)
            out[d] += N[i] * ctrl[idx*dim+d];
    }
}

/* Evaluate NURBS (rational B-spline) */
void hg_nurbs_eval(const double *ctrl, const double *knots,
                    const double *weights, int n_ctrl, int n_knots,
                    int degree, int dim, double t, double *out) {
    int span = hg_bspline_find_span(knots, n_knots, degree, n_ctrl, t);
    double N[32];
    hg_bspline_basis(knots, span, degree, t, N);
    double wsum = 0;
    for (int d = 0; d < dim; d++) out[d] = 0;
    for (int i = 0; i <= degree; i++) {
        int idx = span - degree + i;
        double w = weights[idx] * N[i];
        wsum += w;
        for (int d = 0; d < dim; d++)
            out[d] += w * ctrl[idx*dim+d];
    }
    if (fabs(wsum) > HALA_GEOM_EPS)
        for (int d = 0; d < dim; d++) out[d] /= wsum;
}

/* B-spline derivative */
void hg_bspline_deriv(const double *ctrl, const double *knots,
                       int n_ctrl, int n_knots, int degree, int dim,
                       double t, double *out) {
    if (degree < 1) { for (int d = 0; d < dim; d++) out[d] = 0; return; }
    double dctrl[HALA_GEOM_MAX_CTRL * 3];
    int nd = n_ctrl - 1;
    for (int i = 0; i < nd; i++) {
        double denom = knots[i+degree+1] - knots[i+1];
        double factor = (fabs(denom) < HALA_GEOM_EPS) ? 0.0 : (double)degree / denom;
        for (int d = 0; d < dim; d++)
            dctrl[i*dim+d] = factor * (ctrl[(i+1)*dim+d] - ctrl[i*dim+d]);
    }
    hg_bspline_eval(dctrl, knots + 1, nd, n_knots - 2, degree - 1, dim, t, out);
}

/* ============================================================
 *  SECTION 13: HERMITE CURVE
 * ============================================================ */

void hg_hermite_eval(const double p0[3], const double p1[3],
                      const double t0[3], const double t1[3],
                      int dim, double t, double *out) {
    double t2 = t*t, t3 = t2*t;
    double h00 = 2*t3 - 3*t2 + 1;
    double h10 = t3 - 2*t2 + t;
    double h01 = -2*t3 + 3*t2;
    double h11 = t3 - t2;
    for (int d = 0; d < dim; d++)
        out[d] = h00*p0[d] + h10*t0[d] + h01*p1[d] + h11*t1[d];
}

void hg_hermite_deriv(const double p0[3], const double p1[3],
                       const double t0[3], const double t1[3],
                       int dim, double t, double *out) {
    double t2 = t*t;
    double dh00 = 6*t2 - 6*t;
    double dh10 = 3*t2 - 4*t + 1;
    double dh01 = -6*t2 + 6*t;
    double dh11 = 3*t2 - 2*t;
    for (int d = 0; d < dim; d++)
        out[d] = dh00*p0[d] + dh10*t0[d] + dh01*p1[d] + dh11*t1[d];
}

/* ============================================================
 *  SECTION 14: CATMULL-ROM SPLINE
 * ============================================================ */

/* Evaluate Catmull-Rom between points p1 and p2 (with neighbors p0, p3) */
void hg_catmullrom_eval(const double p0[3], const double p1[3],
                         const double p2[3], const double p3[3],
                         int dim, double t, double *out) {
    double t2 = t*t, t3 = t2*t;
    for (int d = 0; d < dim; d++) {
        out[d] = 0.5 * ((2.0*p1[d]) +
                         (-p0[d] + p2[d]) * t +
                         (2.0*p0[d] - 5.0*p1[d] + 4.0*p2[d] - p3[d]) * t2 +
                         (-p0[d] + 3.0*p1[d] - 3.0*p2[d] + p3[d]) * t3);
    }
}

/* Evaluate full Catmull-Rom spline with n control points at global t in [0, n-3] */
void hg_catmullrom_spline_eval(const double *pts, int n_pts, int dim,
                                double t, double *out) {
    if (n_pts < 4) { for (int d = 0; d < dim; d++) out[d] = 0; return; }
    int seg = (int)t;
    if (seg < 0) seg = 0;
    if (seg > n_pts - 4) seg = n_pts - 4;
    double lt = t - seg;
    hg_catmullrom_eval(&pts[seg*dim], &pts[(seg+1)*dim],
                        &pts[(seg+2)*dim], &pts[(seg+3)*dim],
                        dim, lt, out);
}

/* ============================================================
 *  SECTION 15: EAR-CLIPPING TRIANGULATION
 * ============================================================ */

static int hg_ear_is_ear(const HGPoint2 *pts, const int *idx, int n, int i) {
    int prev = (i + n - 1) % n;
    int next = (i + 1) % n;
    HGPoint2 a = pts[idx[prev]], b = pts[idx[i]], c = pts[idx[next]];
    double cross = hg_v2_cross(hg_v2_sub(b, a), hg_v2_sub(c, a));
    if (cross <= HALA_GEOM_EPS) return 0; /* not convex */
    HGTri2 tri = {a, b, c};
    for (int j = 0; j < n; j++) {
        if (j == prev || j == i || j == next) continue;
        if (hg_point_in_tri2(pts[idx[j]], tri)) return 0;
    }
    return 1;
}

/* Triangulate simple polygon, writes triangle indices to out_tris.
   Returns number of triangles. */
int hg_ear_clip(const HGPoint2 *pts, int n, int *out_tris) {
    if (n < 3) return 0;
    int *idx = (int *)malloc(n * sizeof(int));
    /* Ensure CCW winding */
    double area = hg_polygon_area_signed(pts, n);
    if (area > 0) {
        for (int i = 0; i < n; i++) idx[i] = i;
    } else {
        for (int i = 0; i < n; i++) idx[i] = n - 1 - i;
    }
    int remaining = n;
    int tri_count = 0;
    int max_iter = n * n; /* safety */
    while (remaining > 2 && max_iter-- > 0) {
        int found = 0;
        for (int i = 0; i < remaining; i++) {
            if (hg_ear_is_ear(pts, idx, remaining, i)) {
                int prev = (i + remaining - 1) % remaining;
                int next = (i + 1) % remaining;
                out_tris[tri_count*3+0] = idx[prev];
                out_tris[tri_count*3+1] = idx[i];
                out_tris[tri_count*3+2] = idx[next];
                tri_count++;
                /* Remove vertex i */
                for (int j = i; j < remaining - 1; j++) idx[j] = idx[j+1];
                remaining--;
                found = 1;
                break;
            }
        }
        if (!found) break;
    }
    free(idx);
    return tri_count;
}

/* ============================================================
 *  SECTION 16: SUTHERLAND-HODGMAN POLYGON CLIPPING
 * ============================================================ */

static int hg_clip_edge(const HGPoint2 *in, int n_in, HGPoint2 *out,
                         HGPoint2 edge_a, HGPoint2 edge_b) {
    if (n_in == 0) return 0;
    int n_out = 0;
    HGPoint2 edge_dir = hg_v2_sub(edge_b, edge_a);
    for (int i = 0; i < n_in; i++) {
        HGPoint2 cur = in[i];
        HGPoint2 prev = in[(i + n_in - 1) % n_in];
        double cur_side  = hg_v2_cross(edge_dir, hg_v2_sub(cur, edge_a));
        double prev_side = hg_v2_cross(edge_dir, hg_v2_sub(prev, edge_a));
        if (prev_side >= 0) {
            if (cur_side >= 0) {
                out[n_out++] = cur;
            } else {
                /* Intersection */
                HGPoint2 d = hg_v2_sub(cur, prev);
                double t = prev_side / (prev_side - cur_side);
                out[n_out++] = hg_v2_add(prev, hg_v2_scale(d, t));
            }
        } else {
            if (cur_side >= 0) {
                HGPoint2 d = hg_v2_sub(cur, prev);
                double t = prev_side / (prev_side - cur_side);
                out[n_out++] = hg_v2_add(prev, hg_v2_scale(d, t));
                out[n_out++] = cur;
            }
        }
    }
    return n_out;
}

/* Clip subject polygon against convex clip polygon.
   Returns number of output vertices. */
int hg_sutherland_hodgman(const HGPoint2 *subject, int n_subj,
                           const HGPoint2 *clip, int n_clip,
                           HGPoint2 *out) {
    HGPoint2 buf1[HALA_GEOM_MAX_PTS], buf2[HALA_GEOM_MAX_PTS];
    memcpy(buf1, subject, n_subj * sizeof(HGPoint2));
    int n = n_subj;
    HGPoint2 *src = buf1, *dst = buf2;
    for (int i = 0; i < n_clip; i++) {
        n = hg_clip_edge(src, n, dst, clip[i], clip[(i+1)%n_clip]);
        if (n == 0) { return 0; }
        HGPoint2 *tmp = src; src = dst; dst = tmp;
    }
    memcpy(out, src, n * sizeof(HGPoint2));
    return n;
}

/* ============================================================
 *  SECTION 17: CLOSEST PAIR OF POINTS (divide and conquer)
 * ============================================================ */

static int hg_cmp_x(const void *a, const void *b) {
    double dx = ((const HGPoint2 *)a)->x - ((const HGPoint2 *)b)->x;
    return (dx < 0) ? -1 : (dx > 0) ? 1 : 0;
}

static int hg_cmp_y(const void *a, const void *b) {
    double dy = ((const HGPoint2 *)a)->y - ((const HGPoint2 *)b)->y;
    return (dy < 0) ? -1 : (dy > 0) ? 1 : 0;
}

static double hg_closest_pair_rec(HGPoint2 *pts, int n,
                                   HGPoint2 *strip_buf) {
    if (n <= 3) {
        double best = DBL_MAX;
        for (int i = 0; i < n; i++)
            for (int j = i+1; j < n; j++) {
                double d = hg_v2_dist(pts[i], pts[j]);
                if (d < best) best = d;
            }
        if (n == 3) {
            /* Sort by y for merge step */
            if (pts[0].y > pts[1].y) { HGPoint2 t = pts[0]; pts[0] = pts[1]; pts[1] = t; }
            if (pts[1].y > pts[2].y) { HGPoint2 t = pts[1]; pts[1] = pts[2]; pts[2] = t; }
            if (pts[0].y > pts[1].y) { HGPoint2 t = pts[0]; pts[0] = pts[1]; pts[1] = t; }
        }
        return best;
    }
    int mid = n / 2;
    double mid_x = pts[mid].x;
    double dl = hg_closest_pair_rec(pts, mid, strip_buf);
    double dr = hg_closest_pair_rec(pts + mid, n - mid, strip_buf);
    double d = (dl < dr) ? dl : dr;

    int ns = 0;
    for (int i = 0; i < n; i++)
        if (fabs(pts[i].x - mid_x) < d)
            strip_buf[ns++] = pts[i];
    qsort(strip_buf, ns, sizeof(HGPoint2), hg_cmp_y);

    for (int i = 0; i < ns; i++)
        for (int j = i+1; j < ns && (strip_buf[j].y - strip_buf[i].y) < d; j++) {
            double dist = hg_v2_dist(strip_buf[i], strip_buf[j]);
            if (dist < d) d = dist;
        }
    return d;
}

double hg_closest_pair(const HGPoint2 *pts, int n) {
    if (n < 2) return DBL_MAX;
    HGPoint2 *sorted = (HGPoint2 *)malloc(n * sizeof(HGPoint2));
    HGPoint2 *strip  = (HGPoint2 *)malloc(n * sizeof(HGPoint2));
    memcpy(sorted, pts, n * sizeof(HGPoint2));
    qsort(sorted, n, sizeof(HGPoint2), hg_cmp_x);
    double result = hg_closest_pair_rec(sorted, n, strip);
    free(sorted);
    free(strip);
    return result;
}

/* ============================================================
 *  SECTION 18: K-D TREE (2D)
 * ============================================================ */

static HalaKDNode *hg_kd_build_rec(HalaKDNode *pool, int *pool_idx,
                                    HGPoint2 *pts, int n, int depth) {
    if (n <= 0) return NULL;
    int axis = depth % 2;
    /* Partial sort to find median */
    for (int i = 0; i < n; i++)
        for (int j = i+1; j < n; j++) {
            double vi = (axis == 0) ? pts[i].x : pts[i].y;
            double vj = (axis == 0) ? pts[j].x : pts[j].y;
            if (vj < vi) { HGPoint2 t = pts[i]; pts[i] = pts[j]; pts[j] = t; }
        }
    int mid = n / 2;
    HalaKDNode *node = &pool[(*pool_idx)++];
    node->point[0] = pts[mid].x;
    node->point[1] = pts[mid].y;
    node->axis = axis;
    node->left  = hg_kd_build_rec(pool, pool_idx, pts, mid, depth+1);
    node->right = hg_kd_build_rec(pool, pool_idx, pts+mid+1, n-mid-1, depth+1);
    return node;
}

HalaKDTree hg_kd_build(HGPoint2 *pts, int n) {
    HalaKDTree tree;
    tree.pool = (HalaKDNode *)calloc(n, sizeof(HalaKDNode));
    tree.pool_size = n;
    int idx = 0;
    tree.root = hg_kd_build_rec(tree.pool, &idx, pts, n, 0);
    return tree;
}

void hg_kd_free(HalaKDTree *tree) {
    free(tree->pool);
    tree->pool = NULL;
    tree->root = NULL;
}

static void hg_kd_nearest_rec(HalaKDNode *node, double qx, double qy,
                                double *best_dist2, double *best_pt) {
    if (!node) return;
    double dx = qx - node->point[0];
    double dy = qy - node->point[1];
    double d2 = dx*dx + dy*dy;
    if (d2 < *best_dist2) {
        *best_dist2 = d2;
        best_pt[0] = node->point[0];
        best_pt[1] = node->point[1];
    }
    double diff = (node->axis == 0) ? dx : dy;
    HalaKDNode *first  = (diff < 0) ? node->left : node->right;
    HalaKDNode *second = (diff < 0) ? node->right : node->left;
    hg_kd_nearest_rec(first, qx, qy, best_dist2, best_pt);
    if (diff * diff < *best_dist2)
        hg_kd_nearest_rec(second, qx, qy, best_dist2, best_pt);
}

HGPoint2 hg_kd_nearest(HalaKDTree *tree, HGPoint2 query) {
    double best_dist2 = DBL_MAX;
    double best_pt[2] = {0, 0};
    hg_kd_nearest_rec(tree->root, query.x, query.y, &best_dist2, best_pt);
    return hg_v2(best_pt[0], best_pt[1]);
}

/* ============================================================
 *  SECTION 19: DELAUNAY TRIANGULATION (Bowyer-Watson)
 * ============================================================ */

typedef struct {
    int v[3];       /* vertex indices */
    int adj[3];     /* adjacent triangle indices (-1 = none) */
    int alive;
} HGDelTri;

/* Circumcircle test: is point p inside circumcircle of triangle (a,b,c)? */
static int hg_in_circumcircle(HGPoint2 a, HGPoint2 b, HGPoint2 c, HGPoint2 p) {
    double ax = a.x - p.x, ay = a.y - p.y;
    double bx = b.x - p.x, by = b.y - p.y;
    double cx = c.x - p.x, cy = c.y - p.y;
    double det = ax*(by*( cx*cx+cy*cy) - cy*(bx*bx+by*by))
               - ay*(bx*( cx*cx+cy*cy) - cx*(bx*bx+by*by))
               + (ax*ax+ay*ay)*(bx*cy - by*cx);
    return det > 0;
}

/* Simple Bowyer-Watson Delaunay triangulation.
   pts: input points, n: count
   out_tris: output triangle vertex indices (3 ints per triangle)
   Returns number of triangles. */
int hg_delaunay(const HGPoint2 *pts, int n, int *out_tris) {
    if (n < 3) return 0;

    /* Find bounding box and create super-triangle */
    double minx = pts[0].x, maxx = pts[0].x;
    double miny = pts[0].y, maxy = pts[0].y;
    for (int i = 1; i < n; i++) {
        if (pts[i].x < minx) minx = pts[i].x;
        if (pts[i].x > maxx) maxx = pts[i].x;
        if (pts[i].y < miny) miny = pts[i].y;
        if (pts[i].y > maxy) maxy = pts[i].y;
    }
    double dx = maxx - minx, dy = maxy - miny;
    double dmax = (dx > dy) ? dx : dy;
    double midx = (minx + maxx) * 0.5, midy = (miny + maxy) * 0.5;

    /* Allocate working arrays: points + 3 super-triangle vertices */
    int total_pts = n + 3;
    HGPoint2 *all_pts = (HGPoint2 *)malloc(total_pts * sizeof(HGPoint2));
    memcpy(all_pts, pts, n * sizeof(HGPoint2));
    all_pts[n]   = hg_v2(midx - 20*dmax, midy - dmax);
    all_pts[n+1] = hg_v2(midx, midy + 20*dmax);
    all_pts[n+2] = hg_v2(midx + 20*dmax, midy - dmax);

    int max_tris = n * 4 + 10;
    HGDelTri *tris = (HGDelTri *)calloc(max_tris, sizeof(HGDelTri));
    int n_tris = 0;

    /* Initial super-triangle */
    tris[0].v[0] = n; tris[0].v[1] = n+1; tris[0].v[2] = n+2;
    tris[0].alive = 1;
    n_tris = 1;

    int *bad = (int *)malloc(max_tris * sizeof(int));
    int *edges = (int *)malloc(max_tris * 6 * sizeof(int)); /* pairs */

    for (int pi = 0; pi < n; pi++) {
        HGPoint2 p = all_pts[pi];
        int n_bad = 0;

        /* Find all triangles whose circumcircle contains p */
        for (int ti = 0; ti < n_tris; ti++) {
            if (!tris[ti].alive) continue;
            HGPoint2 a = all_pts[tris[ti].v[0]];
            HGPoint2 b = all_pts[tris[ti].v[1]];
            HGPoint2 c = all_pts[tris[ti].v[2]];
            if (hg_in_circumcircle(a, b, c, p))
                bad[n_bad++] = ti;
        }

        /* Find boundary edges of the polygonal hole */
        int n_edges = 0;
        for (int bi = 0; bi < n_bad; bi++) {
            int ti = bad[bi];
            for (int e = 0; e < 3; e++) {
                int ea = tris[ti].v[e];
                int eb = tris[ti].v[(e+1)%3];
                int shared = 0;
                for (int bj = 0; bj < n_bad; bj++) {
                    if (bi == bj) continue;
                    int tj = bad[bj];
                    for (int f = 0; f < 3; f++) {
                        int fa = tris[tj].v[f];
                        int fb = tris[tj].v[(f+1)%3];
                        if ((ea == fa && eb == fb) || (ea == fb && eb == fa)) {
                            shared = 1; break;
                        }
                    }
                    if (shared) break;
                }
                if (!shared) {
                    edges[n_edges*2]   = ea;
                    edges[n_edges*2+1] = eb;
                    n_edges++;
                }
            }
        }

        /* Remove bad triangles */
        for (int bi = 0; bi < n_bad; bi++)
            tris[bad[bi]].alive = 0;

        /* Create new triangles from boundary edges to new point */
        for (int ei = 0; ei < n_edges; ei++) {
            if (n_tris >= max_tris) break;
            tris[n_tris].v[0] = edges[ei*2];
            tris[n_tris].v[1] = edges[ei*2+1];
            tris[n_tris].v[2] = pi;
            tris[n_tris].alive = 1;
            n_tris++;
        }
    }

    /* Collect triangles that don't reference super-triangle vertices */
    int count = 0;
    for (int ti = 0; ti < n_tris; ti++) {
        if (!tris[ti].alive) continue;
        if (tris[ti].v[0] >= n || tris[ti].v[1] >= n || tris[ti].v[2] >= n)
            continue;
        out_tris[count*3+0] = tris[ti].v[0];
        out_tris[count*3+1] = tris[ti].v[1];
        out_tris[count*3+2] = tris[ti].v[2];
        count++;
    }

    free(all_pts);
    free(tris);
    free(bad);
    free(edges);
    return count;
}

/* ============================================================
 *  SECTION 20: VORONOI DIAGRAM (from Delaunay dual)
 * ============================================================ */

/* Compute circumcenter of triangle */
static HGPoint2 hg_circumcenter(HGPoint2 a, HGPoint2 b, HGPoint2 c) {
    double ax = a.x, ay = a.y;
    double bx = b.x, by = b.y;
    double cx = c.x, cy = c.y;
    double D = 2.0 * (ax*(by-cy) + bx*(cy-ay) + cx*(ay-by));
    if (fabs(D) < HALA_GEOM_EPS) return hg_v2((ax+bx+cx)/3, (ay+by+cy)/3);
    double ux = ((ax*ax+ay*ay)*(by-cy) + (bx*bx+by*by)*(cy-ay) + (cx*cx+cy*cy)*(ay-by)) / D;
    double uy = ((ax*ax+ay*ay)*(cx-bx) + (bx*bx+by*by)*(ax-cx) + (cx*cx+cy*cy)*(bx-ax)) / D;
    return hg_v2(ux, uy);
}

/* Compute Voronoi vertices from Delaunay triangulation.
   del_tris: triangle indices from hg_delaunay, n_tris: count
   pts: original points
   out_voronoi_verts: circumcenters (one per triangle)
   Returns number of Voronoi vertices. */
int hg_voronoi_vertices(const HGPoint2 *pts, const int *del_tris, int n_tris,
                         HGPoint2 *out_voronoi_verts) {
    for (int i = 0; i < n_tris; i++) {
        HGPoint2 a = pts[del_tris[i*3+0]];
        HGPoint2 b = pts[del_tris[i*3+1]];
        HGPoint2 c = pts[del_tris[i*3+2]];
        out_voronoi_verts[i] = hg_circumcenter(a, b, c);
    }
    return n_tris;
}

/* ============================================================
 *  SECTION 21: MINIMUM BOUNDING RECTANGLE (rotating calipers)
 * ============================================================ */

/* Minimum area bounding rectangle of a convex hull.
   hull: convex hull vertices (CCW), n: count
   out_corners: 4 corners of the rectangle
   Returns area. */
double hg_min_bounding_rect(const HGPoint2 *hull, int n, HGPoint2 *out_corners) {
    if (n < 3) {
        if (n == 2) {
            out_corners[0] = hull[0]; out_corners[1] = hull[1];
            out_corners[2] = hull[1]; out_corners[3] = hull[0];
            return 0;
        }
        if (n == 1) { for (int i = 0; i < 4; i++) out_corners[i] = hull[0]; return 0; }
        return 0;
    }

    double best_area = DBL_MAX;
    for (int i = 0; i < n; i++) {
        HGPoint2 edge = hg_v2_sub(hull[(i+1)%n], hull[i]);
        double len = hg_v2_len(edge);
        if (len < HALA_GEOM_EPS) continue;
        HGPoint2 ex = hg_v2_scale(edge, 1.0/len);
        HGPoint2 ey = hg_v2(-ex.y, ex.x);

        double min_x = DBL_MAX, max_x = -DBL_MAX;
        double min_y = DBL_MAX, max_y = -DBL_MAX;
        for (int j = 0; j < n; j++) {
            HGPoint2 d = hg_v2_sub(hull[j], hull[i]);
            double px = hg_v2_dot(d, ex);
            double py = hg_v2_dot(d, ey);
            if (px < min_x) min_x = px;
            if (px > max_x) max_x = px;
            if (py < min_y) min_y = py;
            if (py > max_y) max_y = py;
        }
        double area = (max_x - min_x) * (max_y - min_y);
        if (area < best_area) {
            best_area = area;
            HGPoint2 origin = hull[i];
            out_corners[0] = hg_v2_add(origin, hg_v2_add(hg_v2_scale(ex, min_x), hg_v2_scale(ey, min_y)));
            out_corners[1] = hg_v2_add(origin, hg_v2_add(hg_v2_scale(ex, max_x), hg_v2_scale(ey, min_y)));
            out_corners[2] = hg_v2_add(origin, hg_v2_add(hg_v2_scale(ex, max_x), hg_v2_scale(ey, max_y)));
            out_corners[3] = hg_v2_add(origin, hg_v2_add(hg_v2_scale(ex, min_x), hg_v2_scale(ey, max_y)));
        }
    }
    return best_area;
}

/* ============================================================
 *  SECTION 22: POLYGON OFFSET (simple parallel offset)
 * ============================================================ */

/* Offset a simple polygon by distance d (positive = outward for CCW).
   Returns number of output vertices. */
int hg_polygon_offset(const HGPoint2 *pts, int n, double d, HGPoint2 *out) {
    if (n < 3) return 0;
    for (int i = 0; i < n; i++) {
        int prev = (i + n - 1) % n;
        int next = (i + 1) % n;
        HGPoint2 e1 = hg_v2_norm(hg_v2_sub(pts[i], pts[prev]));
        HGPoint2 e2 = hg_v2_norm(hg_v2_sub(pts[next], pts[i]));
        /* Normals (left-hand for CCW) */
        HGPoint2 n1 = hg_v2(-e1.y, e1.x);
        HGPoint2 n2 = hg_v2(-e2.y, e2.x);
        /* Bisector */
        HGPoint2 bisect = hg_v2_add(n1, n2);
        double bl = hg_v2_len(bisect);
        if (bl < HALA_GEOM_EPS) {
            out[i] = hg_v2_add(pts[i], hg_v2_scale(n1, d));
        } else {
            bisect = hg_v2_scale(bisect, 1.0/bl);
            double cos_half = hg_v2_dot(bisect, n1);
            if (fabs(cos_half) < HALA_GEOM_EPS) cos_half = 1.0;
            out[i] = hg_v2_add(pts[i], hg_v2_scale(bisect, d / cos_half));
        }
    }
    return n;
}

/* ============================================================
 *  SECTION 23: MINKOWSKI SUM (convex polygons)
 * ============================================================ */

/* Minkowski sum of two convex polygons (both CCW).
   Returns number of output vertices. */
int hg_minkowski_sum(const HGPoint2 *P, int np, const HGPoint2 *Q, int nq,
                      HGPoint2 *out) {
    /* Find bottom-most points */
    int pi = 0, qi = 0;
    for (int i = 1; i < np; i++)
        if (P[i].y < P[pi].y || (P[i].y == P[pi].y && P[i].x < P[pi].x)) pi = i;
    for (int i = 1; i < nq; i++)
        if (Q[i].y < Q[qi].y || (Q[i].y == Q[qi].y && Q[i].x < Q[qi].x)) qi = i;

    int n_out = 0;
    int i = 0, j = 0;
    while (i < np || j < nq) {
        int ci = (pi + i) % np;
        int cj = (qi + j) % nq;
        out[n_out++] = hg_v2_add(P[ci], Q[cj]);

        int ni = (pi + i + 1) % np;
        int nj = (qi + j + 1) % nq;
        HGPoint2 ep = hg_v2_sub(P[ni], P[ci]);
        HGPoint2 eq = hg_v2_sub(Q[nj], Q[cj]);
        double cross = hg_v2_cross(ep, eq);

        if (i >= np) { j++; }
        else if (j >= nq) { i++; }
        else if (cross > 0) { i++; }
        else if (cross < 0) { j++; }
        else { i++; j++; }
    }
    return n_out;
}

/* ============================================================
 *  SECTION 24: MESH OPERATIONS
 * ============================================================ */

/* Compute face normal for a triangle mesh face */
HGPoint3 hg_mesh_face_normal(const HGPoint3 *verts, int i0, int i1, int i2) {
    HGPoint3 e1 = hg_v3_sub(verts[i1], verts[i0]);
    HGPoint3 e2 = hg_v3_sub(verts[i2], verts[i0]);
    return hg_v3_norm(hg_v3_cross(e1, e2));
}

/* Compute vertex normals by averaging adjacent face normals.
   faces: n_faces*3 indices, verts: n_verts vertices
   out_normals: n_verts normals */
void hg_mesh_vertex_normals(const HGPoint3 *verts, int n_verts,
                             const int *faces, int n_faces,
                             HGPoint3 *out_normals) {
    for (int i = 0; i < n_verts; i++)
        out_normals[i] = hg_v3(0, 0, 0);
    for (int f = 0; f < n_faces; f++) {
        int i0 = faces[f*3], i1 = faces[f*3+1], i2 = faces[f*3+2];
        HGPoint3 fn = hg_mesh_face_normal(verts, i0, i1, i2);
        out_normals[i0] = hg_v3_add(out_normals[i0], fn);
        out_normals[i1] = hg_v3_add(out_normals[i1], fn);
        out_normals[i2] = hg_v3_add(out_normals[i2], fn);
    }
    for (int i = 0; i < n_verts; i++)
        out_normals[i] = hg_v3_norm(out_normals[i]);
}

/* Mesh surface area */
double hg_mesh_surface_area(const HGPoint3 *verts, const int *faces, int n_faces) {
    double area = 0;
    for (int f = 0; f < n_faces; f++) {
        HGTri3 t;
        t.p1 = verts[faces[f*3]];
        t.p2 = verts[faces[f*3+1]];
        t.p3 = verts[faces[f*3+2]];
        area += hg_tri3_area(t);
    }
    return area;
}

/* Mesh volume (closed manifold, signed) */
double hg_mesh_volume(const HGPoint3 *verts, const int *faces, int n_faces) {
    double vol = 0;
    for (int f = 0; f < n_faces; f++) {
        HGPoint3 a = verts[faces[f*3]];
        HGPoint3 b = verts[faces[f*3+1]];
        HGPoint3 c = verts[faces[f*3+2]];
        vol += hg_v3_dot(a, hg_v3_cross(b, c));
    }
    return fabs(vol) / 6.0;
}

/* Mesh AABB */
HGAABB3 hg_mesh_aabb(const HGPoint3 *verts, int n_verts) {
    HGAABB3 box;
    box.min_pt = box.max_pt = verts[0];
    for (int i = 1; i < n_verts; i++) {
        if (verts[i].x < box.min_pt.x) box.min_pt.x = verts[i].x;
        if (verts[i].y < box.min_pt.y) box.min_pt.y = verts[i].y;
        if (verts[i].z < box.min_pt.z) box.min_pt.z = verts[i].z;
        if (verts[i].x > box.max_pt.x) box.max_pt.x = verts[i].x;
        if (verts[i].y > box.max_pt.y) box.max_pt.y = verts[i].y;
        if (verts[i].z > box.max_pt.z) box.max_pt.z = verts[i].z;
    }
    return box;
}

/* Laplacian smoothing (one iteration) */
void hg_mesh_laplacian_smooth(HGPoint3 *verts, int n_verts,
                               const int *faces, int n_faces,
                               double lambda) {
    HGPoint3 *new_verts = (HGPoint3 *)malloc(n_verts * sizeof(HGPoint3));
    int *counts = (int *)calloc(n_verts, sizeof(int));
    HGPoint3 *sums = (HGPoint3 *)calloc(n_verts, sizeof(HGPoint3));

    for (int f = 0; f < n_faces; f++) {
        int i0 = faces[f*3], i1 = faces[f*3+1], i2 = faces[f*3+2];
        sums[i0] = hg_v3_add(sums[i0], hg_v3_add(verts[i1], verts[i2]));
        sums[i1] = hg_v3_add(sums[i1], hg_v3_add(verts[i0], verts[i2]));
        sums[i2] = hg_v3_add(sums[i2], hg_v3_add(verts[i0], verts[i1]));
        counts[i0] += 2; counts[i1] += 2; counts[i2] += 2;
    }

    for (int i = 0; i < n_verts; i++) {
        if (counts[i] > 0) {
            HGPoint3 avg = hg_v3_scale(sums[i], 1.0 / counts[i]);
            new_verts[i] = hg_v3_lerp(verts[i], avg, lambda);
        } else {
            new_verts[i] = verts[i];
        }
    }
    memcpy(verts, new_verts, n_verts * sizeof(HGPoint3));
    free(new_verts);
    free(counts);
    free(sums);
}

/* ============================================================
 *  SECTION 25: UTILITY - CIRCUMSCRIBED / INSCRIBED CIRCLES
 * ============================================================ */

/* Circumscribed circle of triangle */
HGCircle hg_tri2_circumcircle(HGTri2 t) {
    HGCircle c;
    HGPoint2 cc = hg_circumcenter(t.p1, t.p2, t.p3);
    c.center = cc;
    c.radius = hg_v2_dist(cc, t.p1);
    return c;
}

/* Inscribed circle of triangle */
HGCircle hg_tri2_incircle(HGTri2 t) {
    double a = hg_v2_dist(t.p2, t.p3);
    double b = hg_v2_dist(t.p1, t.p3);
    double c = hg_v2_dist(t.p1, t.p2);
    double s = a + b + c;
    HGCircle circle;
    if (s < HALA_GEOM_EPS) {
        circle.center = t.p1;
        circle.radius = 0;
        return circle;
    }
    circle.center = hg_v2((a*t.p1.x + b*t.p2.x + c*t.p3.x) / s,
                           (a*t.p1.y + b*t.p2.y + c*t.p3.y) / s);
    double semi = s * 0.5;
    double area = hg_tri2_area(t);
    circle.radius = area / semi;
    return circle;
}

/* Smallest enclosing circle (Welzl's algorithm, iterative) */
static HGCircle hg_make_circle_1(HGPoint2 p) {
    HGCircle c; c.center = p; c.radius = 0; return c;
}
static HGCircle hg_make_circle_2(HGPoint2 a, HGPoint2 b) {
    HGCircle c;
    c.center = hg_v2((a.x+b.x)*0.5, (a.y+b.y)*0.5);
    c.radius = hg_v2_dist(a, b) * 0.5;
    return c;
}
static HGCircle hg_make_circle_3(HGPoint2 a, HGPoint2 b, HGPoint2 c) {
    HGTri2 t = {a, b, c};
    return hg_tri2_circumcircle(t);
}

static HGCircle hg_welzl_rec(HGPoint2 *pts, int n, HGPoint2 *R, int r) {
    if (n == 0 || r == 3) {
        if (r == 0) return hg_make_circle_1(hg_v2(0,0));
        if (r == 1) return hg_make_circle_1(R[0]);
        if (r == 2) return hg_make_circle_2(R[0], R[1]);
        return hg_make_circle_3(R[0], R[1], R[2]);
    }
    int idx = n - 1;
    HGPoint2 p = pts[idx];
    HGCircle c = hg_welzl_rec(pts, n - 1, R, r);
    if (hg_v2_dist(p, c.center) <= c.radius + 1e-10)
        return c;
    R[r] = p;
    return hg_welzl_rec(pts, n - 1, R, r + 1);
}

HGCircle hg_smallest_enclosing_circle(const HGPoint2 *pts, int n) {
    HGPoint2 *shuffled = (HGPoint2 *)malloc(n * sizeof(HGPoint2));
    memcpy(shuffled, pts, n * sizeof(HGPoint2));
    /* Simple shuffle */
    for (int i = n - 1; i > 0; i--) {
        int j = (int)((double)rand() / RAND_MAX * i);
        if (j < 0) j = 0; if (j >= n) j = n-1;
        HGPoint2 tmp = shuffled[i]; shuffled[i] = shuffled[j]; shuffled[j] = tmp;
    }
    HGPoint2 R[3];
    HGCircle c = hg_welzl_rec(shuffled, n, R, 0);
    free(shuffled);
    return c;
}
