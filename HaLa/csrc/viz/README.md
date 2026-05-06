# HaLa 可视化与渲染引擎

## 概述

HaLa可视化与渲染引擎是HaLa科学计算平台的结果表达系统，提供高性能的2D/3D可视化、科学绘图和交互式渲染能力。

## 设计原则

- **Windows平台优先**：Direct3D/Direct2D为主渲染后端
- **高性能渲染**：支持大规模数据可视化
- **统一对象模型**：服从HaLa整机架构
- **自研为主**：最小化外部依赖

## 目录结构

```
viz/
├── viz_core.h/c          # 核心API和上下文管理
├── 2d/                   # 2D可视化
│   └── viz_2d.h/c       # 图形基元、坐标轴、科学绘图
├── 3d/                   # 3D可视化
│   ├── viz_3d.h/c       # 点云、网格、体渲染、流线
│   ├── viz_3d_advanced.h # 高级3D可视化
│   └── viz_3d_advanced.cpp
├── render/               # 渲染后端
│   └── viz_render.h/c   # Direct3D/OpenGL/软件光栅化
├── scientific/           # 科学可视化
│   ├── viz_scientific.h # 体渲染、等值面、流场
│   └── viz_scientific.cpp
├── charts/               # 统计图表
│   ├── viz_charts.h     # 箱线图、热力图、桑基图
│   └── viz_charts.cpp
├── interactive/          # 交互式可视化
│   ├── viz_interactive.h # 缩放、刷选、动画
│   └── viz_interactive.cpp
├── interact/             # 交互模块（原有）
│   └── viz_interact.h/c # 相机控制、对象拾取
└── CMakeLists.txt        # 构建配置
```

## 功能模块

### 1. 核心系统 (viz_core)

- 渲染上下文管理
- 场景对象管理
- 相机系统
- 错误处理

### 2. 2D可视化 (viz_2d)

**图形基元**
- 点、线、折线
- 多边形、矩形、圆形
- 文本渲染

**坐标轴和网格**
- 坐标轴配置
- 网格线
- 刻度和标签

**科学绘图**
- 折线图
- 散点图
- 柱状图
- 等高线图
- 热力图
- 向量场可视化

### 3. 3D可视化 (viz_3d)

**基础图形**
- 3D点和线
- 网格渲染
- 点云显示

**高级可视化**
- 体渲染
- 等值面提取
- 切片显示
- 流线追踪
- 粒子追踪

### 4. 科学可视化 (viz_scientific)

**体渲染 (Volume Rendering)**
- 光线投射、纹理切片、点绘制、剪切变形
- 传输函数编辑和预设
- 光照和梯度着色

**等值面提取 (Isosurface)**
- Marching Cubes算法
- 平滑法线和网格简化
- 多等值面渲染

**流场可视化**
- 流线追踪 (Euler, RK2, RK4)
- 流管和流面
- 粒子系统

**切片和剖面**
- 轴向和任意方向切片
- 多切片显示
- 体数据梯度计算

### 5. 统计图表 (viz_charts)

**分布图表**
- 箱线图 (Box Plot)
- 小提琴图 (Violin Plot)
- 树状图 (Dendrogram)

**关系图表**
- 热力图和相关矩阵
- 散点图矩阵
- 平行坐标图

**流程图表**
- 桑基图 (Sankey Diagram)
- 和弦图 (Chord Diagram)

**多维图表**
- 雷达图 (Radar Chart)

### 6. 交互式可视化 (viz_interactive)

**视图控制**
- 缩放和平移
- 缩放到区域/自动适应
- 平滑过渡动画

**数据交互**
- 矩形/圆形/套索刷选
- 工具提示
- 对象拾取

**动画系统**
- 属性插值 (float, color, position)
- 缓动函数 (linear, ease-in/out, bounce)
- 数据过渡动画

**导出功能**
- 高质量图像 (PNG, JPG, SVG, PDF)
- 动画导出 (GIF, MP4, WebM)
- 自定义分辨率和DPI

### 7. 高级3D可视化 (viz_3d_advanced)

**相机系统**
- 透视/正交投影
- 轨道/飞行/第一人称控制
- 方位角和仰角限制

**3D图表**
- 3D散点图 (点精灵/球体)
- 3D曲面 (函数/参数/网格)
- 几何体 (立方体、球体、圆柱、圆锥、圆环)

**光照和材质**
- Phong/Blinn-Phong/PBR光照
- 方向光、点光源、聚光灯
- 金属度和粗糙度
- 纹理映射 (albedo, normal, metallic, roughness, AO)

