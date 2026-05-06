"""
HaLa 示例：FFT 与信号处理

演示傅里叶变换、频谱分析等功能。
"""

import numpy as np
from hala.numeric import *
from hala.visualization import *

print("=" * 50)
print("HaLa FFT 与信号处理示例")
print("=" * 50)

# ============ 1. 基础 FFT ============
print("\n1. 基础 FFT")
print("-" * 30)

# 创建简单信号
N = 128
t = linspace(0, 1, N)
dt = t[1] - t[0]

# 单频信号
f0 = 10  # 10 Hz
signal = np.sin(2 * np.pi * f0 * t.data)

# FFT
spectrum = fft(signal)
freq = fftfreq(N, dt)

print(f"信号: sin(2π*{f0}*t)")
print(f"采样点数: {N}")
print(f"采样间隔: {dt:.4f} s")
print(f"频率分辨率: {1/(N*dt):.4f} Hz")

# 绑图
figure(figsize=(12, 4))

subplot(1, 2, 1)
plot(t, signal, 'b-')
title('时域信号')
xlabel('时间 (s)')
ylabel('幅度')
grid(True)

subplot(1, 2, 2)
plot(freq.data[:N//2], np.abs(spectrum.data[:N//2]) * 2/N, 'b-')
title('频谱 (单边)')
xlabel('频率 (Hz)')
ylabel('幅度')
xlim(0, 50)
grid(True)

tight_layout()
savefig('06_fft_basic.png', dpi=150)
print("已保存: 06_fft_basic.png")
close()

# ============ 2. 多频信号分析 ============
print("\n2. 多频信号分析")
print("-" * 30)

# 创建多频信号
N = 1024
fs = 1000  # 采样率 1000 Hz
t = linspace(0, N/fs, N)

# 信号: 50Hz + 120Hz + 噪声
signal = (1.0 * np.sin(2*np.pi*50*t.data) +
          0.5 * np.sin(2*np.pi*120*t.data) +
          0.2 * np.random.randn(N))

print(f"信号成分: 50Hz (幅度1.0) + 120Hz (幅度0.5) + 噪声")

# 计算功率谱
freq, psd = power_spectrum(signal, fs=fs)

figure(figsize=(12, 8))

subplot(2, 2, 1)
plot(t[:200], signal[:200], 'b-', linewidth=0.5)
title('时域信号 (前200点)')
xlabel('时间 (s)')
ylabel('幅度')
grid(True)

subplot(2, 2, 2)
plot(freq, psd, 'b-')
title('功率谱')
xlabel('频率 (Hz)')
ylabel('功率')
xlim(0, 200)
grid(True)

# 使用窗函数
freq_hann, psd_hann = power_spectrum(signal, fs=fs, window='hann')

subplot(2, 2, 3)
plot(freq, psd, 'b-', alpha=0.5, label='无窗')
plot(freq_hann, psd_hann, 'r-', label='Hann窗')
title('窗函数效果对比')
xlabel('频率 (Hz)')
ylabel('功率')
xlim(0, 200)
legend()
grid(True)

# 频谱图
freq_spec, time_spec, Sxx = spectrogram(signal, fs=fs, nperseg=128)

subplot(2, 2, 4)
imshow(10*np.log10(Sxx.data + 1e-10), aspect='auto',
       extent=[time_spec[0], time_spec[-1], freq_spec[0], freq_spec[-1]],
       origin='lower', cmap='viridis')
colorbar(label='功率 (dB)')
title('频谱图')
xlabel('时间 (s)')
ylabel('频率 (Hz)')
ylim(0, 200)

tight_layout()
savefig('06_fft_multifreq.png', dpi=150)
print("已保存: 06_fft_multifreq.png")
close()

# ============ 3. 2D FFT ============
print("\n3. 2D FFT (图像频谱)")
print("-" * 30)

# 创建测试图像
N = 128
x = np.linspace(-1, 1, N)
y = np.linspace(-1, 1, N)
X, Y = np.meshgrid(x, y)

# 图像: 条纹图案
image = np.sin(2*np.pi*5*X) + np.sin(2*np.pi*10*Y)

# 2D FFT
spectrum_2d = fft2(image)
spectrum_shifted = fftshift(spectrum_2d)

figure(figsize=(12, 4))

subplot(1, 3, 1)
imshow(image, cmap='gray')
title('原始图像')
colorbar()

subplot(1, 3, 2)
imshow(np.abs(spectrum_2d.data), cmap='hot')
title('2D FFT 幅度')
colorbar()

subplot(1, 3, 3)
imshow(np.log10(np.abs(spectrum_shifted.data) + 1), cmap='hot')
title('中心化频谱 (log)')
colorbar()

tight_layout()
savefig('06_fft_2d.png', dpi=150)
print("已保存: 06_fft_2d.png")
close()

# ============ 4. Hilbert 变换 ============
print("\n4. Hilbert 变换 (包络提取)")
print("-" * 30)

# 调幅信号
t = linspace(0, 1, 1000)
carrier = np.sin(2*np.pi*50*t.data)  # 载波 50Hz
modulation = 0.5 + 0.5*np.sin(2*np.pi*5*t.data)  # 调制 5Hz
am_signal = modulation * carrier

# Hilbert 变换
analytic = hilbert(am_signal)
envelope = np.abs(analytic.data)

figure(figsize=(10, 4))
plot(t, am_signal, 'b-', alpha=0.5, label='AM信号')
plot(t, envelope, 'r-', linewidth=2, label='包络')
plot(t, modulation, 'g--', linewidth=2, label='原始调制')
title('Hilbert 变换提取包络')
xlabel('时间 (s)')
ylabel('幅度')
legend()
grid(True)

savefig('06_hilbert.png', dpi=150)
print("已保存: 06_hilbert.png")
close()

# ============ 5. 滤波示例 ============
print("\n5. 简单滤波 (FFT 方法)")
print("-" * 30)

# 创建含噪信号
N = 1024
fs = 1000
t = linspace(0, N/fs, N)
clean_signal = np.sin(2*np.pi*10*t.data)  # 10Hz 信号
noise = 0.5 * np.random.randn(N)
noisy_signal = clean_signal + noise

# FFT 滤波
spectrum = fft(noisy_signal)
freq = fftfreq(N, 1/fs)

# 低通滤波: 保留 < 20Hz
cutoff = 20
filter_mask = np.abs(freq.data) < cutoff
filtered_spectrum = spectrum.data * filter_mask
filtered_signal = ifft(filtered_spectrum)

figure(figsize=(12, 8))

subplot(2, 2, 1)
plot(t[:200], noisy_signal[:200], 'b-', linewidth=0.5)
title('含噪信号')
xlabel('时间 (s)')
ylabel('幅度')
grid(True)

subplot(2, 2, 2)
plot(freq.data[:N//2], np.abs(spectrum.data[:N//2]), 'b-')
axvline(x=cutoff, color='r', linestyle='--', label=f'截止频率 {cutoff}Hz')
title('原始频谱')
xlabel('频率 (Hz)')
ylabel('幅度')
xlim(0, 100)
legend()
grid(True)

subplot(2, 2, 3)
plot(t[:200], np.real(filtered_signal.data[:200]), 'b-', linewidth=1)
title('滤波后信号')
xlabel('时间 (s)')
ylabel('幅度')
grid(True)

subplot(2, 2, 4)
plot(t[:200], clean_signal[:200], 'g-', label='原始信号', linewidth=2)
plot(t[:200], np.real(filtered_signal.data[:200]), 'r--', label='滤波结果', linewidth=1)
title('对比')
xlabel('时间 (s)')
ylabel('幅度')
legend()
grid(True)

tight_layout()
savefig('06_fft_filter.png', dpi=150)
print("已保存: 06_fft_filter.png")
close()

print("\n" + "=" * 50)
print("示例完成!")
print("=" * 50)
