#define HALA_BUILDING
#include "hala_geom.h"
#include "hala_memory.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ══════════════════════════════════════════════════════════════════
 *  Static helpers
 * ══════════════════════════════════════════════════════════════════ */

static double sinc(double x)
{
    if (fabs(x) < 1e-12) return 1.0;
    double px = M_PI * x;
    return sin(px) / px;
}

static void mat3x3_mul_mat(const double a[3][3], const double b[3][3], double out[3][3])
{
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            out[i][j] = 0.0;
            for (int k = 0; k < 3; k++)
                out[i][j] += a[i][k] * b[k][j];
        }
}

/* 3x3 inverse via adjugate/cofactor method. Returns determinant. */
static double mat3x3_inv(const double m[3][3], double inv[3][3])
{
    double c00 = m[1][1]*m[2][2] - m[1][2]*m[2][1];
    double c01 = m[1][2]*m[2][0] - m[1][0]*m[2][2];
    double c02 = m[1][0]*m[2][1] - m[1][1]*m[2][0];

    double det = m[0][0]*c00 + m[0][1]*c01 + m[0][2]*c02;
    if (fabs(det) < 1e-15) {
        /* Singular - return identity */
        memset(inv, 0, sizeof(double)*9);
        inv[0][0] = inv[1][1] = inv[2][2] = 1.0;
        return 0.0;
    }

    double inv_det = 1.0 / det;

    inv[0][0] = c00 * inv_det;
    inv[0][1] = (m[0][2]*m[2][1] - m[0][1]*m[2][2]) * inv_det;
    inv[0][2] = (m[0][1]*m[1][2] - m[0][2]*m[1][1]) * inv_det;

    inv[1][0] = c01 * inv_det;
    inv[1][1] = (m[0][0]*m[2][2] - m[0][2]*m[2][0]) * inv_det;
    inv[1][2] = (m[0][2]*m[1][0] - m[0][0]*m[1][2]) * inv_det;

    inv[2][0] = c02 * inv_det;
    inv[2][1] = (m[0][1]*m[2][0] - m[0][0]*m[2][1]) * inv_det;
    inv[2][2] = (m[0][0]*m[1][1] - m[0][1]*m[1][0]) * inv_det;

    return det;
}

static hala_geom_transform_t make_base_transform(hala_geom_type_t type)
{
    hala_geom_transform_t t;
    memset(&t, 0, sizeof(t));
    t.type = type;
    t.matrix[0][0] = 1.0; t.matrix[1][1] = 1.0; t.matrix[2][2] = 1.0;
    t.inv_matrix[0][0] = 1.0; t.inv_matrix[1][1] = 1.0; t.inv_matrix[2][2] = 1.0;
    t.inv_valid = false;
    t.interp = HALA_INTERP_BILINEAR;
    t.border = HALA_BORDER_ZERO;
    t.border_value = 0.0;
    return t;
}

/* ══════════════════════════════════════════════════════════════════
 *  1. Interpolation strategy table
 * ══════════════════════════════════════════════════════════════════ */

static const hala_interp_strategy_t s_interp_table[7] = {
    { HALA_INTERP_NEAREST,  "nearest",  1, true,  true  },
    { HALA_INTERP_BILINEAR, "bilinear", 1, true,  true  },
    { HALA_INTERP_BICUBIC,  "bicubic",  2, true,  true  },
    { HALA_INTERP_LANCZOS2, "lanczos2", 2, true,  true  },
    { HALA_INTERP_LANCZOS3, "lanczos3", 3, true,  true  },
    { HALA_INTERP_BSPLINE,  "bspline",  2, true,  false },
    { HALA_INTERP_AREA,     "area",     1, false, false },
};

const hala_interp_strategy_t* hala_interp_get_info(hala_interp_method_t method)
{
    if (method < 0 || method >= HALA_INTERP_COUNT) return NULL;
    return &s_interp_table[method];
}

/* ══════════════════════════════════════════════════════════════════
 *  2. Interpolation kernels
 * ══════════════════════════════════════════════════════════════════ */

