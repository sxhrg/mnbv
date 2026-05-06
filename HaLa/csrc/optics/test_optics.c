// HaLa 光学模块 - 测试程序
// 文档编号：HaLa-PLAN-18

#include "hala_optics.h"
#include <stdio.h>
#include <math.h>

// 测试光线创建和基本操作
void test_ray_basic() {
    printf("=== 测试光线基本操作 ===\n");

    double origin[3] = {0.0, 0.0, 0.0};
    double direction[3] = {1.0, 0.0, 0.0};
    double wavelength = 550e-9;  // 550nm (绿光)

    Ray ray = hala_ray_create(origin, direction, wavelength);
    printf("创建光线:\n");
    printf("  起点: (%.1f, %.1f, %.1f)\n", ray.origin[0], ray.origin[1], ray.origin[2]);
    printf("  方向: (%.1f, %.1f, %.1f)\n", ray.direction[0], ray.direction[1], ray.direction[2]);
    printf("  波长: %.0f nm\n", ray.wavelength * 1e9);
    printf("  强度: %.2f\n", ray.intensity);

    printf("测试完成\n\n");
}

// 测试光线与平面相交
void test_ray_plane_intersection() {
    printf("=== 测试光线-平面相交 ===\n");

    // 创建光线
    double origin[3] = {0.0, 0.0, 0.0};
    double direction[3] = {1.0, 0.0, 0.0};
    Ray ray = hala_ray_create(origin, direction, 550e-9);

    // 创建平面 (x=5)
    Surface plane;
    plane.point[0] = 5.0;
    plane.point[1] = 0.0;
    plane.point[2] = 0.0;
    plane.normal[0] = -1.0;
    plane.normal[1] = 0.0;
    plane.normal[2] = 0.0;
    plane.n1 = 1.0;
    plane.n2 = 1.5;
    plane.reflectance = 0.04;
    strcpy(plane.type, "plane");

    Intersection hit = hala_ray_plane_intersect(&ray, &plane);

    if (hit.hit) {
        printf("相交成功!\n");
        printf("  相交点: (%.2f, %.2f, %.2f)\n", hit.point[0], hit.point[1], hit.point[2]);
        printf("  距离: %.2f\n", hit.t);
        printf("  法向量: (%.1f, %.1f, %.1f)\n", hit.normal[0], hit.normal[1], hit.normal[2]);
    } else {
        printf("未相交\n");
    }

    printf("测试完成\n\n");
}

// 测试光线与球面相交
void test_ray_sphere_intersection() {
    printf("=== 测试光线-球面相交 ===\n");

    // 创建光线
    double origin[3] = {0.0, 0.0, 0.0};
    double direction[3] = {1.0, 0.0, 0.0};
    Ray ray = hala_ray_create(origin, direction, 550e-9);

    // 创建球面 (中心在(5,0,0), 半径2)
    Surface sphere;
    sphere.point[0] = 5.0;
    sphere.point[1] = 0.0;
    sphere.point[2] = 0.0;
    sphere.params[0] = 2.0;  // 半径
    sphere.n1 = 1.0;
    sphere.n2 = 1.5;
    sphere.reflectance = 0.04;
    strcpy(sphere.type, "sphere");

    Intersection hit = hala_ray_sphere_intersect(&ray, &sphere);

    if (hit.hit) {
        printf("相交成功!\n");
        printf("  相交点: (%.2f, %.2f, %.2f)\n", hit.point[0], hit.point[1], hit.point[2]);
        printf("  距离: %.2f\n", hit.t);
        printf("  法向量: (%.2f, %.2f, %.2f)\n", hit.normal[0], hit.normal[1], hit.normal[2]);
    } else {
        printf("未相交\n");
    }

    printf("测试完成\n\n");
}

