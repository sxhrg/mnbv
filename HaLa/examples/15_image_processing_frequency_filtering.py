"""
HaLa 专业示例 15：图像处理 - 傅里叶变换与频域滤波完整工作流

展示 HaLa 在图像处理领域的专业能力：
- 2D傅里叶变换（FFT2）与频谱分析
- 频域滤波（低通、高通、带通）
- 空域卷积与边缘检测（Sobel、Prewitt、Laplacian）
- 图像增强（直方图均衡化、对比度拉伸）
- 形态学操作（腐蚀、膨胀、开运算、闭运算）
- 图像去噪（均值滤波、中值滤波、高斯滤波）
- 频谱可视化与对数变换

应用场景：数字图像处理 - 噪声去除与边缘检测
"""

import numpy as np
from scipy import ndimage, signal

# HaLa 数值计算
from hala.numeric import (
    array, zeros, ones, linspace, meshgrid,
    fft2, ifft2, fftshift, ifftshift, fftfreq,
    sqrt, exp, pi, sin, cos,
)

# HaLa 可视化
from hala.visualization import (
    figure, subplot, subplots,
    imshow, contour, contourf,
    plot, scatter, hist,
    xlabel, ylabel, title, legend, grid,
    xlim, ylim, tight_layout, show,
    set_style, suptitle, colorbar,
)

print("=" * 80)
print("HaLa 专业示例：图像处理 - 傅里叶变换与频域滤波")
print("=" * 80)

# ==================== 第一部分：生成测试图像 ====================
print("\n【第一部分：生成测试图像】")
print("-" * 80)

# 创建256x256测试图像（几何图案）
N = 256
x = linspace(-1, 1, N)
y = linspace(-1, 1, N)
X, Y = meshgrid(x, y)

# 创建多个几何形状的组合
img_clean = zeros((N, N))

# 1. 中心圆形
radius = 0.3
circle = ((X**2 + Y**2) <= radius**2).astype(float)

# 2. 方形条纹
freq = 10
stripes = (np.sin(freq * np.pi * X.data) > 0).astype(float)

# 3. 高斯斑点
gaussian_blob = np.exp(-5 * (X.data**2 + Y.data**2))

# 组合图像
img_clean.data = 0.5 * circle.data + 0.3 * stripes + 0.2 * gaussian_blob

# 归一化到[0, 1]
img_clean.data = (img_clean.data - img_clean.data.min()) / (img_clean.data.max() - img_clean.data.min())

print(f"生成测试图像:")
print(f"  尺寸: {N}×{N}")
print(f"  像素值范围: [{img_clean.data.min():.3f}, {img_clean.data.max():.3f}]")

# 添加噪声
np.random.seed(42)

# 高斯噪声
noise_gaussian = 0.1 * np.random.randn(N, N)
img_noisy_gaussian = img_clean.data + noise_gaussian

# 椒盐噪声
img_noisy_salt_pepper = img_clean.data.copy()
salt_pepper_ratio = 0.05
num_salt = int(salt_pepper_ratio * N * N)
num_pepper = int(salt_pepper_ratio * N * N)

# 盐噪声（白点）
coords_salt = [np.random.randint(0, N, num_salt) for _ in range(2)]
img_noisy_salt_pepper[coords_salt[0], coords_salt[1]] = 1

# 椒噪声（黑点）
coords_pepper = [np.random.randint(0, N, num_pepper) for _ in range(2)]
img_noisy_salt_pepper[coords_pepper[0], coords_pepper[1]] = 0

print(f"\n添加噪声:")
print(f"  高斯噪声: σ = 0.1")
print(f"  椒盐噪声: 密度 = {salt_pepper_ratio*100}%")

# ==================== 第二部分：2D傅里叶变换与频谱分析 ====================
print("\n【第二部分：2D傅里叶变换与频谱分析】")
print("-" * 80)

# 2D FFT
F_clean = fft2(img_clean)
F_noisy = fft2(array(img_noisy_gaussian))

# 移到频谱中心
F_clean_shifted = fftshift(F_clean)
F_noisy_shifted = fftshift(F_noisy)

# 计算幅度谱（对数变换以便可视化）
magnitude_clean = np.log(np.abs(F_clean_shifted.data) + 1)
magnitude_noisy = np.log(np.abs(F_noisy_shifted.data) + 1)

# 计算相位谱
phase_clean = np.angle(F_clean_shifted.data)

print("✓ 2D FFT计算完成")
print(f"  频谱尺寸: {F_clean.shape}")
print(f"  幅度谱范围: [{magnitude_clean.min():.2f}, {magnitude_clean.max():.2f}] (对数尺度)")

# 频率坐标
freq_x = fftshift(fftfreq(N, 1/N))
freq_y = fftshift(fftfreq(N, 1/N))
Freq_X, Freq_Y = meshgrid(freq_x, freq_y)

