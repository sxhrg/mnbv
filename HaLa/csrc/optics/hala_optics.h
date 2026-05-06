// HaLa 光学模块 - 头文件
// 文档编号：HaLa-PLAN-18

#ifndef HALA_OPTICS_H
#define HALA_OPTICS_H

#include "../include/hala.h"

#ifdef __cplusplus
extern "C" {
#endif

// 光线结构
typedef struct {
    double origin[3];
    double direction[3];
    double wavelength;
    double intensity;
    int generation;
} Ray;

// 表面结构
typedef struct {
    double point[3];
    double normal[3];
    double n1, n2;
    double reflectance;
    char type[16];
    double params[4];
} Surface;

// 相交结果
typedef struct {
    int hit;
    double t;
    double point[3];
    double normal[3];
} Intersection;

// 光线追踪场景
typedef struct RayTraceScene RayTraceScene;

// 光线操作
Ray hala_ray_create(double *origin, double *direction, double wavelength);
Intersection hala_ray_plane_intersect(Ray *ray, Surface *surface);
Intersection hala_ray_sphere_intersect(Ray *ray, Surface *surface);
Ray hala_ray_reflect(Ray *incident, Intersection *hit, Surface *surface);
Ray hala_ray_refract(Ray *incident, Intersection *hit, Surface *surface);
double hala_fresnel_reflectance(double n1, double n2, double cos_i);

// 场景管理
RayTraceScene* hala_raytrace_scene_create(int max_surfaces, int max_rays);
void hala_raytrace_scene_destroy(RayTraceScene *scene);
void hala_raytrace_trace_ray(RayTraceScene *scene, Ray *ray);

#ifdef __cplusplus
}
#endif

#endif // HALA_OPTICS_H
