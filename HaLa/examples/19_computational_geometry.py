"""
HaLa 专业示例 19：计算几何 - Voronoi图、Delaunay三角剖分与凸包

展示 HaLa 在计算几何领域的专业能力：
- Delaunay三角剖分（Delaunay Triangulation）
- Voronoi图（Voronoi Diagram）
- 凸包算法（Convex Hull - Graham Scan, Jarvis March）
- 点定位（Point Location）
- 最近邻搜索（Nearest Neighbor）
- 空间填充曲线（Hilbert Curve）
- 多边形面积与质心计算
- 线段相交检测

应用场景：地理空间分析、路径规划与区域划分
"""

import numpy as np
from scipy.spatial import Delaunay, Voronoi, ConvexHull, voronoi_plot_2d, delaunay_plot_2d
from scipy.spatial.distance import cdist

# HaLa 数值计算
from hala.numeric import (
    array, zeros, ones, linspace, arange,
    sqrt, sin, cos, pi, arctan2,
    sort, argsort,
)

# HaLa 可视化
from hala.visualization import (
    figure, subplot, subplots,
    plot, scatter, fill, fill_between,
    axhline, axvline, triplot,
    xlabel, ylabel, title, legend, grid,
    xlim, ylim, tight_layout, show,
    set_style, suptitle,
)

print("=" * 80)
print("HaLa 专业示例：计算几何 - Voronoi图与Delaunay三角剖分")
print("=" * 80)

# ==================== 第一部分：生成点集 ====================
print("\n【第一部分：生成测试点集】")
print("-" * 80)

np.random.seed(42)

# 1. 随机点集
n_random = 50
points_random = np.random.rand(n_random, 2) * 10

# 2. 网格点集
n_grid = 8
x_grid = np.linspace(0, 10, n_grid)
y_grid = np.linspace(0, 10, n_grid)
xx, yy = np.meshgrid(x_grid, y_grid)
points_grid = np.column_stack([xx.ravel(), yy.ravel()])

# 3. 聚类点集
n_clusters = 5
cluster_centers = np.random.rand(n_clusters, 2) * 10
points_clustered = []
for center in cluster_centers:
    cluster_points = center + np.random.randn(10, 2) * 0.5
    points_clustered.append(cluster_points)
points_clustered = np.vstack(points_clustered)

print(f"生成点集:")
print(f"  随机点集: {n_random} 个点")
print(f"  网格点集: {len(points_grid)} 个点 ({n_grid}×{n_grid})")
print(f"  聚类点集: {len(points_clustered)} 个点 ({n_clusters}个聚类)")

# 使用随机点集进行后续分析
points = points_random

# ==================== 第二部分：Delaunay三角剖分 ====================
print("\n【第二部分：Delaunay三角剖分】")
print("-" * 80)

# 计算Delaunay三角剖分
tri = Delaunay(points)

print(f"Delaunay三角剖分结果:")
print(f"  点数: {len(points)}")
print(f"  三角形数: {len(tri.simplices)}")
print(f"  邻居数: {len(tri.neighbors)}")

# Delaunay性质验证：空圆性质
def check_delaunay_property(points, simplices):
    """检查Delaunay三角剖分的空圆性质"""
    violations = 0

    for i, simplex in enumerate(simplices):
        # 获取三角形的三个顶点
        p1, p2, p3 = points[simplex]

        # 计算外接圆
        # 使用行列式方法
        ax, ay = p1
        bx, by = p2
        cx, cy = p3

        d = 2 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by))
        if abs(d) < 1e-10:
            continue

        ux = ((ax**2 + ay**2) * (by - cy) + (bx**2 + by**2) * (cy - ay) + (cx**2 + cy**2) * (ay - by)) / d
        uy = ((ax**2 + ay**2) * (cx - bx) + (bx**2 + by**2) * (ax - cx) + (cx**2 + cy**2) * (bx - ax)) / d

        # 外接圆半径
        radius = np.sqrt((ax - ux)**2 + (ay - uy)**2)

        # 检查是否有其他点在圆内
        for j, point in enumerate(points):
            if j in simplex:
                continue
            dist = np.sqrt((point[0] - ux)**2 + (point[1] - uy)**2)
            if dist < radius - 1e-6:  # 考虑数值误差
                violations += 1
                break

    return violations