**环境光照**
- HDR环境贴图
- 天空盒和辐照度图
- BRDF查找表

**后处理效果**
- 阴影映射
- SSAO (屏幕空间环境光遮蔽)
- 抗锯齿、景深、辉光
- 色调映射 (Reinhard, ACES, Uncharted2)

### 8. 渲染后端 (viz_render)

**渲染器**
- Direct3D 11 (Windows主后端)
- Direct2D (Windows 2D加速)
- OpenGL (跨平台回退)
- 软件光栅化 (CPU回退)

**渲染资源**
- 纹理管理
- 着色器系统
- 帧缓冲
- 光照和材质

**导出功能**
- 离屏渲染
- PNG导出
- PDF导出

### 9. 交互系统 (viz_interact)

**相机控制**
- 旋转、缩放、平移
- 轨迹球控制
- 相机重置

**对象交互**
- 鼠标拾取
- 射线拾取
- 对象选择
- 变换编辑

## 使用示例

### 基础使用

```c
#include "viz_core.h"
#include "2d/viz_2d.h"

// 初始化
hala_viz_context_t* ctx = hala_viz_init(HALA_VIZ_BACKEND_AUTO, 800, 600);
hala_viz_scene_t* scene = hala_viz_scene_create(ctx);

// 绘制折线图
float x_data[] = {0, 1, 2, 3, 4};
float y_data[] = {0, 1, 4, 9, 16};
hala_viz_plot_t* plot = hala_viz_plot_create(scene, HALA_VIZ_PLOT_LINE);
hala_viz_plot_set_data(plot, x_data, y_data, 5);
hala_viz_plot_render(plot);

// 渲染
hala_viz_scene_render(scene);

// 清理
hala_viz_plot_destroy(plot);
hala_viz_scene_destroy(scene);
hala_viz_destroy(ctx);
```

### 3D可视化

```c
#include "viz_core.h"
#include "3d/viz_3d.h"

// 创建点云
hala_viz_pointcloud_t* pc = hala_viz_pointcloud_create(scene);
hala_viz_pointcloud_set_points(pc, points, point_count);
hala_viz_pointcloud_set_colors(pc, colors, point_count);
hala_viz_pointcloud_render(pc);

// 体渲染
hala_viz_volume_t* volume = hala_viz_volume_create(scene);
hala_viz_volume_set_data(volume, data, width, height, depth);
hala_viz_volume_render(volume);
```

### 科学可视化示例

```c
#include "scientific/viz_scientific.h"

// 体渲染
hala_viz_transfer_function_t* tf = hala_viz_transfer_function_preset("rainbow");
hala_viz_volume_params_t params = {
    .method = HALA_VIZ_VOLUME_RAYCASTING,
    .sampling_rate = 1.0f,
    .enable_shading = 1
};
hala_viz_volume_render_advanced(volume, tf, &params);

// Marching Cubes等值面
hala_viz_isosurface_params_t iso_params = {
    .isovalue = 0.5f,
    .smooth_normals = 1,
    .decimate = 1
};
hala_viz_mesh_t* mesh = hala_viz_marching_cubes(volume, &iso_params);

// 流线追踪
hala_viz_point3d_t seeds[] = {{10, 10, 10}, {20, 20, 20}};
hala_viz_streamline_params_t stream_params = {
    .method = HALA_VIZ_STREAMLINE_RK4,
    .step_size = 0.1f,
    .max_steps = 1000
};
hala_viz_streamlines(scene, u_data, v_data, w_data, 
                     width, height, depth, seeds, 2, &stream_params);
```

### 统计图表示例

```c
#include "charts/viz_charts.h"

// 箱线图
hala_viz_chart_t* chart = hala_viz_boxplot_create(scene);
const float* datasets[] = {data1, data2, data3};
const size_t sizes[] = {100, 150, 120};
const char* labels[] = {"Group A", "Group B", "Group C"};
hala_viz_boxplot_from_raw(chart, datasets, sizes, labels, 3);

// 热力图
hala_viz_chart_t* heatmap = hala_viz_heatmap_create(scene);
hala_viz_heatmap_params_t hm_params = {
    .color_min = {0.0f, 0.0f, 1.0f, 1.0f},
    .color_max = {1.0f, 0.0f, 0.0f, 1.0f},
    .show_values = 1
};
hala_viz_heatmap_set_data(heatmap, data, rows, cols, 
                          row_labels, col_labels, &hm_params);

// 相关矩阵
hala_viz_correlation_matrix(scene, datasets, sizes, labels, count, &hm_params);
```

