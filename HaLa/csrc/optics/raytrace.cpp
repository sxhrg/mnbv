// HaLa 光学模块 - 光线追踪
// 文档编号：HaLa-PLAN-18
// 目标：实现几何光学光线追踪

#include "../include/hala.h"
#include <math.h>
#include <string.h>

// 光线结构
typedef struct {
    double origin[3];     // 起点
    double direction[3];  // 方向（单位向量）
    double wavelength;    // 波长
    double intensity;     // 强度
    int generation;       // 代数（反射/折射次数）
} Ray;

// 表面结构
typedef struct {
    double point[3];      // 表面上一点
    double normal[3];     // 法向量
    double n1, n2;        // 折射率（入射侧/透射侧）
    double reflectance;   // 反射率
    char type[16];        // "plane", "sphere", "cylinder"
    double params[4];     // 几何参数
} Surface;

// 相交结果
typedef struct {
    int hit;              // 是否相交
    double t;             // 相交参数
    double point[3];      // 相交点
    double normal[3];     // 交点法向量
} Intersection;

// 创建光线
Ray hala_ray_create(double *origin, double *direction, double wavelength) {
    Ray ray;
    memcpy(ray.origin, origin, 3 * sizeof(double));
    memcpy(ray.direction, direction, 3 * sizeof(double));

    // 归一化方向
    double len = sqrt(direction[0]*direction[0] +
                     direction[1]*direction[1] +
                     direction[2]*direction[2]);
    if (len > 0) {
        ray.direction[0] /= len;
        ray.direction[1] /= len;
        ray.direction[2] /= len;
    }

    ray.wavelength = wavelength;
    ray.intensity = 1.0;
    ray.generation = 0;

    return ray;
}

// 向量点积
static double dot(double *a, double *b) {
    return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
}

// 向量叉积
static void cross(double *a, double *b, double *result) {
    result[0] = a[1]*b[2] - a[2]*b[1];
    result[1] = a[2]*b[0] - a[0]*b[2];
    result[2] = a[0]*b[1] - a[1]*b[0];
}

// 向量归一化
static void normalize(double *v) {
    double len = sqrt(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]);
    if (len > 1e-10) {
        v[0] /= len;
        v[1] /= len;
        v[2] /= len;
    }
}

// 光线与平面相交
Intersection hala_ray_plane_intersect(Ray *ray, Surface *surface) {
    Intersection result = {0};

    // 平面方程: dot(P - P0, N) = 0
    double denom = dot(ray->direction, surface->normal);

    if (fabs(denom) > 1e-10) {
        double diff[3] = {
            surface->point[0] - ray->origin[0],
            surface->point[1] - ray->origin[1],
            surface->point[2] - ray->origin[2]
        };
        double t = dot(diff, surface->normal) / denom;

        if (t > 1e-6) {  // 避免自相交
            result.hit = 1;
            result.t = t;
            result.point[0] = ray->origin[0] + t * ray->direction[0];
            result.point[1] = ray->origin[1] + t * ray->direction[1];
            result.point[2] = ray->origin[2] + t * ray->direction[2];
            memcpy(result.normal, surface->normal, 3 * sizeof(double));
        }
    }

    return result;
}

// 光线与球面相交
Intersection hala_ray_sphere_intersect(Ray *ray, Surface *surface) {
    Intersection result = {0};

    // 球心和半径
    double *center = surface->point;
    double radius = surface->params[0];

    double oc[3] = {
        ray->origin[0] - center[0],
        ray->origin[1] - center[1],
        ray->origin[2] - center[2]
    };

    double a = dot(ray->direction, ray->direction);
    double b = 2.0 * dot(oc, ray->direction);
    double c = dot(oc, oc) - radius * radius;
    double discriminant = b * b - 4.0 * a * c;

    if (discriminant >= 0) {
        double t = (-b - sqrt(discriminant)) / (2.0 * a);
        if (t > 1e-6) {
            result.hit = 1;
            result.t = t;
            result.point[0] = ray->origin[0] + t * ray->direction[0];
            result.point[1] = ray->origin[1] + t * ray->direction[1];
            result.point[2] = ray->origin[2] + t * ray->direction[2];

            // 法向量指向外
            result.normal[0] = (result.point[0] - center[0]) / radius;
            result.normal[1] = (result.point[1] - center[1]) / radius;
            result.normal[2] = (result.point[2] - center[2]) / radius;
        }
    }

    return result;
}

