/**
 * HaLa Visualization Engine - Example Usage
 * 可视化引擎使用示例
 */

#include "viz_core.h"
#include "2d/viz_2d.h"
#include "3d/viz_3d.h"
#include "render/viz_render.h"
#include "interact/viz_interact.h"

#include <stdio.h>
#include <math.h>

/* 示例1：2D折线图 */
void example_2d_line_plot(void) {
    printf("Example 1: 2D Line Plot\n");

    /* 初始化 */
    hala_viz_context_t* ctx = hala_viz_init(HALA_VIZ_BACKEND_AUTO, 800, 600);
    if (!ctx) {
        printf("Failed to initialize visualization context\n");
        return;
    }

    hala_viz_scene_t* scene = hala_viz_scene_create(ctx);

    /* 准备数据 */
    float x_data[100], y_data[100];
    for (int i = 0; i < 100; i++) {
        x_data[i] = i * 0.1f;
        y_data[i] = sinf(x_data[i]);
    }

    /* 创建坐标轴 */
    hala_viz_axis_t* axis = hala_viz_axis_create(scene);
    hala_viz_axis_set_range(axis, 0.0f, 10.0f, -1.0f, 1.0f);
    hala_viz_axis_set_labels(axis, "X", "Y");

    /* 创建折线图 */
    hala_viz_plot_t* plot = hala_viz_plot_create(scene, HALA_VIZ_PLOT_LINE);
    hala_viz_plot_set_data(plot, x_data, y_data, 100);

    hala_viz_color_t blue = {0.0f, 0.0f, 1.0f, 1.0f};
    hala_viz_plot_set_style(plot, blue, 2.0f, HALA_VIZ_LINE_SOLID, HALA_VIZ_MARKER_NONE);

    /* 渲染 */
    hala_viz_axis_render(axis);
    hala_viz_plot_render(plot);
    hala_viz_scene_render(scene);

    /* 导出 */
    hala_viz_export_png(scene, "line_plot.png", 800, 600);

    /* 清理 */
    hala_viz_plot_destroy(plot);
    hala_viz_axis_destroy(axis);
    hala_viz_scene_destroy(scene);
    hala_viz_destroy(ctx);

    printf("Line plot saved to line_plot.png\n");
}

/* 示例2：3D点云 */
void example_3d_pointcloud(void) {
    printf("Example 2: 3D Point Cloud\n");

    hala_viz_context_t* ctx = hala_viz_init(HALA_VIZ_BACKEND_AUTO, 800, 600);
    if (!ctx) return;

    hala_viz_scene_t* scene = hala_viz_scene_create(ctx);

    /* 创建相机 */
    hala_viz_camera_t* camera = hala_viz_camera_create(ctx);
    hala_viz_point3d_t eye = {5.0f, 5.0f, 5.0f};
    hala_viz_point3d_t target = {0.0f, 0.0f, 0.0f};
    hala_viz_point3d_t up = {0.0f, 1.0f, 0.0f};
    hala_viz_camera_look_at(camera, eye, target, up);

    /* 生成点云数据 */
    int n_points = 1000;
    float* points = (float*)malloc(n_points * 3 * sizeof(float));
    float* colors = (float*)malloc(n_points * 4 * sizeof(float));

    for (int i = 0; i < n_points; i++) {
        float t = i / (float)n_points * 2.0f * 3.14159f;
        points[i*3 + 0] = cosf(t);
        points[i*3 + 1] = sinf(t);
        points[i*3 + 2] = t * 0.1f;

        colors[i*4 + 0] = (float)i / n_points;
        colors[i*4 + 1] = 0.5f;
        colors[i*4 + 2] = 1.0f - (float)i / n_points;
        colors[i*4 + 3] = 1.0f;
    }

    /* 创建点云 */
    hala_viz_pointcloud_t* pc = hala_viz_pointcloud_create(scene);
    hala_viz_pointcloud_set_points(pc, points, n_points);
    hala_viz_pointcloud_set_colors(pc, colors, n_points);
    hala_viz_pointcloud_set_point_size(pc, 3.0f);

    /* 渲染 */
    hala_viz_pointcloud_render(pc);
    hala_viz_scene_render(scene);

    /* 导出 */
    hala_viz_export_png(scene, "pointcloud.png", 800, 600);

    /* 清理 */
    free(points);
    free(colors);
    hala_viz_pointcloud_destroy(pc);
    hala_viz_camera_destroy(camera);
    hala_viz_scene_destroy(scene);
    hala_viz_destroy(ctx);

    printf("Point cloud saved to pointcloud.png\n");
}