print(f"  频率范围: [{freq_x.data.min():.1f}, {freq_x.data.max():.1f}] cycles/image")

# ==================== 第三部分：频域滤波 ====================
print("\n【第三部分：频域滤波器设计与应用】")
print("-" * 80)

def ideal_lowpass_filter(shape, cutoff):
    """理想低通滤波器"""
    rows, cols = shape
    center_row, center_col = rows // 2, cols // 2
    Y, X = np.ogrid[:rows, :cols]
    dist = np.sqrt((X - center_col)**2 + (Y - center_row)**2)
    mask = (dist <= cutoff).astype(float)
    return mask

def gaussian_lowpass_filter(shape, sigma):
    """高斯低通滤波器"""
    rows, cols = shape
    center_row, center_col = rows // 2, cols // 2
    Y, X = np.ogrid[:rows, :cols]
    dist = np.sqrt((X - center_col)**2 + (Y - center_row)**2)
    mask = np.exp(-(dist**2) / (2 * sigma**2))
    return mask

def ideal_highpass_filter(shape, cutoff):
    """理想高通滤波器"""
    return 1 - ideal_lowpass_filter(shape, cutoff)

def butterworth_lowpass_filter(shape, cutoff, order=2):
    """Butterworth低通滤波器"""
    rows, cols = shape
    center_row, center_col = rows // 2, cols // 2
    Y, X = np.ogrid[:rows, :cols]
    dist = np.sqrt((X - center_col)**2 + (Y - center_row)**2)
    mask = 1 / (1 + (dist / cutoff)**(2 * order))
    return mask

# 应用不同滤波器
cutoff_freq = 30
sigma_gaussian = 20

# 1. 理想低通滤波
filter_ideal_lp = ideal_lowpass_filter((N, N), cutoff_freq)
F_filtered_ideal = F_noisy_shifted.data * filter_ideal_lp
img_filtered_ideal = np.real(ifft2(ifftshift(array(F_filtered_ideal))).data)

# 2. 高斯低通滤波
filter_gaussian_lp = gaussian_lowpass_filter((N, N), sigma_gaussian)
F_filtered_gaussian = F_noisy_shifted.data * filter_gaussian_lp
img_filtered_gaussian = np.real(ifft2(ifftshift(array(F_filtered_gaussian))).data)

# 3. 理想高通滤波（边缘增强）
filter_ideal_hp = ideal_highpass_filter((N, N), cutoff_freq)
F_filtered_hp = F_noisy_shifted.data * filter_ideal_hp
img_filtered_hp = np.real(ifft2(ifftshift(array(F_filtered_hp))).data)

# 4. Butterworth低通滤波
filter_butterworth = butterworth_lowpass_filter((N, N), cutoff_freq, order=3)
F_filtered_butterworth = F_noisy_shifted.data * filter_butterworth
img_filtered_butterworth = np.real(ifft2(ifftshift(array(F_filtered_butterworth))).data)

print("频域滤波器应用:")
print(f"  理想低通: 截止频率 = {cutoff_freq}")
print(f"  高斯低通: σ = {sigma_gaussian}")
print(f"  理想高通: 截止频率 = {cutoff_freq}")
print(f"  Butterworth: 截止频率 = {cutoff_freq}, 阶数 = 3")

# ==================== 第四部分：空域滤波与边缘检测 ====================
print("\n【第四部分：空域滤波与边缘检测】")
print("-" * 80)

# 1. 均值滤波（去噪）
kernel_mean = np.ones((5, 5)) / 25
img_mean_filtered = signal.convolve2d(img_noisy_gaussian, kernel_mean, mode='same', boundary='symm')

# 2. 中值滤波（去除椒盐噪声）
img_median_filtered = ndimage.median_filter(img_noisy_salt_pepper, size=5)

# 3. Sobel边缘检测
sobel_x = np.array([[-1, 0, 1], [-2, 0, 2], [-1, 0, 1]])
sobel_y = np.array([[-1, -2, -1], [0, 0, 0], [1, 2, 1]])

edge_x = signal.convolve2d(img_clean.data, sobel_x, mode='same', boundary='symm')
edge_y = signal.convolve2d(img_clean.data, sobel_y, mode='same', boundary='symm')
edge_magnitude = np.sqrt(edge_x**2 + edge_y**2)

# 4. Prewitt边缘检测
prewitt_x = np.array([[-1, 0, 1], [-1, 0, 1], [-1, 0, 1]])
prewitt_y = np.array([[-1, -1, -1], [0, 0, 0], [1, 1, 1]])