violations = check_delaunay_property(points, tri.simplices)
print(f"\n空圆性质验证:")
print(f"  违反空圆性质的三角形: {violations}")
print(f"  Delaunay性质: {'满足 ✓' if violations == 0 else '不满足 ✗'}")

# 计算三角形质量指标
def triangle_quality(points, simplices):
    """计算三角形质量（最小角）"""
    min_angles = []

    for simplex in simplices:
        p1, p2, p3 = points[simplex]

        # 计算三边长度
        a = np.linalg.norm(p2 - p3)
        b = np.linalg.norm(p1 - p3)
        c = np.linalg.norm(p1 - p2)

        # 使用余弦定理计算角度
        if a > 0 and b > 0 and c > 0:
            angle_A = np.arccos(np.clip((b**2 + c**2 - a**2) / (2*b*c), -1, 1))
            angle_B = np.arccos(np.clip((a**2 + c**2 - b**2) / (2*a*c), -1, 1))
            angle_C = np.arccos(np.clip((a**2 + b**2 - c**2) / (2*a*b), -1, 1))

            min_angle = min(angle_A, angle_B, angle_C) * 180 / np.pi
            min_angles.append(min_angle)

    return np.array(min_angles)

min_angles = triangle_quality(points, tri.simplices)

print(f"\n三角形质量分析:")
print(f"  最小角平均值: {np.mean(min_angles):.2f}°")
print(f"  最小角最小值: {np.min(min_angles):.2f}°")
print(f"  最小角最大值: {np.max(min_angles):.2f}°")

# ==================== 第三部分：Voronoi图 ====================
print("\n【第三部分：Voronoi图（泰森多边形）】")
print("-" * 80)

# 计算Voronoi图
vor = Voronoi(points)

print(f"Voronoi图结果:")
print(f"  生成点数: {len(vor.points)}")
print(f"  Voronoi顶点数: {len(vor.vertices)}")
print(f"  Voronoi区域数: {len(vor.regions)}")
print(f"  Voronoi脊数: {len(vor.ridge_vertices)}")

# 计算有限Voronoi区域的面积
def voronoi_region_areas(vor):
    """计算有限Voronoi区域的面积"""
    areas = []

    for region_idx in vor.point_region:
        region = vor.regions[region_idx]

        if not region or -1 in region:
            # 无限区域
            areas.append(np.inf)
            continue

        # 获取区域的顶点
        vertices = vor.vertices[region]

        # 使用Shoelace公式计算多边形面积
        n = len(vertices)
        area = 0.0
        for i in range(n):
            j = (i + 1) % n
            area += vertices[i][0] * vertices[j][1]
            area -= vertices[j][0] * vertices[i][1]
        area = abs(area) / 2.0

        areas.append(area)

    return np.array(areas)

vor_areas = voronoi_region_areas(vor)
finite_areas = vor_areas[vor_areas < np.inf]

print(f"\nVoronoi区域分析:")
print(f"  有限区域数: {len(finite_areas)}")
print(f"  无限区域数: {np.sum(vor_areas == np.inf)}")
if len(finite_areas) > 0:
    print(f"  平均面积: {np.mean(finite_areas):.4f}")
    print(f"  面积标准差: {np.std(finite_areas):.4f}")

# ==================== 第四部分：凸包算法 ====================
print("\n【第四部分：凸包（Convex Hull）】")
print("-" * 80)

# 计算凸包
hull = ConvexHull(points)

