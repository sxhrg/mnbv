# HaLa 电磁场和射频分析模块

## 模块概述

本目录包含HaLa项目的电磁场、射频和光学分析模块，实现从静电静磁到高频电磁、天线、微波网络和光学传播的专业仿真能力。

## 目录结构

```
csrc/
├── em/                    # 电磁场模块
│   ├── maxwell.cpp        # Maxwell方程组求解器
│   ├── fdtd.cpp          # 时域有限差分法(FDTD)
│   ├── fem.cpp           # 频域有限元法(FEM)
│   ├── pml.cpp           # 完美匹配层(PML)边界条件
│   └── hala_em.h         # 电磁场模块头文件
├── rf/                    # 射频模块
│   ├── sparam.cpp        # S参数计算
│   ├── transmission_line.cpp  # 传输线理论
│   ├── antenna.cpp       # 天线分析
│   └── hala_rf.h         # 射频模块头文件
└── optics/               # 光学模块
    ├── raytrace.cpp      # 光线追踪
    └── hala_optics.h     # 光学模块头文件
```

## 电磁场模块 (em/)

### Maxwell方程组求解器 (maxwell.cpp)
- 三维Maxwell方程组数值求解
- 支持任意材料属性（介电常数、磁导率、电导率）
- 时域FDTD更新算法
- 场能量计算
- 点源激励

### 时域有限差分法 (fdtd.cpp)
- Yee网格离散化
- Courant稳定性条件自动计算
- 材料更新系数优化
- 硬源和软源激励
- 高斯脉冲和正弦波源
- Poynting矢量计算
- OpenMP并行加速

### 完美匹配层 (pml.cpp)
- CFS-PML（Complex Frequency Shifted PML）实现
- 多项式分级吸收
- 分裂场辅助变量
- 六面边界支持
- 反射系数可控（典型<-80dB）

### 频域有限元法 (fem.cpp)
- 四面体网格
- 矢量有限元（需完善为Nedelec元素）
- 复数稀疏矩阵组装
- 边界条件应用
- 频域电磁场求解

## 射频模块 (rf/)

### S参数计算 (sparam.cpp)
- 多端口S参数网络
- 回波损耗、插入损耗计算
- 驻波比(VSWR)
- S/Z/Y参数转换
- 二端口级联
- 群延迟
- 稳定性因数K

### 传输线理论 (transmission_line.cpp)
- 微带线、同轴线、带状线特性阻抗
- 传播常数计算
- 反射系数和输入阻抗
- Smith圆图归一化
- 单枝节和双枝节匹配
- 四分之一波长变换器
- 失配损耗计算

### 天线分析 (antenna.cpp)
- 三维方向图计算
- 辐射强度和总功率
- 方向性系数和增益
- 半功率波束宽度(HPBW)
- 前后比
- 有效孔径
- 偶极子、贴片、阵列天线模型

## 光学模块 (optics/)

### 光线追踪 (raytrace.cpp)
- 几何光学光线追踪
- 平面和球面相交
- Snell定律折射
- Fresnel反射系数
- 多代反射/折射
- 强度衰减追踪

## 核心特性

### 性能优化
- OpenMP多线程并行
- 预留GPU加速接口
- 稀疏矩阵优化
- 内存池管理

### 数值稳定性
- CFL条件自动满足
- PML边界低反射
- 数值色散控制
- 浮点精度保护

### 工程实用性
- 标准材料库接口
- 多种激励源
- 场量提取和后处理
- 与FEM/稀疏矩阵模块集成

## 编译要求

- C11标准
- 支持复数运算（complex.h）
- OpenMP（可选，用于并行）
- 链接数学库（-lm）

## 使用示例

### FDTD仿真
```c
// 创建100x100x100网格
FDTDGrid *grid = hala_fdtd_create(100, 100, 100, 1e-3, 1e-3, 1e-3);

// 设置材料
hala_fdtd_set_material_coef(grid, 50, 50, 50, 2.2, 0.0);

// 时间步进
for (int t = 0; t < 1000; t++) {
    double pulse = hala_fdtd_gaussian_pulse(t * grid->dt, 5e-9, 1e-9);
    hala_fdtd_soft_source(grid, 50, 50, 50, 2, pulse);
    hala_fdtd_step(grid);
}

hala_fdtd_destroy(grid);
```

### S参数分析
```c
SParameterNetwork *net = hala_sparam_create(2, 100);

// 设置频率和S参数
for (int i = 0; i < 100; i++) {
    hala_sparam_set_frequency(net, i, 1e9 + i * 1e7);
    // ... 设置S参数值
}

// 计算性能指标
double rl = hala_sparam_return_loss(net, 50, 0);
double vswr = hala_sparam_vswr(net, 50, 0);

hala_sparam_destroy(net);
```

### 天线方向图
```c
Antenna *ant = hala_antenna_create("dipole", 2.4e9, 181, 360);

// 生成半波偶极子方向图
hala_antenna_dipole_pattern(ant, 0.0625);

// 计算参数
double gain = hala_antenna_gain(ant);
double hpbw = hala_antenna_hpbw(ant, 0);

hala_antenna_destroy(ant);
```

## 后续开发

### 待完善功能
1. GPU CUDA/OpenCL加速
2. Nedelec边元素完整实现
3. 自适应网格细化
4. 更多天线类型（喇叭、螺旋、阵列）
5. 波动光学（衍射、干涉）
6. 电磁兼容(EMC)分析
7. 近场到远场变换

### 集成计划
- 与HaLa FEM模块深度集成
- 统一稀疏矩阵求解器
- 可视化接口（VTK/ParaView）
- Python绑定
- 材料数据库

## 参考文档

- HaLa-PLAN-18: 电磁、射频、天线与光学开发文档
- 对标软件: HFSS, CST, COMSOL RF, openEMS, MEEP

## 许可

本模块遵循HaLa项目统一许可协议。