### 交互式可视化示例

```c
#include "interactive/viz_interactive.h"

// 启用缩放和平移
hala_viz_enable_interaction(scene, HALA_VIZ_INTERACT_ZOOM);
hala_viz_enable_interaction(scene, HALA_VIZ_INTERACT_PAN);

// 数据刷选
void on_brush(const size_t* indices, size_t count, void* user_data) {
    printf("Selected %zu points\n", count);
}
hala_viz_enable_brush(scene, HALA_VIZ_BRUSH_RECT, on_brush, NULL);

// 动画
hala_viz_animation_t* anim = hala_viz_animation_create(scene, 2.0f, 
                                                       HALA_VIZ_ANIM_EASE_IN_OUT);
float zoom = 1.0f;
hala_viz_animate_float(anim, &zoom, 1.0f, 2.0f);
hala_viz_animation_play(anim);

// 导出高质量图像
hala_viz_export_image(scene, "output.png", 3840, 2160, 300, "png");
```

### 高级3D可视化示例

```c
#include "3d/viz_3d_advanced.h"

// 相机控制
hala_viz_orbit_params_t orbit = {
    .target = {0, 0, 0},
    .distance = 10.0f,
    .azimuth = 0.0f,
    .elevation = 0.5f
};
hala_viz_camera_set_orbit(camera, &orbit);

// 3D散点图
hala_viz_scatter3d_params_t scatter_params = {
    .point_size = 5.0f,
    .use_spheres = 1,
    .alpha = 0.8f
};
hala_viz_scatter3d(scene, x_data, y_data, z_data, colors, sizes, count, &scatter_params);

// PBR材质
hala_viz_pbr_material_t* material = hala_viz_pbr_material_create();
material->albedo = (hala_viz_color_t){0.8f, 0.1f, 0.1f, 1.0f};
material->metallic = 0.9f;
material->roughness = 0.2f;

hala_viz_mesh_t* sphere = hala_viz_mesh3d_create_sphere(scene, 1.0f, 32, 32);
hala_viz_mesh_set_pbr_material(sphere, material);

// 添加光源
hala_viz_add_point_light(scene, (hala_viz_point3d_t){5, 5, 5},
                         (hala_viz_color_t){1, 1, 1, 1}, 100.0f, 50.0f);

// 后处理
hala_viz_enable_ssao(scene, 0.5f, 0.025f);
hala_viz_enable_bloom(scene, 0.8f, 0.3f);
hala_viz_set_tonemapping(scene, HALA_VIZ_TONEMAP_ACES, 1.0f);
```

## 构建

### Windows (MSVC)

```bash
mkdir build
cd build
cmake .. -G "Visual Studio 17 2022" -A x64
cmake --build . --config Release
```

### Windows (MinGW)

```bash
mkdir build
cd build
cmake .. -G "MinGW Makefiles"
cmake --build .
```

## 依赖

### 必需
- C11编译器
- CMake 3.15+

### Windows平台
- Direct3D 11
- Direct2D
- DirectWrite

### 可选
- OpenGL (跨平台回退)

## 性能优化

- **SIMD加速**：AVX2/AVX-512优化
- **GPU加速**：Direct3D/CUDA路径
- **多线程**：任务并行渲染
- **LOD**：大规模数据分级显示

## 开发状态

当前版本：0.1.0 (骨架实现)

### 已完成
- [x] 核心API设计
- [x] 模块结构划分
- [x] 接口定义
- [x] 科学可视化模块 (体渲染、等值面、流场)
- [x] 统计图表模块 (箱线图、热力图、桑基图等)
- [x] 交互式可视化模块 (缩放、刷选、动画)
- [x] 高级3D可视化模块 (PBR、光照、后处理)

### 进行中
- [ ] Direct3D后端实现
- [ ] 2D图形基元
- [ ] 3D网格渲染
- [ ] 科学可视化算法优化
- [ ] 统计图表渲染实现
- [ ] 交互系统集成

### 计划中
- [ ] 完整的Marching Cubes实现
- [ ] GPU加速体渲染
- [ ] 高级流场可视化算法
- [ ] 更多统计图表类型
- [ ] 动画导出功能
- [ ] SVG/PDF矢量导出
- [ ] 完整示例和文档

## 对标产品

- MATLAB Graphics
- Matplotlib
- VTK
- ParaView
- Plotly

## 文档

详细开发计划参见：
`xunlie/Kimi_Agent_HaLa核心计划/12_HaLa_Visualization_Rendering_and_Report_Plan.md`

## 许可

HaLa项目内部使用