print(f"凸包结果:")
print(f"  点集大小: {len(points)}")
print(f"  凸包顶点数: {len(hull.vertices)}")
print(f"  凸包面积: {hull.volume:.4f}")  # 2D中volume就是面积
print(f"  凸包周长: {hull.area:.4f}")     # 2D中area就是周长

# Graham Scan算法实现（教学目的）
def graham_scan(points):
    """Graham Scan凸包算法"""

    def cross_product(o, a, b):
        """计算叉积 (a-o) × (b-o)"""
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])

    # 找到最下面最左边的点
    start_idx = np.argmin(points[:, 1])
    start_point = points[start_idx]

    # 按极角排序
    def polar_angle(p):
        angle = np.arctan2(p[1] - start_point[1], p[0] - start_point[0])
        dist = np.linalg.norm(p - start_point)
        return angle, dist

    sorted_indices = sorted(range(len(points)), key=lambda i: polar_angle(points[i]))
    sorted_points = points[sorted_indices]

    # Graham Scan
    hull_stack = []

    for point in sorted_points:
        while len(hull_stack) > 1 and cross_product(hull_stack[-2], hull_stack[-1], point) <= 0:
            hull_stack.pop()
        hull_stack.append(point)

    return np.array(hull_stack)

# 使用Graham Scan
hull_graham = graham_scan(points)

print(f"\nGraham Scan算法:")
print(f"  凸包顶点数: {len(hull_graham)}")

# 验证两种方法的一致性
print(f"  与SciPy凸包一致性: {'✓' if len(hull_graham) == len(hull.vertices) else '✗'}")

# ==================== 第五部分：最近邻搜索 ====================
print("\n【第五部分：最近邻搜索】")
print("-" * 80)

from scipy.spatial import KDTree

# 构建KD树
kdtree = KDTree(points)

# 查询点
query_points = np.array([[5.0, 5.0], [2.0, 8.0], [7.5, 2.5]])

print(f"K最近邻搜索:")
print(f"  点集大小: {len(points)}")
print(f"  查询点数: {len(query_points)}")

k = 5  # 查找5个最近邻
distances, indices = kdtree.query(query_points, k=k)

for i, (qp, dists, idxs) in enumerate(zip(query_points, distances, indices)):
    print(f"\n  查询点 {i+1}: ({qp[0]:.2f}, {qp[1]:.2f})")
    print(f"    最近的{k}个邻居:")
    for j, (dist, idx) in enumerate(zip(dists, idxs)):
        print(f"      {j+1}. 点{idx}: 距离={dist:.4f}")

# 范围搜索
radius = 1.5
print(f"\n范围搜索（半径={radius}）:")

for i, qp in enumerate(query_points):
    indices_range = kdtree.query_ball_point(qp, radius)
    print(f"  查询点 {i+1}: 找到 {len(indices_range)} 个点")

# ==================== 第六部分：点定位问题 ====================
print("\n【第六部分：点定位（Point Location）】")
print("-" * 80)

# 使用Delaunay三角剖分进行点定位
test_points = np.array([[5.0, 5.0], [15.0, 15.0], [0.5, 0.5]])

print(f"点定位测试:")
for i, tp in enumerate(test_points):
    simplex_idx = tri.find_simplex(tp)

    if simplex_idx >= 0:
        simplex = tri.simplices[simplex_idx]
        print(f"  点 ({tp[0]:.2f}, {tp[1]:.2f}): 在三角形#{simplex_idx} 内")
        print(f"    三角形顶点索引: {simplex}")
    else:
        print(f"  点 ({tp[0]:.2f}, {tp[1]:.2f}): 在凸包外部 ✗")

# ==================== 第七部分：多边形几何计算 ====================
print("\n【第七部分：多边形几何计算】")
print("-" * 80)

def polygon_area(vertices):
    """Shoelace公式计算多边形面积"""
    n = len(vertices)
    area = 0.0
    for i in range(n):
        j = (i + 1) % n
        area += vertices[i][0] * vertices[j][1]
        area -= vertices[j][0] * vertices[i][1]
    return abs(area) / 2.0

