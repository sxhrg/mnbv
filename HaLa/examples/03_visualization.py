"""
HaLa 示例：可视化

演示 2D/3D 绑图功能。
"""

import numpy as np
from hala.numeric import linspace, rand, randn, array
from hala.visualization import *
from hala.visualization.plot3d import meshgrid

print("=" * 50)
print("HaLa 可视化示例")
print("=" * 50)

# ============ 1. 基础线图 ============
print("\n1. 基础线图")
print("-" * 30)

x = linspace(0, 2*np.pi, 100)
y1 = np.sin(x.data)
y2 = np.cos(x.data)

figure(figsize=(10, 4))

subplot(1, 2, 1)
plot(x, y1, label='sin(x)', color='blue')
plot(x, y2, label='cos(x)', color='red', linestyle='--')
title('三角函数')
xlabel('x')
ylabel('y')
legend()
grid(True)

subplot(1, 2, 2)
plot(x, y1**2 + y2**2, color='green', linewidth=2)
title('sin²(x) + cos²(x) = 1')
xlabel('x')
ylabel('y')
ylim(0, 1.5)
grid(True)

tight_layout()
savefig('01_line_plot.png', dpi=150)
print("已保存: 01_line_plot.png")
close()

# ============ 2. 散点图 ============
print("\n2. 散点图")
print("-" * 30)

n = 100
x = randn(n)
y = randn(n)
colors = x.data + y.data
sizes = np.abs(x.data * y.data) * 100 + 10

figure(figsize=(8, 6))
scatter(x, y, c=colors, s=sizes, cmap='viridis', alpha=0.7)
colorbar(label='x + y')
title('散点图示例')
xlabel('x')
ylabel('y')
grid(True, alpha=0.3)
savefig('02_scatter_plot.png', dpi=150)
print("已保存: 02_scatter_plot.png")
close()

# ============ 3. 柱状图和直方图 ============
print("\n3. 柱状图和直方图")
print("-" * 30)

figure(figsize=(12, 4))

# 柱状图
subplot(1, 3, 1)
categories = ['A', 'B', 'C', 'D', 'E']
values = [23, 45, 56, 78, 32]
bar(categories, values, color=['#FF6B6B', '#4ECDC4', '#45B7D1', '#96CEB4', '#FFEAA7'])
title('柱状图')
ylabel('值')

# 直方图
subplot(1, 3, 2)
data = randn(1000)
hist(data, bins=30, color='steelblue', edgecolor='white', alpha=0.8)
title('直方图 (正态分布)')
xlabel('值')
ylabel('频数')

# 饼图
subplot(1, 3, 3)
sizes = [30, 25, 20, 15, 10]
labels = ['产品A', '产品B', '产品C', '产品D', '其他']
pie(sizes, labels=labels, autopct='%1.1f%%', startangle=90)
title('饼图')

tight_layout()
savefig('03_bar_hist_pie.png', dpi=150)
print("已保存: 03_bar_hist_pie.png")
close()

# ============ 4. 等高线图 ============
print("\n4. 等高线图")
print("-" * 30)

x = linspace(-3, 3, 100)
y = linspace(-3, 3, 100)
X, Y = meshgrid(x, y)
Z = np.sin(X.data) * np.cos(Y.data)

figure(figsize=(12, 5))

subplot(1, 2, 1)
contour(X, Y, Z, levels=20, cmap='RdYlBu')
colorbar(label='z')
title('等高线图')
xlabel('x')
ylabel('y')

subplot(1, 2, 2)
contourf(X, Y, Z, levels=20, cmap='RdYlBu')
colorbar(label='z')
title('填充等高线图')
xlabel('x')
ylabel('y')

tight_layout()
savefig('04_contour.png', dpi=150)
print("已保存: 04_contour.png")
close()

# ============ 5. 图像显示 ============
print("\n5. 图像/矩阵显示")
print("-" * 30)

# 创建示例数据
data = np.random.rand(20, 20)

figure(figsize=(10, 4))

subplot(1, 2, 1)
imshow(data, cmap='hot')
colorbar(label='值')
title('热力图 (hot)')

subplot(1, 2, 2)
imshow(data, cmap='viridis')
colorbar(label='值')
title('热力图 (viridis)')

tight_layout()
savefig('05_imshow.png', dpi=150)
print("已保存: 05_imshow.png")
close()

# ============ 6. 3D 曲面图 ============
print("\n6. 3D 曲面图")
print("-" * 30)

x = linspace(-3, 3, 50)
y = linspace(-3, 3, 50)
X, Y = meshgrid(x, y)
Z = np.sin(np.sqrt(X.data**2 + Y.data**2))

figure(figsize=(12, 5))

# 曲面图
subplot(1, 2, 1, projection='3d')
surface(X, Y, Z, cmap='viridis', alpha=0.9)
title('3D 曲面图')

# 线框图
subplot(1, 2, 2, projection='3d')
wireframe(X, Y, Z, color='blue', rstride=2, cstride=2)
title('3D 线框图')

tight_layout()
savefig('06_3d_surface.png', dpi=150)
print("已保存: 06_3d_surface.png")
close()

# ============ 7. 3D 散点图和线图 ============
print("\n7. 3D 散点图和线图")
print("-" * 30)

figure(figsize=(12, 5))

# 3D 散点图
subplot(1, 2, 1, projection='3d')
n = 200
x = randn(n)
y = randn(n)
z = randn(n)
scatter3d(x, y, z, c=z.data, cmap='plasma', s=20)
title('3D 散点图')

# 3D 参数曲线
subplot(1, 2, 2, projection='3d')
t = linspace(0, 4*np.pi, 200)
x = np.cos(t.data)
y = np.sin(t.data)
z = t.data / (4*np.pi)
plot3d(x, y, z, color='red', linewidth=2)
title('3D 螺旋线')

tight_layout()
savefig('07_3d_scatter_line.png', dpi=150)
print("已保存: 07_3d_scatter_line.png")
close()

# ============ 8. 误差棒和填充 ============
print("\n8. 误差棒和填充区域")
print("-" * 30)

x = linspace(0, 10, 20)
y = np.sin(x.data)
yerr = 0.1 + 0.1 * np.random.rand(20)

figure(figsize=(12, 4))

subplot(1, 2, 1)
errorbar(x, y, yerr=yerr, fmt='o-', capsize=3, label='数据')
title('误差棒图')
xlabel('x')
ylabel('y')
legend()
grid(True)

subplot(1, 2, 2)
x = linspace(0, 2*np.pi, 100)
y = np.sin(x.data)
plot(x, y, 'b-', linewidth=2, label='sin(x)')
fill_between(x, y - 0.2, y + 0.2, alpha=0.3, label='±0.2')
title('填充区域')
xlabel('x')
ylabel('y')
legend()
grid(True)

tight_layout()
savefig('08_errorbar_fill.png', dpi=150)
print("已保存: 08_errorbar_fill.png")
close()

print("\n" + "=" * 50)
print("所有图形已保存!")
print("=" * 50)
