#include "../include/hala_runtime.h"
#include <cmath>
#include <cstring>

extern "C" {

typedef struct {
    double center[3];
    double radius;
} hala_sphere_t;

typedef struct {
    double min[3];
    double max[3];
} hala_aabb_t;

int hala_robotics_collision_sphere_sphere(
    const hala_sphere_t* s1,
    const hala_sphere_t* s2,
    double* penetration_depth
) {
    if (!s1 || !s2) return -1;

    double dx = s2->center[0] - s1->center[0];
    double dy = s2->center[1] - s1->center[1];
    double dz = s2->center[2] - s1->center[2];
    double dist = sqrt(dx*dx + dy*dy + dz*dz);

    double sum_radii = s1->radius + s2->radius;

    if (dist < sum_radii) {
        if (penetration_depth) {
            *penetration_depth = sum_radii - dist;
        }
        return 1;
    }

    if (penetration_depth) *penetration_depth = 0.0;
    return 0;
}

int hala_robotics_collision_aabb_aabb(
    const hala_aabb_t* box1,
    const hala_aabb_t* box2
) {
    if (!box1 || !box2) return -1;

    for (int i = 0; i < 3; i++) {
        if (box1->max[i] < box2->min[i] || box1->min[i] > box2->max[i]) {
            return 0;
        }
    }

    return 1;
}

int hala_robotics_collision_point_sphere(
    const double* point,
    const hala_sphere_t* sphere
) {
    if (!point || !sphere) return -1;

    double dx = point[0] - sphere->center[0];
    double dy = point[1] - sphere->center[1];
    double dz = point[2] - sphere->center[2];
    double dist_sq = dx*dx + dy*dy + dz*dz;

    return (dist_sq <= sphere->radius * sphere->radius) ? 1 : 0;
}

int hala_robotics_collision_ray_sphere(
    const double* ray_origin,
    const double* ray_direction,
    const hala_sphere_t* sphere,
    double* t_hit
) {
    if (!ray_origin || !ray_direction || !sphere) return -1;

    double oc[3] = {
        ray_origin[0] - sphere->center[0],
        ray_origin[1] - sphere->center[1],
        ray_origin[2] - sphere->center[2]
    };

    double a = ray_direction[0]*ray_direction[0] +
               ray_direction[1]*ray_direction[1] +
               ray_direction[2]*ray_direction[2];

    double b = 2.0 * (oc[0]*ray_direction[0] +
                      oc[1]*ray_direction[1] +
                      oc[2]*ray_direction[2]);

    double c = oc[0]*oc[0] + oc[1]*oc[1] + oc[2]*oc[2] -
               sphere->radius * sphere->radius;

    double discriminant = b*b - 4*a*c;

    if (discriminant < 0) {
        return 0;
    }

    double t = (-b - sqrt(discriminant)) / (2.0 * a);

    if (t < 0) {
        t = (-b + sqrt(discriminant)) / (2.0 * a);
        if (t < 0) return 0;
    }

    if (t_hit) *t_hit = t;
    return 1;
}

int hala_robotics_distance_point_to_line_segment(
    const double* point,
    const double* seg_start,
    const double* seg_end,
    double* distance,
    double* closest_point
) {
    if (!point || !seg_start || !seg_end || !distance) return -1;

    double v[3] = {
        seg_end[0] - seg_start[0],
        seg_end[1] - seg_start[1],
        seg_end[2] - seg_start[2]
    };

    double w[3] = {
        point[0] - seg_start[0],
        point[1] - seg_start[1],
        point[2] - seg_start[2]
    };

    double c1 = v[0]*w[0] + v[1]*w[1] + v[2]*w[2];
    if (c1 <= 0) {
        *distance = sqrt(w[0]*w[0] + w[1]*w[1] + w[2]*w[2]);
        if (closest_point) {
            closest_point[0] = seg_start[0];
            closest_point[1] = seg_start[1];
            closest_point[2] = seg_start[2];
        }
        return 0;
    }

    double c2 = v[0]*v[0] + v[1]*v[1] + v[2]*v[2];
    if (c1 >= c2) {
        double dx = point[0] - seg_end[0];
        double dy = point[1] - seg_end[1];
        double dz = point[2] - seg_end[2];
        *distance = sqrt(dx*dx + dy*dy + dz*dz);
        if (closest_point) {
            closest_point[0] = seg_end[0];
            closest_point[1] = seg_end[1];
            closest_point[2] = seg_end[2];
        }
        return 0;
    }

    double t = c1 / c2;
    double proj[3] = {
        seg_start[0] + t * v[0],
        seg_start[1] + t * v[1],
        seg_start[2] + t * v[2]
    };

    double dx = point[0] - proj[0];
    double dy = point[1] - proj[1];
    double dz = point[2] - proj[2];
    *distance = sqrt(dx*dx + dy*dy + dz*dz);

    if (closest_point) {
        closest_point[0] = proj[0];
        closest_point[1] = proj[1];
        closest_point[2] = proj[2];
    }

    return 0;
}

}
