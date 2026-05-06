#ifndef HALA_BIO_RECONSTRUCTION_H
#define HALA_BIO_RECONSTRUCTION_H

#include "../bio_types.h"

#ifdef __cplusplus
extern "C" {
#endif

// 三维网格
typedef struct {
    float* vertices;      // 顶点坐标 (x, y, z)
    uint32_t* triangles;  // 三角形索引
    float* normals;       // 法向量
    size_t n_vertices;
    size_t n_triangles;
} hala_mesh_t;

// 体绘制参数
typedef struct {
    float* transfer_function;  // 传递函数
    size_t tf_size;
    float density_scale;
    float brightness;
} hala_volume_render_params_t;

// Marching Cubes三维重建
int hala_reconstruct_marching_cubes(const hala_dicom_image_t* volume,
                                    double iso_value,
                                    hala_mesh_t* mesh);

// 表面重建
int hala_reconstruct_surface(const hala_segmentation_mask_t* mask,
                             hala_mesh_t* mesh);

// 体绘制
int hala_volume_render(const hala_dicom_image_t* volume,
                       const hala_volume_render_params_t* params,
                       uint8_t* output_image,
                       size_t output_width,
                       size_t output_height);

// 最大密度投影 (MIP)
int hala_mip_render(const hala_dicom_image_t* volume,
                    int axis,
                    uint16_t** output_image,
                    size_t* output_width,
                    size_t* output_height);

// 多平面重建 (MPR)
int hala_mpr_render(const hala_dicom_image_t* volume,
                    double plane_normal[3],
                    double plane_point[3],
                    uint16_t** output_image,
                    size_t* output_width,
                    size_t* output_height);

// 网格平滑
int hala_mesh_smooth(hala_mesh_t* mesh, int iterations);

// 网格简化
int hala_mesh_decimate(hala_mesh_t* mesh, double target_reduction);

// 计算网格法向量
int hala_mesh_compute_normals(hala_mesh_t* mesh);

// 创建网格
hala_mesh_t* hala_mesh_create(size_t n_vertices, size_t n_triangles);

// 销毁网格
void hala_mesh_destroy(hala_mesh_t* mesh);

#ifdef __cplusplus
}
#endif

#endif // HALA_BIO_RECONSTRUCTION_H
