#include "hala_algorithms.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define HALA_SHIM_EPS 1e-12
#define HALA_SHIM_MAX_ORDER 16

typedef struct {
    double x;
    double y;
    int index;
} hala_point2d_t;

static double hala_shim_uniform(void) {
    return (((double)rand()) + 1.0) / (((double)RAND_MAX) + 2.0);
}

static double hala_shim_gaussian(void) {
    double u1 = hala_shim_uniform();
    double u2 = hala_shim_uniform();
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

void hala_comm_bpsk_mod(const uint8_t *bits, double *symbols, int n) {
    for (int i = 0; i < n; ++i) {
        symbols[i] = bits[i] ? 1.0 : -1.0;
    }
}

void hala_comm_bpsk_demod(const double *symbols, uint8_t *bits, int n) {
    for (int i = 0; i < n; ++i) {
        bits[i] = (uint8_t)(symbols[i] >= 0.0 ? 1 : 0);
    }
}

uint32_t hala_comm_crc32(const uint8_t *data, int n) {
    uint32_t crc = 0xFFFFFFFFu;
    for (int i = 0; i < n; ++i) {
        crc ^= (uint32_t)data[i];
        for (int bit = 0; bit < 8; ++bit) {
            uint32_t mask = (uint32_t)-(int)(crc & 1u);
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

void hala_comm_awgn(double *signal, int n, double snr_db) {
    double snr_linear = pow(10.0, snr_db / 10.0);
    double sigma = 1.0 / sqrt(2.0 * (snr_linear > HALA_SHIM_EPS ? snr_linear : 1.0));
    for (int i = 0; i < n; ++i) {
        signal[i] += sigma * hala_shim_gaussian();
    }
}

static void hala_shim_eval_poly(const double *coeffs, int count, double sr, double si, double *out_r, double *out_i) {
    double acc_r = coeffs[0];
    double acc_i = 0.0;
    for (int i = 1; i < count; ++i) {
        double next_r = acc_r * sr - acc_i * si + coeffs[i];
        double next_i = acc_r * si + acc_i * sr;
        acc_r = next_r;
        acc_i = next_i;
    }
    *out_r = acc_r;
    *out_i = acc_i;
}

static int hala_shim_prepare_tf(
    const double *num,
    int n_num,
    const double *den,
    int n_den,
    double *a,
    double *c,
    double *d_out,
    int *order_out
) {
    if (!num || !den || n_num <= 0 || n_den <= 0 || fabs(den[0]) < HALA_SHIM_EPS) {
        return 0;
    }

    int order = n_den - 1;
    *order_out = order;

    if (order == 0) {
        *d_out = num[0] / den[0];
        return 1;
    }

    if (order > HALA_SHIM_MAX_ORDER || n_num > order + 1) {
        return 0;
    }

    double den0 = den[0];
    double padded_num[HALA_SHIM_MAX_ORDER + 1] = {0.0};
    int pad = order + 1 - n_num;

    for (int i = 0; i < order; ++i) {
        a[i] = den[i + 1] / den0;
    }

    for (int i = 0; i < order + 1; ++i) {
        if (i >= pad) {
            padded_num[i] = num[i - pad] / den0;
        }
    }

    *d_out = padded_num[0];
    for (int i = 0; i < order; ++i) {
        int bi = order - i;
        int ai = order - i - 1;
        c[i] = padded_num[bi] - a[ai] * (*d_out);
    }

    return 1;
}

static void hala_shim_tf_derivative(const double *x, double *dx, const double *a, int order, double u) {
    for (int i = 0; i < order - 1; ++i) {
        dx[i] = x[i + 1];
    }

    double acc = u;
    for (int i = 0; i < order; ++i) {
        acc -= a[order - 1 - i] * x[i];
    }
    dx[order - 1] = acc;
}

static double hala_shim_tf_output(const double *x, const double *c, double d, int order, double u) {
    double y = d * u;
    for (int i = 0; i < order; ++i) {
        y += c[i] * x[i];
    }
    return y;
}

void hala_control_step_response(const double *num, int n_num, const double *den, int n_den, double *t, double *y, int n_pts, double dt) {
    double a[HALA_SHIM_MAX_ORDER] = {0.0};
    double c[HALA_SHIM_MAX_ORDER] = {0.0};
    double d = 0.0;
    int order = 0;

    if (n_pts <= 0 || dt <= 0.0 || !hala_shim_prepare_tf(num, n_num, den, n_den, a, c, &d, &order)) {
        return;
    }

    if (order == 0) {
        for (int i = 0; i < n_pts; ++i) {
            t[i] = i * dt;
            y[i] = d;
        }
        return;
    }

    double x[HALA_SHIM_MAX_ORDER] = {0.0};
    double k1[HALA_SHIM_MAX_ORDER] = {0.0};
    double k2[HALA_SHIM_MAX_ORDER] = {0.0};
    double k3[HALA_SHIM_MAX_ORDER] = {0.0};
    double k4[HALA_SHIM_MAX_ORDER] = {0.0};
    double work[HALA_SHIM_MAX_ORDER] = {0.0};

    for (int step = 0; step < n_pts; ++step) {
        t[step] = step * dt;
        y[step] = hala_shim_tf_output(x, c, d, order, 1.0);

        hala_shim_tf_derivative(x, k1, a, order, 1.0);
        for (int i = 0; i < order; ++i) work[i] = x[i] + 0.5 * dt * k1[i];
        hala_shim_tf_derivative(work, k2, a, order, 1.0);
        for (int i = 0; i < order; ++i) work[i] = x[i] + 0.5 * dt * k2[i];
        hala_shim_tf_derivative(work, k3, a, order, 1.0);
        for (int i = 0; i < order; ++i) work[i] = x[i] + dt * k3[i];
        hala_shim_tf_derivative(work, k4, a, order, 1.0);

        for (int i = 0; i < order; ++i) {
            x[i] += (dt / 6.0) * (k1[i] + 2.0 * k2[i] + 2.0 * k3[i] + k4[i]);
        }
    }
}

void hala_control_pid(double kp, double ki, double kd, const double *error, double *output, int n, double dt) {
    double integral = 0.0;
    double previous = 0.0;

    for (int i = 0; i < n; ++i) {
        double derivative = (i == 0 || dt <= 0.0) ? 0.0 : (error[i] - previous) / dt;
        integral += error[i] * dt;
        output[i] = kp * error[i] + ki * integral + kd * derivative;
        previous = error[i];
    }
}

void hala_control_bode(const double *num, int n_num, const double *den, int n_den, const double *freq, double *mag_db, double *phase_deg, int n_freq) {
    for (int i = 0; i < n_freq; ++i) {
        double nr = 0.0;
        double ni = 0.0;
        double dr = 0.0;
        double di = 0.0;
        double w = freq[i];

        hala_shim_eval_poly(num, n_num, 0.0, w, &nr, &ni);
        hala_shim_eval_poly(den, n_den, 0.0, w, &dr, &di);

        double denom = dr * dr + di * di;
        if (denom < HALA_SHIM_EPS) {
            mag_db[i] = 0.0;
            phase_deg[i] = 0.0;
            continue;
        }

        double hr = (nr * dr + ni * di) / denom;
        double hi = (ni * dr - nr * di) / denom;
        double magnitude = sqrt(hr * hr + hi * hi);
        mag_db[i] = 20.0 * log10(magnitude > HALA_SHIM_EPS ? magnitude : HALA_SHIM_EPS);
        phase_deg[i] = atan2(hi, hr) * 180.0 / M_PI;
    }
}

void hala_robot_fk_2link(double l1, double l2, double q1, double q2, double *x, double *y) {
    *x = l1 * cos(q1) + l2 * cos(q1 + q2);
    *y = l1 * sin(q1) + l2 * sin(q1 + q2);
}

void hala_robot_ik_2link(double l1, double l2, double x, double y, double *q1, double *q2) {
    double r2 = x * x + y * y;
    double cos_q2 = (r2 - l1 * l1 - l2 * l2) / (2.0 * l1 * l2);
    if (cos_q2 > 1.0) cos_q2 = 1.0;
    if (cos_q2 < -1.0) cos_q2 = -1.0;
    *q2 = acos(cos_q2);
    {
        double k1 = l1 + l2 * cos(*q2);
        double k2 = l2 * sin(*q2);
        *q1 = atan2(y, x) - atan2(k2, k1);
    }
}

void hala_phys_nbody(double *pos, double *vel, const double *mass, int n, double dt, int steps, double G) {
    if (n <= 0 || steps <= 0 || dt <= 0.0) {
        return;
    }

    double *acc = (double *)calloc((size_t)n * 3u, sizeof(double));
    if (!acc) {
        return;
    }

    for (int step = 0; step < steps; ++step) {
        memset(acc, 0, (size_t)n * 3u * sizeof(double));
        for (int i = 0; i < n; ++i) {
            for (int j = i + 1; j < n; ++j) {
                double dx = pos[j * 3 + 0] - pos[i * 3 + 0];
                double dy = pos[j * 3 + 1] - pos[i * 3 + 1];
                double dz = pos[j * 3 + 2] - pos[i * 3 + 2];
                double r2 = dx * dx + dy * dy + dz * dz + 1e-9;
                double inv_r = 1.0 / sqrt(r2);
                double inv_r3 = inv_r / r2;
                double scale = G * inv_r3;

                acc[i * 3 + 0] += scale * mass[j] * dx;
                acc[i * 3 + 1] += scale * mass[j] * dy;
                acc[i * 3 + 2] += scale * mass[j] * dz;
                acc[j * 3 + 0] -= scale * mass[i] * dx;
                acc[j * 3 + 1] -= scale * mass[i] * dy;
                acc[j * 3 + 2] -= scale * mass[i] * dz;
            }
        }

        for (int i = 0; i < n * 3; ++i) {
            vel[i] += acc[i] * dt;
            pos[i] += vel[i] * dt;
        }
    }

    free(acc);
}

void hala_phys_spring_mass(double m, double k, double c, double x0, double v0, double *t, double *x, int n, double dt) {
    double position = x0;
    double velocity = v0;

    if (n <= 0 || dt <= 0.0 || m == 0.0) {
        return;
    }

    for (int i = 0; i < n; ++i) {
        double k1x = velocity;
        double k1v = (-k * position - c * velocity) / m;
        double k2x = velocity + 0.5 * dt * k1v;
        double k2v = (-k * (position + 0.5 * dt * k1x) - c * (velocity + 0.5 * dt * k1v)) / m;
        double k3x = velocity + 0.5 * dt * k2v;
        double k3v = (-k * (position + 0.5 * dt * k2x) - c * (velocity + 0.5 * dt * k2v)) / m;
        double k4x = velocity + dt * k3v;
        double k4v = (-k * (position + dt * k3x) - c * (velocity + dt * k3v)) / m;

        t[i] = i * dt;
        x[i] = position;

        position += (dt / 6.0) * (k1x + 2.0 * k2x + 2.0 * k3x + k4x);
        velocity += (dt / 6.0) * (k1v + 2.0 * k2v + 2.0 * k3v + k4v);
    }
}

static int hala_shim_compare_points(const void *lhs, const void *rhs) {
    const hala_point2d_t *a = (const hala_point2d_t *)lhs;
    const hala_point2d_t *b = (const hala_point2d_t *)rhs;

    if (a->x < b->x) return -1;
    if (a->x > b->x) return 1;
    if (a->y < b->y) return -1;
    if (a->y > b->y) return 1;
    return 0;
}

static double hala_shim_cross(const hala_point2d_t *o, const hala_point2d_t *a, const hala_point2d_t *b) {
    return (a->x - o->x) * (b->y - o->y) - (a->y - o->y) * (b->x - o->x);
}

void hala_geom_convex_hull(const double *px, const double *py, int n, int *hull_indices, int *hull_size) {
    if (hull_size) {
        *hull_size = 0;
    }
    if (n <= 0 || !px || !py || !hull_indices || !hull_size) {
        return;
    }

    hala_point2d_t *points = (hala_point2d_t *)malloc((size_t)n * sizeof(hala_point2d_t));
    int *stack = (int *)malloc((size_t)(2 * n) * sizeof(int));
    int hull_count = 0;

    if (!points || !stack) {
        free(points);
        free(stack);
        return;
    }

    for (int i = 0; i < n; ++i) {
        points[i].x = px[i];
        points[i].y = py[i];
        points[i].index = i;
    }

    qsort(points, (size_t)n, sizeof(hala_point2d_t), hala_shim_compare_points);

    for (int i = 0; i < n; ++i) {
        while (hull_count >= 2 &&
               hala_shim_cross(&points[stack[hull_count - 2]], &points[stack[hull_count - 1]], &points[i]) <= 0.0) {
            --hull_count;
        }
        stack[hull_count++] = i;
    }

    {
        int lower_size = hull_count;
        for (int i = n - 2; i >= 0; --i) {
            while (hull_count > lower_size &&
                   hala_shim_cross(&points[stack[hull_count - 2]], &points[stack[hull_count - 1]], &points[i]) <= 0.0) {
                --hull_count;
            }
            stack[hull_count++] = i;
        }
        if (n > 1) {
            --hull_count;
        }
    }

    for (int i = 0; i < hull_count; ++i) {
        hull_indices[i] = points[stack[i]].index;
    }
    *hull_size = hull_count;

    free(points);
    free(stack);
}

int hala_geom_point_in_polygon(double px, double py, const double *poly_x, const double *poly_y, int n) {
    int inside = 0;
    for (int i = 0, j = n - 1; i < n; j = i++) {
        double yi = poly_y[i];
        double yj = poly_y[j];

        if ((yi > py) != (yj > py)) {
            double x_at_py = poly_x[i] + (poly_x[j] - poly_x[i]) * (py - yi) / (yj - yi);
            if (px < x_at_py) {
                inside = !inside;
            }
        }
    }
    return inside;
}

int hala_geom_line_intersect(double x1, double y1, double x2, double y2, double x3, double y3, double x4, double y4, double *ix, double *iy) {
    double denom = (x1 - x2) * (y3 - y4) - (y1 - y2) * (x3 - x4);
    if (fabs(denom) < HALA_SHIM_EPS) {
        return 0;
    }

    {
        double t = ((x1 - x3) * (y3 - y4) - (y1 - y3) * (x3 - x4)) / denom;
        double u = ((x1 - x3) * (y1 - y2) - (y1 - y3) * (x1 - x2)) / denom;
        if (t < 0.0 || t > 1.0 || u < 0.0 || u > 1.0) {
            return 0;
        }
        *ix = x1 + t * (x2 - x1);
        *iy = y1 + t * (y2 - y1);
    }

    return 1;
}