// 计算反射光线
Ray hala_ray_reflect(Ray *incident, Intersection *hit, Surface *surface) {
    Ray reflected;
    memcpy(reflected.origin, hit->point, 3 * sizeof(double));

    // R = I - 2(I·N)N
    double dot_in = dot(incident->direction, hit->normal);
    reflected.direction[0] = incident->direction[0] - 2.0 * dot_in * hit->normal[0];
    reflected.direction[1] = incident->direction[1] - 2.0 * dot_in * hit->normal[1];
    reflected.direction[2] = incident->direction[2] - 2.0 * dot_in * hit->normal[2];

    reflected.wavelength = incident->wavelength;
    reflected.intensity = incident->intensity * surface->reflectance;
    reflected.generation = incident->generation + 1;

    return reflected;
}

// 计算折射光线（Snell定律）
Ray hala_ray_refract(Ray *incident, Intersection *hit, Surface *surface) {
    Ray refracted;
    memcpy(refracted.origin, hit->point, 3 * sizeof(double));

    double n_ratio = surface->n1 / surface->n2;
    double cos_i = -dot(incident->direction, hit->normal);
    double sin_t2 = n_ratio * n_ratio * (1.0 - cos_i * cos_i);

    // 全反射检查
    if (sin_t2 > 1.0) {
        return hala_ray_reflect(incident, hit, surface);
    }

    double cos_t = sqrt(1.0 - sin_t2);

    // T = n_ratio * I + (n_ratio * cos_i - cos_t) * N
    refracted.direction[0] = n_ratio * incident->direction[0] +
                             (n_ratio * cos_i - cos_t) * hit->normal[0];
    refracted.direction[1] = n_ratio * incident->direction[1] +
                             (n_ratio * cos_i - cos_t) * hit->normal[1];
    refracted.direction[2] = n_ratio * incident->direction[2] +
                             (n_ratio * cos_i - cos_t) * hit->normal[2];

    normalize(refracted.direction);

    refracted.wavelength = incident->wavelength;
    refracted.intensity = incident->intensity * (1.0 - surface->reflectance);
    refracted.generation = incident->generation + 1;

    return refracted;
}

// Fresnel反射系数
double hala_fresnel_reflectance(double n1, double n2, double cos_i) {
    double sin_t2 = (n1 / n2) * (n1 / n2) * (1.0 - cos_i * cos_i);

    if (sin_t2 > 1.0) return 1.0;  // 全反射

    double cos_t = sqrt(1.0 - sin_t2);

    // s偏振和p偏振平均
    double Rs = pow((n1 * cos_i - n2 * cos_t) / (n1 * cos_i + n2 * cos_t), 2);
    double Rp = pow((n1 * cos_t - n2 * cos_i) / (n1 * cos_t + n2 * cos_i), 2);

    return (Rs + Rp) / 2.0;
}

// 光线追踪场景
typedef struct {
    Surface *surfaces;
    int n_surfaces;
    Ray *rays;
    int n_rays;
    int max_generation;
} RayTraceScene;

// 创建场景
RayTraceScene* hala_raytrace_scene_create(int max_surfaces, int max_rays) {
    RayTraceScene *scene = (RayTraceScene*)malloc(sizeof(RayTraceScene));
    scene->surfaces = (Surface*)malloc(max_surfaces * sizeof(Surface));
    scene->rays = (Ray*)malloc(max_rays * sizeof(Ray));
    scene->n_surfaces = 0;
    scene->n_rays = 0;
    scene->max_generation = 5;
    return scene;
}

// 销毁场景
void hala_raytrace_scene_destroy(RayTraceScene *scene) {
    free(scene->surfaces);
    free(scene->rays);
    free(scene);
}

// 追踪单条光线
void hala_raytrace_trace_ray(RayTraceScene *scene, Ray *ray) {
    if (ray->generation >= scene->max_generation) return;
    if (ray->intensity < 0.01) return;  // 强度阈值

    Intersection closest_hit = {0};
    closest_hit.t = INFINITY;
    int hit_surface = -1;

    // 找最近相交
    for (int i = 0; i < scene->n_surfaces; i++) {
        Intersection hit;
        if (strcmp(scene->surfaces[i].type, "plane") == 0) {
            hit = hala_ray_plane_intersect(ray, &scene->surfaces[i]);
        } else if (strcmp(scene->surfaces[i].type, "sphere") == 0) {
            hit = hala_ray_sphere_intersect(ray, &scene->surfaces[i]);
        }

        if (hit.hit && hit.t < closest_hit.t) {
            closest_hit = hit;
            hit_surface = i;
        }
    }

    // 生成反射和折射光线
    if (hit_surface >= 0) {
        Surface *surf = &scene->surfaces[hit_surface];

        Ray reflected = hala_ray_reflect(ray, &closest_hit, surf);
        hala_raytrace_trace_ray(scene, &reflected);

        if (surf->n2 > 0) {
            Ray refracted = hala_ray_refract(ray, &closest_hit, surf);
            hala_raytrace_trace_ray(scene, &refracted);
        }
    }
}