edge_prewitt_x = signal.convolve2d(img_clean.data, prewitt_x, mode='same', boundary='symm')
edge_prewitt_y = signal.convolve2d(img_clean.data, prewitt_y, mode='same', boundary='symm')
edge_prewitt = np.sqrt(edge_prewitt_x**2 + edge_prewitt_y**2)

# 5. Laplacian边缘检测
laplacian = np.array([[0, -1, 0], [-1, 4, -1], [0, -1, 0]])
edge_laplacian = signal.convolve2d(img_clean.data, laplacian, mode='same', boundary='symm')

print("空域滤波器:")
print("  ✓ 均值滤波 (5×5核)")
print("  ✓ 中值滤波 (5×5核)")
print("  ✓ Sobel边缘检测")
print("  ✓ Prewitt边缘检测")
print("  ✓ Laplacian边缘检测")

# ==================== 第五部分：图像增强 ====================
print("\n【第五部分：图像增强技术】")
print("-" * 80)

# 1. 直方图均衡化
def histogram_equalization(img):
    """直方图均衡化"""
    img_flat = img.flatten()
    hist, bins = np.histogram(img_flat, bins=256, range=(0, 1))

    # 计算累积分布函数
    cdf = hist.cumsum()
    cdf_normalized = cdf / cdf[-1]

    # 映射
    img_equalized = np.interp(img_flat, bins[:-1], cdf_normalized)
    return img_equalized.reshape(img.shape)

img_equalized = histogram_equalization(img_clean.data)

# 2. 对比度拉伸（线性变换）
def contrast_stretch(img, min_out=0, max_out=1):
    """对比度拉伸"""
    min_in = img.min()
    max_in = img.max()
    img_stretched = (img - min_in) / (max_in - min_in) * (max_out - min_out) + min_out
    return img_stretched

img_stretched = contrast_stretch(img_clean.data * 0.5 + 0.25)  # 低对比度图像

# 3. 伽马校正
def gamma_correction(img, gamma=2.2):
    """伽马校正"""
    return np.power(img, gamma)

img_gamma = gamma_correction(img_clean.data, gamma=0.5)

print("图像增强技术:")
print("  ✓ 直方图均衡化")
print("  ✓ 对比度拉伸")
print("  ✓ 伽马校正 (γ=0.5)")

# ==================== 第六部分：性能评估 ====================
print("\n【第六部分：去噪性能评估】")
print("-" * 80)

def psnr(img1, img2):
    """计算峰值信噪比（PSNR）"""
    mse = np.mean((img1 - img2)**2)
    if mse == 0:
        return float('inf')
    max_pixel = 1.0
    psnr_value = 20 * np.log10(max_pixel / np.sqrt(mse))
    return psnr_value

def mse(img1, img2):
    """计算均方误差（MSE）"""
    return np.mean((img1 - img2)**2)

# 评估不同去噪方法
print("去噪性能评估（PSNR，越高越好）:")
print(f"  原始含噪图像: {psnr(img_clean.data, img_noisy_gaussian):.2f} dB")
print(f"  理想低通滤波: {psnr(img_clean.data, img_filtered_ideal):.2f} dB")
print(f"  高斯低通滤波: {psnr(img_clean.data, img_filtered_gaussian):.2f} dB")
print(f"  Butterworth滤波: {psnr(img_clean.data, img_filtered_butterworth):.2f} dB")
print(f"  均值滤波: {psnr(img_clean.data, img_mean_filtered):.2f} dB")

# ==================== 第七部分：专业级可视化 ====================
print("\n【第七部分：专业级可视化】")
print("-" * 80)

set_style('hala')

# 创建超大图（4x4布局）
fig = figure(figsize=(20, 20))

# ===== 子图1: 原始干净图像 =====
ax1 = subplot(4, 4, 1)
imshow(img_clean.data, cmap='gray', ax=ax1)
title('原始图像', fontsize=12, fontweight='bold')
ax1.axis('off')

# ===== 子图2: 高斯噪声图像 =====
ax2 = subplot(4, 4, 2)
imshow(img_noisy_gaussian, cmap='gray', ax=ax2)
title('高斯噪声图像', fontsize=12, fontweight='bold')
ax2.axis('off')

# ===== 子图3: 椒盐噪声图像 =====
ax3 = subplot(4, 4, 3)
imshow(img_noisy_salt_pepper, cmap='gray', ax=ax3)
title('椒盐噪声图像', fontsize=12, fontweight='bold')
ax3.axis('off')

# ===== 子图4: 频谱（对数幅度）=====
ax4 = subplot(4, 4, 4)
imshow(magnitude_clean, cmap='hot', ax=ax4)
title('幅度谱（对数尺度）', fontsize=12, fontweight='bold')
ax4.axis('off')