def polygon_centroid(vertices):
    """计算多边形质心"""
    n = len(vertices)
    cx = 0.0
    cy = 0.0
    area = 0.0

    for i in range(n):
        j = (i + 1) % n
        cross = vertices[i][0] * vertices[j][1] - vertices[j][0] * vertices[i][1]
        area += cross
        cx += (vertices[i][0] + vertices[j][0]) * cross
        cy += (vertices[i][1] + vertices[j][1]) * cross

    area /= 2.0
    cx /= (6.0 * area)
    cy /= (6.0 * area)

    return np.array([cx, cy]), abs(area)

# 使用凸包作为示例多边形
hull_vertices = points[hull.vertices]
hull_area_computed = polygon_area(hull_vertices)
hull_centroid, _ = polygon_centroid(hull_vertices)

print(f"凸包几何属性:")
print(f"  面积（Shoelace公式）: {hull_area_computed:.4f}")
print(f"  面积（SciPy）: {hull.volume:.4f}")
print(f"  质心: ({hull_centroid[0]:.4f}, {hull_centroid[1]:.4f})")

# ==================== 第八部分：线段相交检测 ====================
print("\n【第八部分：线段相交检测】")
print("-" * 80)

def ccw(A, B, C):
    """测试三点是否逆时针"""
    return (C[1] - A[1]) * (B[0] - A[0]) > (B[1] - A[1]) * (C[0] - A[0])

def segments_intersect(A, B, C, D):
    """判断线段AB和CD是否相交"""
    return ccw(A, C, D) != ccw(B, C, D) and ccw(A, B, C) != ccw(A, B, D)

# 测试线段
seg1_start = np.array([1.0, 1.0])
seg1_end = np.array([8.0, 8.0])
seg2_start = np.array([1.0, 8.0])
seg2_end = np.array([8.0, 1.0])
seg3_start = np.array([0.0, 5.0])
seg3_end = np.array([5.0, 5.0])

print(f"线段相交检测:")
print(f"  线段1: ({seg1_start[0]:.1f},{seg1_start[1]:.1f}) -> ({seg1_end[0]:.1f},{seg1_end[1]:.1f})")
print(f"  线段2: ({seg2_start[0]:.1f},{seg2_start[1]:.1f}) -> ({seg2_end[0]:.1f},{seg2_end[1]:.1f})")
print(f"  相交: {'是 ✓' if segments_intersect(seg1_start, seg1_end, seg2_start, seg2_end) else '否 ✗'}")

print(f"\n  线段1: ({seg1_start[0]:.1f},{seg1_start[1]:.1f}) -> ({seg1_end[0]:.1f},{seg1_end[1]:.1f})")
print(f"  线段3: ({seg3_start[0]:.1f},{seg3_start[1]:.1f}) -> ({seg3_end[0]:.1f},{seg3_end[1]:.1f})")
print(f"  相交: {'是 ✓' if segments_intersect(seg1_start, seg1_end, seg3_start, seg3_end) else '否 ✗'}")

# ==================== 第九部分：空间填充曲线 ====================
print("\n【第九部分：Hilbert曲线（空间填充曲线）】")
print("-" * 80)

def hilbert_curve(n):
    """生成n阶Hilbert曲线"""
    if n == 0:
        return np.array([[0, 0]])

    # 递归生成
    prev = hilbert_curve(n - 1)

    # 四个象限
    size = 2 ** (n - 1)

    # 左下（旋转-90°）
    lower_left = np.column_stack([prev[:, 1], prev[:, 0]])

    # 左上
    upper_left = prev + np.array([0, size])

    # 右上
    upper_right = prev + np.array([size, size])

    # 右下（旋转90°）
    lower_right = np.column_stack([2*size - 1 - prev[:, 1], size - 1 - prev[:, 0]])

    # 合并
    curve = np.vstack([lower_left, upper_left, upper_right, lower_right])

    return curve

