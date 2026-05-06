# HaLa GIS Module

GIS和地理空间分析模块，提供坐标转换、空间数据结构、空间分析和数据格式支持。

## 功能模块

### 坐标系统 (coordinate/)
- **椭球模型**: WGS84, GRS80, CGCS2000
- **坐标转换**: 大地坐标、笛卡尔坐标、投影坐标
- **地图投影**: 墨卡托、UTM、高斯-克吕格
- **七参数转换**: 坐标系统间转换

### 几何对象 (geometry/)
- **基本几何**: 点、线、面
- **几何操作**: 缓冲区、凸包、简化
- **几何属性**: 面积、长度、边界框

### 空间索引 (spatial/)
- **R树索引**: 高性能空间查询
- **拓扑关系**: 相交、包含、邻接等

### 空间分析 (analysis/)
- **叠加分析**: 并、交、差、对称差
- **网络分析**: 最短路径
- **地形分析**: 坡度、坡向、山体阴影

### 数据格式 (formats/)
- **GeoJSON**: 读写支持
- **Shapefile**: 读写支持
- **GeoTIFF**: 栅格数据读写

## 编译

```bash
mkdir build && cd build
cmake ..
make
```

## Python绑定

```python
import hala_gis

# 初始化
hala_gis.init()

# 坐标转换
x, y, z = hala_gis.geodetic_to_cartesian(lon, lat, height)
lon, lat, h = hala_gis.cartesian_to_geodetic(x, y, z)

# 创建几何对象
point = hala_gis.geometry_create_point(x, y)
bbox = hala_gis.geometry_get_bbox(point)

# 空间索引
index = hala_gis.spatial_index_create(0)  # R-tree
```

## 目录结构

```
gis/
├── gis.h                    # 主头文件
├── gis_types.h              # 类型定义
├── coordinate/              # 坐标系统
│   ├── ellipsoid.h/c       # 椭球模型
│   └── transform.h/c       # 坐标转换
├── geometry/                # 几何对象
│   └── geometry.h/c        # 几何操作
├── spatial/                 # 空间结构
│   ├── spatial_index.h/c   # 空间索引
│   └── topology.h/c        # 拓扑关系
├── analysis/                # 空间分析
│   └── analysis.h/c        # 分析功能
├── formats/                 # 数据格式
│   ├── geojson.h/c         # GeoJSON
│   ├── shapefile.h/c       # Shapefile
│   └── geotiff.h/c         # GeoTIFF
└── bindings/                # 语言绑定
    └── python_bindings.c   # Python接口
```

## 设计原则

- 使用C11实现核心功能
- 高性能空间索引
- 支持大规模数据处理
- 提供Python绑定接口
- 遵循HaLa项目架构规范