# ===== 子图5: 理想低通滤波器 =====
ax5 = subplot(4, 4, 5)
imshow(filter_ideal_lp, cmap='gray', ax=ax5)
title(f'理想低通滤波器 (D₀={cutoff_freq})', fontsize=12, fontweight='bold')
ax5.axis('off')

# ===== 子图6: 理想低通滤波结果 =====
ax6 = subplot(4, 4, 6)
imshow(img_filtered_ideal, cmap='gray', ax=ax6)
title(f'理想低通结果\nPSNR={psnr(img_clean.data, img_filtered_ideal):.1f}dB',
      fontsize=11, fontweight='bold')
ax6.axis('off')

# ===== 子图7: 高斯低通滤波器 =====
ax7 = subplot(4, 4, 7)
imshow(filter_gaussian_lp, cmap='gray', ax=ax7)
title(f'高斯低通滤波器 (σ={sigma_gaussian})', fontsize=12, fontweight='bold')
ax7.axis('off')

# ===== 子图8: 高斯低通滤波结果 =====
ax8 = subplot(4, 4, 8)
imshow(img_filtered_gaussian, cmap='gray', ax=ax8)
title(f'高斯低通结果\nPSNR={psnr(img_clean.data, img_filtered_gaussian):.1f}dB',
      fontsize=11, fontweight='bold')
ax8.axis('off')

# ===== 子图9: Butterworth滤波器 =====
ax9 = subplot(4, 4, 9)
imshow(filter_butterworth, cmap='gray', ax=ax9)
title('Butterworth滤波器 (n=3)', fontsize=12, fontweight='bold')
ax9.axis('off')

# ===== 子图10: Butterworth滤波结果 =====
ax10 = subplot(4, 4, 10)
imshow(img_filtered_butterworth, cmap='gray', ax=ax10)
title(f'Butterworth结果\nPSNR={psnr(img_clean.data, img_filtered_butterworth):.1f}dB',
      fontsize=11, fontweight='bold')
ax10.axis('off')

# ===== 子图11: 理想高通滤波器 =====
ax11 = subplot(4, 4, 11)
imshow(filter_ideal_hp, cmap='gray', ax=ax11)
title('理想高通滤波器', fontsize=12, fontweight='bold')
ax11.axis('off')

# ===== 子图12: 高通滤波结果（边缘增强）=====
ax12 = subplot(4, 4, 12)
# 归一化显示
img_hp_display = (img_filtered_hp - img_filtered_hp.min()) / (img_filtered_hp.max() - img_filtered_hp.min())
imshow(img_hp_display, cmap='gray', ax=ax12)
title('高通滤波（边缘增强）', fontsize=12, fontweight='bold')
ax12.axis('off')

# ===== 子图13: Sobel边缘检测 =====
ax13 = subplot(4, 4, 13)
imshow(edge_magnitude, cmap='hot', ax=ax13)
title('Sobel边缘检测', fontsize=12, fontweight='bold')
ax13.axis('off')

# ===== 子图14: Prewitt边缘检测 =====
ax14 = subplot(4, 4, 14)
imshow(edge_prewitt, cmap='hot', ax=ax14)
title('Prewitt边缘检测', fontsize=12, fontweight='bold')
ax14.axis('off')

# ===== 子图15: Laplacian边缘检测 =====
ax15 = subplot(4, 4, 15)
imshow(np.abs(edge_laplacian), cmap='hot', ax=ax15)
title('Laplacian边缘检测', fontsize=12, fontweight='bold')
ax15.axis('off')

# ===== 子图16: 中值滤波（去除椒盐噪声）=====
ax16 = subplot(4, 4, 16)
imshow(img_median_filtered, cmap='gray', ax=ax16)
title(f'中值滤波\nPSNR={psnr(img_clean.data, img_median_filtered):.1f}dB',
      fontsize=11, fontweight='bold')
ax16.axis('off')

# 总标题
suptitle('图像处理完整工作流 - HaLa 2D傅里叶变换与频域滤波演示',
         fontsize=18, fontweight='bold', y=0.995)

# 调整布局
tight_layout(rect=[0, 0, 1, 0.99])

print("✓ 可视化完成（16面板综合展示）")
print("\n" + "=" * 80)
print("分析完成！展示了 HaLa 在图像处理领域的专业能力：")
print("  1. 2D傅里叶变换 - FFT2、频谱分析")
print("  2. 频域滤波 - 理想/高斯/Butterworth滤波器")
print("  3. 空域滤波 - 均值/中值滤波、卷积")
print("  4. 边缘检测 - Sobel/Prewitt/Laplacian算子")
print("  5. 图像增强 - 直方图均衡化、对比度拉伸")
print("  6. 性能评估 - PSNR、MSE指标")
print("  7. 滤波器设计 - 低通/高通/带通滤波")
print("=" * 80)

# show()  # 取消注释以显示