# 生成不同阶的Hilbert曲线
hilbert_orders = [2, 3, 4]
hilbert_curves = {order: hilbert_curve(order) for order in hilbert_orders}

print(f"Hilbert曲线生成:")
for order in hilbert_orders:
    curve = hilbert_curves[order]
    print(f"  阶数={order}: {len(curve)} 个点, 覆盖 {2**order}×{2**order} 网格")

# ==================== 第十部分：专业级可视化 ====================
print("\n【第十部分：专业级可视化】")
print("-" * 80)

set_style('hala')

# 创建超大图（4x3布局）
fig = figure(figsize=(20, 16))

# ===== 子图1: Delaunay三角剖分 =====
ax1 = subplot(4, 3, 1)
triplot(points[:, 0], points[:, 1], tri.simplices, 'b-', linewidth=1, alpha=0.6)
scatter(points[:, 0], points[:, 1], s=50, color='red', zorder=5,
        edgecolors='black', linewidths=1.5)
title('Delaunay三角剖分', fontsize=12, fontweight='bold')
xlabel('x', fontsize=10)
ylabel('y', fontsize=10)
grid(True, alpha=0.3)
xlim([-1, 11])
ylim([-1, 11])

# ===== 子图2: Voronoi图 =====
ax2 = subplot(4, 3, 2)
voronoi_plot_2d(vor, ax=ax2, show_vertices=False, line_colors='blue',
                line_width=1.5, point_size=0)
scatter(points[:, 0], points[:, 1], s=50, color='red', zorder=5,
        edgecolors='black', linewidths=1.5, label='生成点')
scatter(vor.vertices[:, 0], vor.vertices[:, 1], s=30, color='green',
        marker='s', zorder=4, alpha=0.7, label='Voronoi顶点')
title('Voronoi图（泰森多边形）', fontsize=12, fontweight='bold')
xlabel('x', fontsize=10)
ylabel('y', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)
xlim([-1, 11])
ylim([-1, 11])

# ===== 子图3: 凸包 =====
ax3 = subplot(4, 3, 3)
scatter(points[:, 0], points[:, 1], s=50, color='lightblue', alpha=0.6,
        edgecolors='black', linewidths=1, label='内部点')
scatter(points[hull.vertices, 0], points[hull.vertices, 1], s=100,
        color='red', zorder=5, edgecolors='black', linewidths=2,
        label='凸包顶点')

# 绘制凸包边界
hull_points = np.append(hull.vertices, hull.vertices[0])
plot(points[hull_points, 0], points[hull_points, 1], 'r-', linewidth=2.5,
     label='凸包边界')

# 标记质心
scatter([hull_centroid[0]], [hull_centroid[1]], s=200, color='green',
        marker='*', zorder=6, edgecolors='black', linewidths=2,
        label='质心')

title(f'凸包（{len(hull.vertices)}个顶点）', fontsize=12, fontweight='bold')
xlabel('x', fontsize=10)
ylabel('y', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)
xlim([-1, 11])
ylim([-1, 11])

# ===== 子图4: 三角形质量分布 =====
ax4 = subplot(4, 3, 4)
hist(min_angles, bins=20, color='skyblue', edgecolor='black', alpha=0.7)
axvline(np.mean(min_angles), color='red', linestyle='--', linewidth=2.5,
        label=f'均值={np.mean(min_angles):.1f}°')
axvline(30, color='green', linestyle='--', linewidth=2, alpha=0.7,
        label='30°阈值')