double hala_interp_kernel(hala_interp_method_t method, double x)
{
    double ax = fabs(x);

    switch (method) {
    case HALA_INTERP_NEAREST:
        return (ax < 0.5) ? 1.0 : (ax == 0.5 ? 0.5 : 0.0);

    case HALA_INTERP_BILINEAR:
        return (ax < 1.0) ? (1.0 - ax) : 0.0;

    case HALA_INTERP_BICUBIC: {
        /* Catmull-Rom / Keys cubic, a = -0.5 */
        if (ax < 1.0)
            return 1.5*ax*ax*ax - 2.5*ax*ax + 1.0;
        else if (ax < 2.0)
            return -0.5*ax*ax*ax + 2.5*ax*ax - 4.0*ax + 2.0;
        return 0.0;
    }

    case HALA_INTERP_LANCZOS2:
        return (ax < 2.0) ? sinc(x) * sinc(x / 2.0) : 0.0;

    case HALA_INTERP_LANCZOS3:
        return (ax < 3.0) ? sinc(x) * sinc(x / 3.0) : 0.0;

    case HALA_INTERP_BSPLINE: {
        /* Cubic B-spline */
        if (ax < 1.0)
            return (4.0 - 6.0*ax*ax + 3.0*ax*ax*ax) / 6.0;
        else if (ax < 2.0) {
            double t = 2.0 - ax;
            return (t * t * t) / 6.0;
        }
        return 0.0;
    }

    case HALA_INTERP_AREA:
        /* Area kernel: box filter of width 1 */
        return (ax < 0.5) ? 1.0 : (ax == 0.5 ? 0.5 : 0.0);

    default:
        return 0.0;
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  3. Border handling
 * ══════════════════════════════════════════════════════════════════ */

int64_t hala_border_index(int64_t idx, int64_t size, hala_border_mode_t mode)
{
    if (size <= 0) return 0;
    if (idx >= 0 && idx < size) return idx;

    switch (mode) {
    case HALA_BORDER_ZERO:
    case HALA_BORDER_CONSTANT:
        return -1; /* Caller should use zero/constant */

    case HALA_BORDER_CLAMP:
        if (idx < 0) return 0;
        return size - 1;

    case HALA_BORDER_REFLECT: {
        /* Reflect: mirror at boundaries */
        if (size == 1) return 0;
        int64_t period = 2 * (size - 1);
        int64_t r = idx % period;
        if (r < 0) r += period;
        return (r < size) ? r : (period - r);
    }

    case HALA_BORDER_WRAP: {
        int64_t r = idx % size;
        if (r < 0) r += size;
        return r;
    }

    default:
        return -1;
    }
}

/* ══════════════════════════════════════════════════════════════════
 *  4. Transform creation functions
 * ══════════════════════════════════════════════════════════════════ */

hala_geom_transform_t hala_geom_identity(void)
{
    return make_base_transform(HALA_GEOM_IDENTITY);
}

hala_geom_transform_t hala_geom_translate(double tx, double ty)
{
    hala_geom_transform_t t = make_base_transform(HALA_GEOM_TRANSLATE);
    t.matrix[0][2] = tx;
    t.matrix[1][2] = ty;
    /* Inverse */
    t.inv_matrix[0][2] = -tx;
    t.inv_matrix[1][2] = -ty;
    t.inv_valid = true;
    return t;
}

hala_geom_transform_t hala_geom_scale(double sx, double sy)
{
    hala_geom_transform_t t = make_base_transform(HALA_GEOM_SCALE);
    t.matrix[0][0] = sx;
    t.matrix[1][1] = sy;
    if (fabs(sx) > 1e-15 && fabs(sy) > 1e-15) {
        t.inv_matrix[0][0] = 1.0 / sx;
        t.inv_matrix[1][1] = 1.0 / sy;
        t.inv_valid = true;
    }
    return t;
}

hala_geom_transform_t hala_geom_scale_center(double sx, double sy, double cx, double cy)
{
    /* T(cx,cy) * S(sx,sy) * T(-cx,-cy) */
    hala_geom_transform_t t = make_base_transform(HALA_GEOM_SCALE);
    t.matrix[0][0] = sx;
    t.matrix[1][1] = sy;
    t.matrix[0][2] = cx * (1.0 - sx);
    t.matrix[1][2] = cy * (1.0 - sy);
    if (fabs(sx) > 1e-15 && fabs(sy) > 1e-15) {
        double isx = 1.0 / sx, isy = 1.0 / sy;
        t.inv_matrix[0][0] = isx;
        t.inv_matrix[1][1] = isy;
        t.inv_matrix[0][2] = cx * (1.0 - isx);
        t.inv_matrix[1][2] = cy * (1.0 - isy);
        t.inv_valid = true;
    }
    return t;
}

hala_geom_transform_t hala_geom_rotate_deg(double angle_deg)
{
    hala_geom_transform_t t = make_base_transform(HALA_GEOM_ROTATE);
    double rad = angle_deg * M_PI / 180.0;
    double c = cos(rad), s = sin(rad);
    t.matrix[0][0] =  c; t.matrix[0][1] = -s;
    t.matrix[1][0] =  s; t.matrix[1][1] =  c;
    /* Inverse is rotation by -angle */
    t.inv_matrix[0][0] =  c; t.inv_matrix[0][1] =  s;
    t.inv_matrix[1][0] = -s; t.inv_matrix[1][1] =  c;
    t.inv_valid = true;
    return t;
}

hala_geom_transform_t hala_geom_rotate_center(double angle_deg, double cx, double cy)
{
    /* T(cx,cy) * R(angle) * T(-cx,-cy) */
    hala_geom_transform_t t = make_base_transform(HALA_GEOM_ROTATE);
    double rad = angle_deg * M_PI / 180.0;
    double c = cos(rad), s = sin(rad);
    t.matrix[0][0] =  c; t.matrix[0][1] = -s;
    t.matrix[1][0] =  s; t.matrix[1][1] =  c;
    t.matrix[0][2] = cx - c*cx + s*cy;
    t.matrix[1][2] = cy - s*cx - c*cy;
    /* Inverse: T(cx,cy) * R(-angle) * T(-cx,-cy) */
    t.inv_matrix[0][0] =  c; t.inv_matrix[0][1] =  s;
    t.inv_matrix[1][0] = -s; t.inv_matrix[1][1] =  c;
    t.inv_matrix[0][2] = cx - c*cx - s*cy;
    t.inv_matrix[1][2] = cy + s*cx - c*cy;
    t.inv_valid = true;
    return t;
}

hala_geom_transform_t hala_geom_shear(double shx, double shy)
{
    hala_geom_transform_t t = make_base_transform(HALA_GEOM_SHEAR);
    t.matrix[0][1] = shx;
    t.matrix[1][0] = shy;
    double det = 1.0 - shx * shy;
    if (fabs(det) > 1e-15) {
        double id = 1.0 / det;
        t.inv_matrix[0][0] =  id;
        t.inv_matrix[0][1] = -shx * id;
        t.inv_matrix[1][0] = -shy * id;
        t.inv_matrix[1][1] =  id;
        t.inv_valid = true;
    }
    return t;
}

hala_geom_transform_t hala_geom_affine(const double m[6])
{
    /* m = [a b tx; c d ty; 0 0 1] row-major: m[0..5] = a,b,tx,c,d,ty */
    hala_geom_transform_t t = make_base_transform(HALA_GEOM_AFFINE);
    t.matrix[0][0] = m[0]; t.matrix[0][1] = m[1]; t.matrix[0][2] = m[2];
    t.matrix[1][0] = m[3]; t.matrix[1][1] = m[4]; t.matrix[1][2] = m[5];
    t.matrix[2][0] = 0.0;  t.matrix[2][1] = 0.0;  t.matrix[2][2] = 1.0;
    mat3x3_inv(t.matrix, t.inv_matrix);
    double det = m[0]*m[4] - m[1]*m[3];
    t.inv_valid = (fabs(det) > 1e-15);
    return t;
}

hala_geom_transform_t hala_geom_perspective(const double m[9])
{
    hala_geom_transform_t t = make_base_transform(HALA_GEOM_PERSPECTIVE);
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            t.matrix[i][j] = m[i*3 + j];
    double det = mat3x3_inv(t.matrix, t.inv_matrix);
    t.inv_valid = (fabs(det) > 1e-15);
    return t;
}

hala_geom_transform_t hala_geom_barrel(
    double k1, double k2, double k3,
    double p1, double p2,
    double cx, double cy)
{
    hala_geom_transform_t t = make_base_transform(HALA_GEOM_BARREL);
    t.k1 = k1; t.k2 = k2; t.k3 = k3;
    t.p1 = p1; t.p2 = p2;
    t.cx = cx; t.cy = cy;
    t.inv_valid = false; /* No closed-form inverse for barrel */
    return t;
}

/* ══════════════════════════════════════════════════════════════════
 *  5. Compose two transforms
 * ══════════════════════════════════════════════════════════════════ */

hala_geom_transform_t hala_geom_compose(
    const hala_geom_transform_t* a,
    const hala_geom_transform_t* b)
{
    hala_geom_transform_t result = make_base_transform(HALA_GEOM_PERSPECTIVE);
    /* result.matrix = b->matrix * a->matrix */
    mat3x3_mul_mat(b->matrix, a->matrix, result.matrix);

    /* If both have valid inverses, compose them too: inv = a_inv * b_inv */
    if (a->inv_valid && b->inv_valid) {
        mat3x3_mul_mat(a->inv_matrix, b->inv_matrix, result.inv_matrix);
        result.inv_valid = true;
    } else {
        double det = mat3x3_inv(result.matrix, result.inv_matrix);
        result.inv_valid = (fabs(det) > 1e-15);
    }

    /* Determine resulting type */
    if (a->type == HALA_GEOM_BARREL || b->type == HALA_GEOM_BARREL) {
        result.type = HALA_GEOM_PERSPECTIVE; /* Can't compose barrel analytically */
    } else if (a->type == HALA_GEOM_PERSPECTIVE || b->type == HALA_GEOM_PERSPECTIVE) {
        result.type = HALA_GEOM_PERSPECTIVE;
    } else {
        result.type = HALA_GEOM_AFFINE;
    }

    result.interp = a->interp;
    result.border = a->border;
    result.border_value = a->border_value;
    return result;
}

/* ══════════════════════════════════════════════════════════════════
 *  6. Invert a transform
 * ══════════════════════════════════════════════════════════════════ */

hala_geom_transform_t hala_geom_invert(const hala_geom_transform_t* t)
{
    hala_geom_transform_t result = *t;

    if (t->type == HALA_GEOM_BARREL) {
        /* Barrel distortion: negate coefficients as approximation */
        result.k1 = -t->k1;
        result.k2 = -t->k2;
        result.k3 = -t->k3;
        result.p1 = -t->p1;
        result.p2 = -t->p2;
        return result;
    }

    if (t->inv_valid) {
        memcpy(result.matrix, t->inv_matrix, sizeof(result.matrix));
        memcpy(result.inv_matrix, t->matrix, sizeof(result.inv_matrix));
        result.inv_valid = true;
    } else {
        double det = mat3x3_inv(t->matrix, result.matrix);
        if (fabs(det) > 1e-15) {
            memcpy(result.inv_matrix, t->matrix, sizeof(result.inv_matrix));
            result.inv_valid = true;
        } else {
            result.inv_valid = false;
        }
    }
    return result;
}

/* ══════════════════════════════════════════════════════════════════
 *  7. Coordinate mapping (forward / inverse)
 * ══════════════════════════════════════════════════════════════════ */

/* Apply barrel distortion to a point relative to center */
static void barrel_distort(const hala_geom_transform_t* t,
                           double x, double y,
                           double* ox, double* oy)
{
    double dx = x - t->cx;
    double dy = y - t->cy;
    double r2 = dx*dx + dy*dy;
    double r4 = r2 * r2;
    double r6 = r4 * r2;
    double radial = 1.0 + t->k1*r2 + t->k2*r4 + t->k3*r6;
    *ox = t->cx + dx * radial + 2.0*t->p1*dx*dy + t->p2*(r2 + 2.0*dx*dx);
    *oy = t->cy + dy * radial + t->p1*(r2 + 2.0*dy*dy) + 2.0*t->p2*dx*dy;
}

/* Iterative inverse of barrel distortion using fixed-point iteration */
static void barrel_undistort(const hala_geom_transform_t* t,
                             double xd, double yd,
                             double* ox, double* oy)
{
    /* Start with distorted point as initial guess */
    double xu = xd, yu = yd;
    for (int iter = 0; iter < 20; iter++) {
        double xr, yr;
        barrel_distort(t, xu, yu, &xr, &yr);
        double ex = xd - xr;
        double ey = yd - yr;
        xu += ex;
        yu += ey;
        if (ex*ex + ey*ey < 1e-12) break;
    }
    *ox = xu;
    *oy = yu;
}

void hala_geom_map_forward(
    const hala_geom_transform_t* t,
    double x, double y,
    double* out_x, double* out_y)
{
    if (!t || !out_x || !out_y) return;

    if (t->type == HALA_GEOM_BARREL) {
        barrel_distort(t, x, y, out_x, out_y);
        return;
    }

    /* Homogeneous: [x' y' w'] = M * [x y 1] */
    double w = t->matrix[2][0]*x + t->matrix[2][1]*y + t->matrix[2][2];
    if (fabs(w) < 1e-15) {
        *out_x = 0.0;
        *out_y = 0.0;
        return;
    }
    *out_x = (t->matrix[0][0]*x + t->matrix[0][1]*y + t->matrix[0][2]) / w;
    *out_y = (t->matrix[1][0]*x + t->matrix[1][1]*y + t->matrix[1][2]) / w;
}

void hala_geom_map_inverse(
    const hala_geom_transform_t* t,
    double x, double y,
    double* out_x, double* out_y)
{
    if (!t || !out_x || !out_y) return;

    if (t->type == HALA_GEOM_BARREL) {
        barrel_undistort(t, x, y, out_x, out_y);
        return;
    }

    /* Use cached inverse if valid, otherwise compute on the fly */
    const double (*inv)[3];
    double tmp_inv[3][3];
    if (t->inv_valid) {
        inv = t->inv_matrix;
    } else {
        mat3x3_inv(t->matrix, tmp_inv);
        inv = tmp_inv;
    }

    double w = inv[2][0]*x + inv[2][1]*y + inv[2][2];
    if (fabs(w) < 1e-15) {
        *out_x = 0.0;
        *out_y = 0.0;
        return;
    }
    *out_x = (inv[0][0]*x + inv[0][1]*y + inv[0][2]) / w;
    *out_y = (inv[1][0]*x + inv[1][1]*y + inv[1][2]) / w;
}

/* ══════════════════════════════════════════════════════════════════
 *  8. Coordinate map: build, apply, free
 * ══════════════════════════════════════════════════════════════════ */

hala_coord_map_t* hala_coord_map_build(
    const hala_geom_transform_t* t,
    int64_t src_w, int64_t src_h,
    int64_t dst_w, int64_t dst_h)
{
    if (!t || dst_w <= 0 || dst_h <= 0) return NULL;

    hala_coord_map_t* map = (hala_coord_map_t*)hala_calloc(1, sizeof(hala_coord_map_t));
    if (!map) return NULL;

    int64_t shape[2] = { dst_h, dst_w };
    map->map_x = hala_array_empty(2, shape, HALA_F64);
    map->map_y = hala_array_empty(2, shape, HALA_F64);
    if (!map->map_x || !map->map_y) {
        if (map->map_x) hala_array_decref(map->map_x);
        if (map->map_y) hala_array_decref(map->map_y);
        hala_free(map);
        return NULL;
    }

    map->dst_width  = dst_w;
    map->dst_height = dst_h;
    map->src_width  = src_w;
    map->src_height = src_h;

    double* mx = (double*)map->map_x->data;
    double* my = (double*)map->map_y->data;

    for (int64_t row = 0; row < dst_h; row++) {
        for (int64_t col = 0; col < dst_w; col++) {
            double sx, sy;
            hala_geom_map_inverse(t, (double)col, (double)row, &sx, &sy);
            int64_t idx = row * dst_w + col;
            mx[idx] = sx;
            my[idx] = sy;
        }
    }

    return map;
}

/* Generic interpolated sample at fractional (sx, sy) from source image.
 * src is [H, W] or [H, W, C] of HALA_F64.
 * Returns the interpolated value for a single channel at channel offset ch. */
static double sample_at(const hala_array_t* src,
                        double sx, double sy,
                        int64_t ch, int64_t channels,
                        int64_t src_w, int64_t src_h,
                        hala_interp_method_t interp,
                        hala_border_mode_t border)
{
    const hala_interp_strategy_t* info = hala_interp_get_info(interp);
    int radius = info ? info->support_radius : 1;

    if (interp == HALA_INTERP_NEAREST) {
        int64_t ix = (int64_t)floor(sx + 0.5);
        int64_t iy = (int64_t)floor(sy + 0.5);
        int64_t bx = hala_border_index(ix, src_w, border);
        int64_t by = hala_border_index(iy, src_h, border);
        if (bx < 0 || by < 0) return 0.0;
        return hala_array_get_f64(src, (by * src_w + bx) * channels + ch);
    }

    /* General separable kernel interpolation */
    int64_t ix0 = (int64_t)floor(sx);
    int64_t iy0 = (int64_t)floor(sy);
    double fx = sx - (double)ix0;
    double fy = sy - (double)iy0;

    double sum = 0.0;
    double wsum = 0.0;

    for (int64_t dy = -radius + 1; dy <= radius; dy++) {
        double wy = hala_interp_kernel(interp, fy - (double)dy);
        int64_t iy = iy0 + dy;
        int64_t by = hala_border_index(iy, src_h, border);

        for (int64_t dx = -radius + 1; dx <= radius; dx++) {
            double wx = hala_interp_kernel(interp, fx - (double)dx);
            double w = wx * wy;
            if (fabs(w) < 1e-15) continue;

            int64_t ix = ix0 + dx;
            int64_t bx = hala_border_index(ix, src_w, border);

            double val = 0.0;
            if (bx >= 0 && by >= 0) {
                val = hala_array_get_f64(src, (by * src_w + bx) * channels + ch);
            }
            /* else val stays 0.0 for BORDER_ZERO/CONSTANT */

            sum += w * val;
            wsum += w;
        }
    }

    if (fabs(wsum) < 1e-15) return 0.0;
    return sum / wsum;
}

hala_array_t* hala_coord_map_apply(
    const hala_coord_map_t* map,
    const hala_array_t* src,
    hala_interp_method_t interp,
    hala_border_mode_t border)
{
    if (!map || !src) return NULL;

    int64_t src_h, src_w, channels;
    if (src->ndim == 2) {
        src_h = src->shape[0];
        src_w = src->shape[1];
        channels = 1;
    } else if (src->ndim == 3) {
        src_h = src->shape[0];
        src_w = src->shape[1];
        channels = src->shape[2];
    } else {
        return NULL;
    }

    int64_t dst_h = map->dst_height;
    int64_t dst_w = map->dst_width;

    /* Create output array with same channel count */
    hala_array_t* dst;
    if (channels == 1) {
        int64_t shape[2] = { dst_h, dst_w };
        dst = hala_array_zeros(2, shape, HALA_F64);
    } else {
        int64_t shape[3] = { dst_h, dst_w, channels };
        dst = hala_array_zeros(3, shape, HALA_F64);
    }
    if (!dst) return NULL;

    /* Convert source to f64 for sampling if needed */
    const hala_array_t* src_f64 = src;
    hala_array_t* tmp_src = NULL;
    if (src->dtype != HALA_F64) {
        tmp_src = hala_array_astype(src, HALA_F64);
        if (!tmp_src) { hala_array_decref(dst); return NULL; }
        src_f64 = tmp_src;
    }

    const double* mx = (const double*)map->map_x->data;
    const double* my = (const double*)map->map_y->data;

    for (int64_t row = 0; row < dst_h; row++) {
        for (int64_t col = 0; col < dst_w; col++) {
            int64_t idx = row * dst_w + col;
            double sx = mx[idx];
            double sy = my[idx];

            for (int64_t c = 0; c < channels; c++) {
                double val = sample_at(src_f64, sx, sy, c, channels,
                                       src_w, src_h, interp, border);
                hala_array_set_f64(dst, idx * channels + c, val);
            }
        }
    }

    if (tmp_src) hala_array_decref(tmp_src);
    return dst;
}

void hala_coord_map_free(hala_coord_map_t* map)
{
    if (!map) return;
    if (map->map_x) hala_array_decref(map->map_x);
    if (map->map_y) hala_array_decref(map->map_y);
    hala_free(map);
}

/* ==================================================================
 *  9. Error report (roundtrip)
 * ================================================================== */

hala_geom_error_report_t hala_geom_compute_error(
    const hala_geom_transform_t* t,
    int64_t width, int64_t height,
    int32_t num_test_points)
{
    hala_geom_error_report_t report;
    memset(&report, 0, sizeof(report));

    if (!t || width <= 0 || height <= 0 || num_test_points <= 0) {
        report.invertible = false;
        return report;
    }

    /* Check invertibility */
    hala_geom_transform_t inv = hala_geom_invert(t);
    report.invertible = inv.inv_valid || (t->type == HALA_GEOM_BARREL);

    double max_err = 0.0;
    double sum_err = 0.0;
    int32_t count = 0;

    /* Generate test points in a grid pattern */
    int32_t grid = (int32_t)ceil(sqrt((double)num_test_points));
    if (grid < 1) grid = 1;
    double step_x = (grid > 1) ? (double)(width  - 1) / (grid - 1) : 0.0;
    double step_y = (grid > 1) ? (double)(height - 1) / (grid - 1) : 0.0;

    for (int32_t gy = 0; gy < grid && count < num_test_points; gy++) {
        for (int32_t gx = 0; gx < grid && count < num_test_points; gx++) {
            double x0 = gx * step_x;
            double y0 = gy * step_y;

            /* Forward then inverse */
            double xf, yf, xr, yr;
            hala_geom_map_forward(t, x0, y0, &xf, &yf);
            hala_geom_map_inverse(t, xf, yf, &xr, &yr);

            double dx = xr - x0;
            double dy = yr - y0;
            double err = sqrt(dx*dx + dy*dy);

            if (err > max_err) max_err = err;
            sum_err += err;
            count++;
        }
    }

    report.max_position_error  = max_err;
    report.mean_position_error = (count > 0) ? sum_err / count : 0.0;
    report.test_points = count;

    /* Intensity errors require actual image data - set to 0 here */
    report.max_intensity_error  = 0.0;
    report.mean_intensity_error = 0.0;
    report.psnr = (max_err < 1e-10) ? 999.0 : -20.0 * log10(max_err);

    return report;
}

/* ==================================================================
 *  10. Homography estimation (simplified DLT + power iteration)
 * ================================================================== */

/* Multiply 9x9 symmetric matrix by vector */
static void mat9_mul_vec(const double M[9][9], const double v[9], double out[9])
{
    for (int i = 0; i < 9; i++) {
        out[i] = 0.0;
        for (int j = 0; j < 9; j++)
            out[i] += M[i][j] * v[j];
    }
}

static double vec9_norm(const double v[9])
{
    double s = 0.0;
    for (int i = 0; i < 9; i++) s += v[i] * v[i];
    return sqrt(s);
}

static void vec9_normalize(double v[9])
{
    double n = vec9_norm(v);
    if (n < 1e-15) return;
    for (int i = 0; i < 9; i++) v[i] /= n;
}

hala_geom_transform_t hala_geom_estimate_homography(
    const double* src_pts,
    const double* dst_pts,
    int32_t num_points)
{
    hala_geom_transform_t result = hala_geom_identity();
    if (!src_pts || !dst_pts || num_points < 4) return result;

    result.type = HALA_GEOM_PERSPECTIVE;

    int N = num_points;

    /* We only need A^T * A (9x9) */
    double ATA[9][9];
    memset(ATA, 0, sizeof(ATA));

    for (int i = 0; i < N; i++) {
        double sx = src_pts[2*i], sy = src_pts[2*i+1];
        double dx = dst_pts[2*i], dy = dst_pts[2*i+1];

        /* Row 2i:   [sx sy 1  0  0  0  -dx*sx -dx*sy -dx] */
        /* Row 2i+1: [0  0  0  sx sy 1  -dy*sx -dy*sy -dy] */
        double r0[9] = { sx, sy, 1, 0, 0, 0, -dx*sx, -dx*sy, -dx };
        double r1[9] = { 0, 0, 0, sx, sy, 1, -dy*sx, -dy*sy, -dy };

        /* ATA += r0^T * r0 + r1^T * r1 */
        for (int a = 0; a < 9; a++)
            for (int b = 0; b < 9; b++)
                ATA[a][b] += r0[a]*r0[b] + r1[a]*r1[b];
    }

    /* Power iteration to find largest eigenvalue */
    double v[9] = {1,1,1,1,1,1,1,1,1};
    vec9_normalize(v);
    double tmp[9];
    double lambda_max = 0.0;

    for (int iter = 0; iter < 200; iter++) {
        mat9_mul_vec(ATA, v, tmp);
        lambda_max = vec9_norm(tmp);
        if (lambda_max < 1e-15) break;
        for (int i = 0; i < 9; i++) v[i] = tmp[i] / lambda_max;
    }

    /* Build shifted matrix: B = lambda_max * I - ATA
     * The largest eigenvector of B corresponds to the smallest eigenvector of ATA */
    double B[9][9];
    for (int i = 0; i < 9; i++)
        for (int j = 0; j < 9; j++)
            B[i][j] = -ATA[i][j];
    for (int i = 0; i < 9; i++)
        B[i][i] += lambda_max + 1e-10; /* Small shift for numerical stability */

    /* Power iteration on B to find its largest eigenvector = smallest of ATA */
    double h[9] = {1,0,1,0,1,0,1,0,1};
    vec9_normalize(h);

    for (int iter = 0; iter < 500; iter++) {
        mat9_mul_vec(B, h, tmp);
        double n = vec9_norm(tmp);
        if (n < 1e-15) break;
        for (int i = 0; i < 9; i++) h[i] = tmp[i] / n;
    }

    /* Normalize so h[8] = 1 if possible */
    if (fabs(h[8]) > 1e-15) {
        for (int i = 0; i < 9; i++) h[i] /= h[8];
    }

    /* Fill the 3x3 matrix */
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            result.matrix[i][j] = h[i*3 + j];

    double det = mat3x3_inv(result.matrix, result.inv_matrix);
    result.inv_valid = (fabs(det) > 1e-15);

    return result;
}

/* ==================================================================
 *  11. Affine estimation (least squares)
 * ================================================================== */

hala_geom_transform_t hala_geom_estimate_affine(
    const double* src_pts,
    const double* dst_pts,
    int32_t num_points)
{
    hala_geom_transform_t result = hala_geom_identity();
    if (!src_pts || !dst_pts || num_points < 3) return result;

    result.type = HALA_GEOM_AFFINE;

    int N = num_points;

    /*
     * We solve for affine parameters [a b tx; c d ty] via least squares.
     * For X: dst_x = a*src_x + b*src_y + tx
     * For Y: dst_y = c*src_x + d*src_y + ty
     *
     * Normal equations: (A^T A) p = A^T b
     * where A = [sx sy 1] for each point, b = [dx] or [dy]
     *
     * A^T A is 3x3, solve separately for X and Y parameters.
     */

    /* Build A^T A (3x3) and A^T bx, A^T by (3x1) */
    double ATA[3][3];
    double ATbx[3], ATby[3];
    memset(ATA, 0, sizeof(ATA));
    memset(ATbx, 0, sizeof(ATbx));
    memset(ATby, 0, sizeof(ATby));

    for (int i = 0; i < N; i++) {
        double sx = src_pts[2*i], sy = src_pts[2*i+1];
        double dx = dst_pts[2*i], dy = dst_pts[2*i+1];
        double row[3] = { sx, sy, 1.0 };

        for (int a = 0; a < 3; a++) {
            ATbx[a] += row[a] * dx;
            ATby[a] += row[a] * dy;
            for (int b = 0; b < 3; b++)
                ATA[a][b] += row[a] * row[b];
        }
    }

    /* Solve via 3x3 inverse of ATA */
    double d00 = ATA[1][1]*ATA[2][2] - ATA[1][2]*ATA[2][1];
    double d01 = ATA[1][0]*ATA[2][2] - ATA[1][2]*ATA[2][0];
    double d02 = ATA[1][0]*ATA[2][1] - ATA[1][1]*ATA[2][0];
    double det = ATA[0][0]*d00 - ATA[0][1]*d01 + ATA[0][2]*d02;

    if (fabs(det) < 1e-15) {
        /* Singular - return identity */
        return result;
    }

    double inv[3][3];
    double id = 1.0 / det;

    inv[0][0] =  (ATA[1][1]*ATA[2][2] - ATA[1][2]*ATA[2][1]) * id;
    inv[0][1] = -(ATA[0][1]*ATA[2][2] - ATA[0][2]*ATA[2][1]) * id;
    inv[0][2] =  (ATA[0][1]*ATA[1][2] - ATA[0][2]*ATA[1][1]) * id;
    inv[1][0] = -(ATA[1][0]*ATA[2][2] - ATA[1][2]*ATA[2][0]) * id;
    inv[1][1] =  (ATA[0][0]*ATA[2][2] - ATA[0][2]*ATA[2][0]) * id;
    inv[1][2] = -(ATA[0][0]*ATA[1][2] - ATA[0][2]*ATA[1][0]) * id;
    inv[2][0] =  (ATA[1][0]*ATA[2][1] - ATA[1][1]*ATA[2][0]) * id;
    inv[2][1] = -(ATA[0][0]*ATA[2][1] - ATA[0][1]*ATA[2][0]) * id;
    inv[2][2] =  (ATA[0][0]*ATA[1][1] - ATA[0][1]*ATA[1][0]) * id;

    /* px = inv * ATbx => [a, b, tx] */
    double a_  = inv[0][0]*ATbx[0] + inv[0][1]*ATbx[1] + inv[0][2]*ATbx[2];
    double b_  = inv[1][0]*ATbx[0] + inv[1][1]*ATbx[1] + inv[1][2]*ATbx[2];
    double tx_ = inv[2][0]*ATbx[0] + inv[2][1]*ATbx[1] + inv[2][2]*ATbx[2];

    /* py = inv * ATby => [c, d, ty] */
    double c_  = inv[0][0]*ATby[0] + inv[0][1]*ATby[1] + inv[0][2]*ATby[2];
    double d_  = inv[1][0]*ATby[0] + inv[1][1]*ATby[1] + inv[1][2]*ATby[2];
    double ty_ = inv[2][0]*ATby[0] + inv[2][1]*ATby[1] + inv[2][2]*ATby[2];

    result.matrix[0][0] = a_;  result.matrix[0][1] = b_;  result.matrix[0][2] = tx_;
    result.matrix[1][0] = c_;  result.matrix[1][1] = d_;  result.matrix[1][2] = ty_;
    result.matrix[2][0] = 0.0; result.matrix[2][1] = 0.0; result.matrix[2][2] = 1.0;

    double mdet = mat3x3_inv(result.matrix, result.inv_matrix);
    result.inv_valid = (fabs(mdet) > 1e-15);

    return result;
}