// 测试反射
void test_reflection() {
    printf("=== 测试反射 ===\n");

    // 入射光线 (45度入射)
    double origin[3] = {0.0, 1.0, 0.0};
    double direction[3] = {1.0, -1.0, 0.0};
    Ray incident = hala_ray_create(origin, direction, 550e-9);

    // 水平平面
    Surface plane;
    plane.point[0] = 0.0;
    plane.point[1] = 0.0;
    plane.point[2] = 0.0;
    plane.normal[0] = 0.0;
    plane.normal[1] = 1.0;
    plane.normal[2] = 0.0;
    plane.reflectance = 0.9;
    strcpy(plane.type, "plane");

    Intersection hit = hala_ray_plane_intersect(&incident, &plane);

    if (hit.hit) {
        Ray reflected = hala_ray_reflect(&incident, &hit, &plane);
        printf("入射方向: (%.2f, %.2f, %.2f)\n",
               incident.direction[0], incident.direction[1], incident.direction[2]);
        printf("反射方向: (%.2f, %.2f, %.2f)\n",
               reflected.direction[0], reflected.direction[1], reflected.direction[2]);
        printf("反射强度: %.2f\n", reflected.intensity);
    }

    printf("测试完成\n\n");
}

// 测试折射
void test_refraction() {
    printf("=== 测试折射 ===\n");

    // 入射光线
    double origin[3] = {0.0, 1.0, 0.0};
    double direction[3] = {0.0, -1.0, 0.0};
    Ray incident = hala_ray_create(origin, direction, 550e-9);

    // 界面 (空气到玻璃)
    Surface interface;
    interface.point[0] = 0.0;
    interface.point[1] = 0.0;
    interface.point[2] = 0.0;
    interface.normal[0] = 0.0;
    interface.normal[1] = 1.0;
    interface.normal[2] = 0.0;
    interface.n1 = 1.0;   // 空气
    interface.n2 = 1.5;   // 玻璃
    interface.reflectance = 0.04;
    strcpy(interface.type, "plane");

    Intersection hit = hala_ray_plane_intersect(&incident, &interface);

    if (hit.hit) {
        Ray refracted = hala_ray_refract(&incident, &hit, &interface);
        printf("入射方向: (%.2f, %.2f, %.2f)\n",
               incident.direction[0], incident.direction[1], incident.direction[2]);
        printf("折射方向: (%.2f, %.2f, %.2f)\n",
               refracted.direction[0], refracted.direction[1], refracted.direction[2]);
        printf("折射强度: %.2f\n", refracted.intensity);

        // Fresnel反射系数
        double cos_i = -incident.direction[1];
        double R = hala_fresnel_reflectance(1.0, 1.5, cos_i);
        printf("Fresnel反射率: %.4f\n", R);
    }

    printf("测试完成\n\n");
}

// 测试全反射
void test_total_internal_reflection() {
    printf("=== 测试全反射 ===\n");

    // 从玻璃到空气的大角度入射
    double origin[3] = {0.0, -1.0, 0.0};
    double direction[3] = {0.866, 0.5, 0.0};  // 60度
    Ray incident = hala_ray_create(origin, direction, 550e-9);

    Surface interface;
    interface.point[0] = 0.0;
    interface.point[1] = 0.0;
    interface.point[2] = 0.0;
    interface.normal[0] = 0.0;
    interface.normal[1] = 1.0;
    interface.normal[2] = 0.0;
    interface.n1 = 1.5;   // 玻璃
    interface.n2 = 1.0;   // 空气
    interface.reflectance = 0.04;
    strcpy(interface.type, "plane");

    Intersection hit = hala_ray_plane_intersect(&incident, &interface);

    if (hit.hit) {
        // 临界角
        double critical_angle = asin(1.0 / 1.5) * 180.0 / M_PI;
        printf("临界角: %.2f°\n", critical_angle);

        double cos_i = fabs(incident.direction[0] * interface.normal[0] +
                           incident.direction[1] * interface.normal[1] +
                           incident.direction[2] * interface.normal[2]);
        double incident_angle = acos(cos_i) * 180.0 / M_PI;
        printf("入射角: %.2f°\n", incident_angle);

        Ray result = hala_ray_refract(&incident, &hit, &interface);
        printf("结果方向: (%.2f, %.2f, %.2f)\n",
               result.direction[0], result.direction[1], result.direction[2]);

        if (incident_angle > critical_angle) {
            printf("发生全反射!\n");
        }
    }

    printf("测试完成\n\n");
}

int main() {
    printf("HaLa 光学模块测试\n");
    printf("==================\n\n");

    test_ray_basic();
    test_ray_plane_intersection();
    test_ray_sphere_intersection();
    test_reflection();
    test_refraction();
    test_total_internal_reflection();

    printf("所有测试完成\n");
    return 0;
}