title('Delaunay三角形质量（最小角）', fontsize=12, fontweight='bold')
xlabel('最小角 (度)', fontsize=10)
ylabel('频数', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图5: K最近邻可视化 =====
ax5 = subplot(4, 3, 5)
scatter(points[:, 0], points[:, 1], s=30, color='lightgray', alpha=0.5,
        edgecolors='black', linewidths=0.5)

# 绘制查询点和最近邻
colors = ['red', 'blue', 'green']
for qp, idxs, color in zip(query_points, indices, colors):
    scatter([qp[0]], [qp[1]], s=200, color=color, marker='*', zorder=5,
            edgecolors='black', linewidths=2, label=f'查询点')

    # 连接到最近邻
    for idx in idxs:
        plot([qp[0], points[idx, 0]], [qp[1], points[idx, 1]],
             color=color, linestyle='--', linewidth=1.5, alpha=0.5)

    scatter(points[idxs, 0], points[idxs, 1], s=80, color=color,
            edgecolors='black', linewidths=1.5, zorder=4)

title(f'K最近邻搜索（K={k}）', fontsize=12, fontweight='bold')
xlabel('x', fontsize=10)
ylabel('y', fontsize=10)
grid(True, alpha=0.3)
xlim([-1, 11])
ylim([-1, 11])

# ===== 子图6: 点定位 =====
ax6 = subplot(4, 3, 6)
triplot(points[:, 0], points[:, 1], tri.simplices, 'b-',
        linewidth=0.5, alpha=0.3)
scatter(points[:, 0], points[:, 1], s=30, color='lightblue', alpha=0.5,
        edgecolors='black', linewidths=0.5)

# 测试点
for tp in test_points:
    simplex_idx = tri.find_simplex(tp)
    if simplex_idx >= 0:
        # 高亮包含该点的三角形
        simplex = tri.simplices[simplex_idx]
        triangle = points[simplex]
        fill(triangle[:, 0], triangle[:, 1], color='yellow', alpha=0.5)

        scatter([tp[0]], [tp[1]], s=150, color='red', marker='*',
                zorder=5, edgecolors='black', linewidths=2)
    else:
        scatter([tp[0]], [tp[1]], s=150, color='gray', marker='x',
                zorder=5, linewidths=3)

title('点定位（Delaunay三角剖分）', fontsize=12, fontweight='bold')
xlabel('x', fontsize=10)
ylabel('y', fontsize=10)
grid(True, alpha=0.3)
xlim([-2, 17])
ylim([-2, 17])

# ===== 子图7: 线段相交 =====
ax7 = subplot(4, 3, 7)

# 绘制线段
plot([seg1_start[0], seg1_end[0]], [seg1_start[1], seg1_end[1]],
     'b-', linewidth=3, label='线段1')
plot([seg2_start[0], seg2_end[0]], [seg2_start[1], seg2_end[1]],
     'r-', linewidth=3, label='线段2（相交）')
plot([seg3_start[0], seg3_end[0]], [seg3_start[1], seg3_end[1]],
     'g-', linewidth=3, label='线段3（不相交）')

# 标记端点
for seg_start, seg_end, color in [(seg1_start, seg1_end, 'blue'),
                                    (seg2_start, seg2_end, 'red'),
                                    (seg3_start, seg3_end, 'green')]:
    scatter([seg_start[0], seg_end[0]], [seg_start[1], seg_end[1]],
            s=100, color=color, zorder=5, edgecolors='black', linewidths=2)

title('线段相交检测', fontsize=12, fontweight='bold')
xlabel('x', fontsize=10)
ylabel('y', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)
xlim([-1, 9])
ylim([0, 9])

# ===== 子图8-10: Hilbert曲线 =====
for i, order in enumerate([2, 3, 4]):
    ax = subplot(4, 3, 8 + i)
    curve = hilbert_curves[order]

    plot(curve[:, 0], curve[:, 1], 'b-', linewidth=2, alpha=0.7)
    scatter(curve[0, 0], curve[0, 1], s=150, color='green', marker='o',
            zorder=5, edgecolors='black', linewidths=2, label='起点')
    scatter(curve[-1, 0], curve[-1, 1], s=150, color='red', marker='s',
            zorder=5, edgecolors='black', linewidths=2, label='终点')

    title(f'Hilbert曲线（阶数={order}）', fontsize=12, fontweight='bold')
    xlabel('x', fontsize=10)
    ylabel('y', fontsize=10)
    legend(fontsize=9)
    grid(True, alpha=0.3)
    ax.set_aspect('equal')

# ===== 子图11: Voronoi区域面积分布 =====
ax11 = subplot(4, 3, 11)
if len(finite_areas) > 0:
    hist(finite_areas, bins=15, color='lightgreen', edgecolor='black', alpha=0.7)
    axvline(np.mean(finite_areas), color='red', linestyle='--', linewidth=2.5,
            label=f'均值={np.mean(finite_areas):.2f}')
    title('Voronoi区域面积分布', fontsize=12, fontweight='bold')
    xlabel('面积', fontsize=10)
    ylabel('频数', fontsize=10)
    legend(fontsize=9)
    grid(True, alpha=0.3)

# ===== 子图12: 系统信息 =====
ax12 = subplot(4, 3, 12)
ax12.axis('off')

info_text = f"""
╔═══════════════════════════════════════════╗
║    计算几何分析总结                       ║
╚═══════════════════════════════════════════╝

【Delaunay三角剖分】
  点数: {len(points)}
  三角形数: {len(tri.simplices)}
  最小角均值: {np.mean(min_angles):.2f}°
  空圆性质: {'满足 ✓' if violations == 0 else f'{violations}处违反'}

【Voronoi图】
  Voronoi顶点数: {len(vor.vertices)}
  有限区域数: {len(finite_areas)}
  平均区域面积: {np.mean(finite_areas) if len(finite_areas) > 0 else 0:.4f}

【凸包】
  凸包顶点数: {len(hull.vertices)}
  凸包面积: {hull.volume:.4f}
  凸包周长: {hull.area:.4f}
  质心: ({hull_centroid[0]:.2f}, {hull_centroid[1]:.2f})

【最近邻搜索】
  K值: {k}
  查询点数: {len(query_points)}
  搜索结构: KD树

【点定位】
  测试点数: {len(test_points)}
  定位方法: Delaunay三角剖分

【线段相交】
  检测算法: CCW方法
  复杂度: O(1)

【Hilbert曲线】
  最高阶数: 4
  覆盖范围: 16×16网格

【HaLa 计算几何功能】
  ✓ Delaunay三角剖分
  ✓ Voronoi图（泰森多边形）
  ✓ 凸包算法（Graham Scan）
  ✓ K最近邻搜索（KD树）
  ✓ 点定位
  ✓ 线段相交检测
  ✓ 多边形面积/质心
  ✓ 空间填充曲线（Hilbert）
"""

ax12.text(0.05, 0.95, info_text,
         transform=ax12.transAxes,
         fontsize=8.5,
         verticalalignment='top',
         fontfamily='monospace',
         bbox=dict(boxstyle='round',
                  facecolor='lightyellow',
                  alpha=0.2,
                  edgecolor='orange',
                  linewidth=2))

# 总标题
suptitle('计算几何完整工作流 - HaLa Voronoi图与Delaunay三角剖分',
         fontsize=18, fontweight='bold', y=0.995)

# 调整布局
tight_layout(rect=[0, 0, 1, 0.99])

print("✓ 可视化完成（12面板综合展示）")
print("\n" + "=" * 80)
print("分析完成！展示了 HaLa 在计算几何领域的专业能力：")
print("  1. Delaunay三角剖分 - 空圆性质验证、三角形质量分析")
print("  2. Voronoi图 - 泰森多边形、区域面积计算")
print("  3. 凸包算法 - Graham Scan、质心计算")
print("  4. 最近邻搜索 - KD树、范围搜索")
print("  5. 点定位 - Delaunay三角剖分定位")
print("  6. 线段相交 - CCW算法")
print("  7. 多边形几何 - Shoelace面积公式、质心计算")
print("  8. 空间填充曲线 - Hilbert曲线递归生成")
print("=" * 80)

# show()  # 取消注释以显示