/* 示例3：热力图 */
void example_heatmap(void) {
    printf("Example 3: Heatmap\n");

    hala_viz_context_t* ctx = hala_viz_init(HALA_VIZ_BACKEND_AUTO, 800, 600);
    if (!ctx) return;

    hala_viz_scene_t* scene = hala_viz_scene_create(ctx);

    /* 生成热力图数据 */
    int width = 50, height = 50;
    float* data = (float*)malloc(width * height * sizeof(float));

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            float fx = (x - width/2) / (float)width * 4.0f;
            float fy = (y - height/2) / (float)height * 4.0f;
            data[y * width + x] = sinf(fx) * cosf(fy);
        }
    }

    /* 绘制热力图 */
    hala_viz_color_t color_min = {0.0f, 0.0f, 1.0f, 1.0f};
    hala_viz_color_t color_max = {1.0f, 0.0f, 0.0f, 1.0f};
    hala_viz_heatmap(scene, data, width, height, color_min, color_max);

    /* 渲染和导出 */
    hala_viz_scene_render(scene);
    hala_viz_export_png(scene, "heatmap.png", 800, 600);

    /* 清理 */
    free(data);
    hala_viz_scene_destroy(scene);
    hala_viz_destroy(ctx);

    printf("Heatmap saved to heatmap.png\n");
}

/* 示例4：体渲染 */
void example_volume_rendering(void) {
    printf("Example 4: Volume Rendering\n");

    hala_viz_context_t* ctx = hala_viz_init(HALA_VIZ_BACKEND_AUTO, 800, 600);
    if (!ctx) return;

    hala_viz_scene_t* scene = hala_viz_scene_create(ctx);

    /* 生成体数据 */
    int width = 64, height = 64, depth = 64;
    float* volume_data = (float*)malloc(width * height * depth * sizeof(float));

    for (int z = 0; z < depth; z++) {
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                float fx = (x - width/2) / (float)width;
                float fy = (y - height/2) / (float)height;
                float fz = (z - depth/2) / (float)depth;
                float r = sqrtf(fx*fx + fy*fy + fz*fz);
                volume_data[z * width * height + y * width + x] = expf(-r * 5.0f);
            }
        }
    }

    /* 创建体对象 */
    hala_viz_volume_t* volume = hala_viz_volume_create(scene);
    hala_viz_volume_set_data(volume, volume_data, width, height, depth);

    /* 设置传输函数 */
    hala_viz_color_t colors[2] = {
        {0.0f, 0.0f, 1.0f, 1.0f},
        {1.0f, 0.0f, 0.0f, 1.0f}
    };
    float alphas[2] = {0.0f, 1.0f};
    hala_viz_volume_set_transfer_function(volume, colors, alphas, 2);

    /* 渲染 */
    hala_viz_volume_render(volume);
    hala_viz_scene_render(scene);
    hala_viz_export_png(scene, "volume.png", 800, 600);

    /* 清理 */
    free(volume_data);
    hala_viz_volume_destroy(volume);
    hala_viz_scene_destroy(scene);
    hala_viz_destroy(ctx);

    printf("Volume rendering saved to volume.png\n");
}

int main(void) {
    printf("HaLa Visualization Engine Examples\n");
    printf("===================================\n\n");

    example_2d_line_plot();
    example_3d_pointcloud();
    example_heatmap();
    example_volume_rendering();

    printf("\nAll examples completed!\n");
    return 0;
}
