"""
HaLa 专业示例 10：信号处理 - FFT分析与数字滤波完整工作流

展示 HaLa 在信号处理领域的专业能力：
- 信号生成与噪声模拟
- 频谱分析（FFT、功率谱、频谱图）
- 数字滤波（低通、高通、带通、带阻）
- 时频分析（短时傅里叶变换、Hilbert变换）
- 专业级多面板可视化

应用场景：生物医学信号分析（心电图ECG去噪）
"""

import numpy as np

# HaLa 数值计算
from hala.numeric import (
    array, linspace, zeros, ones,
    fft, ifft, fftfreq, fftshift,
    power_spectrum, spectrogram, hilbert,
    sin, cos, exp, pi,
)

# HaLa 可视化
from hala.visualization import (
    figure, subplot, subplots,
    plot, scatter, fill_between,
    xlabel, ylabel, title, legend, grid,
    xlim, ylim, tight_layout, show,
    set_style, suptitle,
    axhline, axvline,
)

print("=" * 80)
print("HaLa 专业示例：信号处理 - FFT分析与数字滤波")
print("=" * 80)

# ==================== 第一部分：信号生成 ====================
print("\n【第一部分：生成模拟ECG信号】")
print("-" * 80)

# 参数设置
fs = 1000.0  # 采样频率 1000 Hz
T = 3.0      # 总时长 3 秒
t = linspace(0, T, int(fs * T))

print(f"采样频率: {fs} Hz")
print(f"总时长: {T} 秒")
print(f"采样点数: {len(t)}")

# 生成模拟ECG信号（多频率成分叠加）
# 主频率：心率约 72 bpm = 1.2 Hz
f_heart = 1.2  # 基本心率频率

# ECG P波、QRS波群、T波的模拟
ecg_signal = zeros(len(t))

# 添加多个谐波分量模拟ECG复杂波形
harmonics = [
    (f_heart, 1.0, 0),           # 基频
    (f_heart * 2, 0.3, np.pi/4), # 2次谐波
    (f_heart * 3, 0.15, np.pi/2), # 3次谐波
    (f_heart * 5, 0.08, 0),      # 5次谐波
]

for freq, amp, phase in harmonics:
    ecg_signal = ecg_signal + amp * sin(2 * pi * freq * t + phase)

# 添加呼吸基线漂移（0.3 Hz）
baseline_drift = 0.5 * sin(2 * pi * 0.3 * t)
ecg_signal = ecg_signal + baseline_drift

# 添加高频噪声（50 Hz工频干扰 + 白噪声）
powerline_noise = 0.3 * sin(2 * pi * 50 * t)  # 50 Hz工频
white_noise = 0.2 * np.random.randn(len(t))   # 白噪声

ecg_noisy = ecg_signal + powerline_noise + white_noise

print(f"✓ 生成模拟ECG信号（基频: {f_heart} Hz）")
print(f"✓ 添加基线漂移（0.3 Hz）")
print(f"✓ 添加工频干扰（50 Hz）")
print(f"✓ 添加白噪声（SNR: ~10 dB）")

# ==================== 第二部分：频谱分析 ====================
print("\n【第二部分：频谱分析 - FFT】")
print("-" * 80)

# 1. 标准FFT
freqs_fft = fftfreq(len(t), 1/fs)
ecg_fft = fft(ecg_noisy)
magnitude = np.abs(ecg_fft)

# 只看正频率部分
positive_freq_idx = freqs_fft.data > 0
freqs_positive = freqs_fft.data[positive_freq_idx]
magnitude_positive = magnitude.data[positive_freq_idx]

print(f"✓ FFT 计算完成")
print(f"  频率分辨率: {freqs_fft.data[1] - freqs_fft.data[0]:.4f} Hz")

# 2. 功率谱密度
freq_psd, psd = power_spectrum(ecg_noisy, fs=fs, window='hann')

# 找到主频率峰值
main_peaks_idx = []
for i in range(1, len(psd.data)-1):
    if psd.data[i] > psd.data[i-1] and psd.data[i] > psd.data[i+1]:
        if psd.data[i] > 0.1 * psd.data.max():  # 至少是最大值的10%
            main_peaks_idx.append(i)

print(f"\n检测到主频率成分:")
for idx in main_peaks_idx[:5]:  # 显示前5个峰值
    freq_val = freq_psd.data[idx]
    if freq_val < 100:  # 只显示100 Hz以下的
        print(f"  {freq_val:.2f} Hz (功率: {psd.data[idx]:.2e})")

# 3. 短时傅里叶变换（时频分析）
freq_stft, time_stft, Sxx = spectrogram(
    ecg_noisy,
    fs=fs,
    window='hann',
    nperseg=256,
    noverlap=200
)

print(f"\n✓ 频谱图计算完成")
print(f"  时间分辨率: {time_stft.data[1] - time_stft.data[0]:.4f} 秒")
print(f"  频率分辨率: {freq_stft.data[1] - freq_stft.data[0]:.4f} Hz")

# ==================== 第三部分：数字滤波 ====================
print("\n【第三部分：数字滤波设计】")
print("-" * 80)

def butter_lowpass_filter(data, cutoff, fs, order=5):
    """Butterworth低通滤波器"""
    from scipy.signal import butter, filtfilt
    nyq = 0.5 * fs
    normal_cutoff = cutoff / nyq
    b, a = butter(order, normal_cutoff, btype='low', analog=False)
    y = filtfilt(b, a, data.data if hasattr(data, 'data') else data)
    return array(y)

def butter_highpass_filter(data, cutoff, fs, order=5):
    """Butterworth高通滤波器"""
    from scipy.signal import butter, filtfilt
    nyq = 0.5 * fs
    normal_cutoff = cutoff / nyq
    b, a = butter(order, normal_cutoff, btype='high', analog=False)
    y = filtfilt(b, a, data.data if hasattr(data, 'data') else data)
    return array(y)

def butter_bandstop_filter(data, lowcut, highcut, fs, order=5):
    """Butterworth带阻滤波器（陷波）"""
    from scipy.signal import butter, filtfilt
    nyq = 0.5 * fs
    low = lowcut / nyq
    high = highcut / nyq
    b, a = butter(order, [low, high], btype='bandstop', analog=False)
    y = filtfilt(b, a, data.data if hasattr(data, 'data') else data)
    return array(y)

# 三步滤波策略
print("执行多级滤波:")

# 第1步：去除基线漂移（高通滤波 > 0.5 Hz）
ecg_step1 = butter_highpass_filter(ecg_noisy, cutoff=0.5, fs=fs, order=3)
print("  ✓ 步骤1: 高通滤波 (0.5 Hz) - 去除基线漂移")

# 第2步：去除工频干扰（带阻滤波 49-51 Hz）
ecg_step2 = butter_bandstop_filter(ecg_step1, lowcut=49, highcut=51, fs=fs, order=4)
print("  ✓ 步骤2: 陷波滤波 (49-51 Hz) - 去除工频干扰")

# 第3步：去除高频噪声（低通滤波 < 100 Hz）
ecg_filtered = butter_lowpass_filter(ecg_step2, cutoff=100, fs=fs, order=5)
print("  ✓ 步骤3: 低通滤波 (100 Hz) - 去除高频噪声")

# 计算滤波后的SNR改善
signal_power = np.var(ecg_signal.data)
noise_before = np.var((ecg_noisy - ecg_signal).data)
noise_after = np.var((ecg_filtered - ecg_signal).data)

snr_before = 10 * np.log10(signal_power / noise_before)
snr_after = 10 * np.log10(signal_power / noise_after)
snr_improvement = snr_after - snr_before

print(f"\n信噪比分析:")
print(f"  滤波前: {snr_before:.2f} dB")
print(f"  滤波后: {snr_after:.2f} dB")
print(f"  改善: {snr_improvement:.2f} dB")

# ==================== 第四部分：Hilbert变换分析 ====================
print("\n【第四部分：解析信号 - Hilbert变换】")
print("-" * 80)

# 计算解析信号
analytic_signal = hilbert(ecg_filtered)
envelope = np.abs(analytic_signal.data)  # 包络
instantaneous_phase = np.angle(analytic_signal.data)  # 瞬时相位
instantaneous_frequency = np.diff(np.unwrap(instantaneous_phase)) / (2.0*np.pi) * fs

print("✓ Hilbert变换完成")
print(f"  包络最大值: {envelope.max():.3f}")
print(f"  平均瞬时频率: {instantaneous_frequency.mean():.3f} Hz")

# ==================== 第五部分：专业级可视化 ====================
print("\n【第五部分：专业级可视化】")
print("-" * 80)

set_style('hala')

# 创建大图（3x3布局）
fig = figure(figsize=(18, 14))

# ===== 子图1: 原始信号（干净）=====
ax1 = subplot(3, 3, 1)
plot(t.data, ecg_signal.data, 'b', linewidth=2, alpha=0.8)
title('理想ECG信号（无噪声）', fontsize=12, fontweight='bold')
xlabel('时间 (秒)', fontsize=10)
ylabel('幅度', fontsize=10)
grid(True, alpha=0.3)
xlim([0, 3])

# ===== 子图2: 含噪信号 =====
ax2 = subplot(3, 3, 2)
plot(t.data, ecg_noisy.data, 'r', linewidth=1.5, alpha=0.7)
title('含噪ECG信号', fontsize=12, fontweight='bold')
xlabel('时间 (秒)', fontsize=10)
ylabel('幅度', fontsize=10)
grid(True, alpha=0.3)
xlim([0, 3])

# ===== 子图3: 滤波后信号 =====
ax3 = subplot(3, 3, 3)
plot(t.data, ecg_signal.data, 'b--', linewidth=1.5, alpha=0.5, label='理想信号')
plot(t.data, ecg_filtered.data, 'g', linewidth=2, alpha=0.8, label='滤波后')
title('滤波后ECG信号', fontsize=12, fontweight='bold')
xlabel('时间 (秒)', fontsize=10)
ylabel('幅度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)
xlim([0, 3])

# ===== 子图4: FFT频谱 =====
ax4 = subplot(3, 3, 4)
plot(freqs_positive, magnitude_positive, 'purple', linewidth=2)
# 标记关键频率
axvline(f_heart, color='blue', linestyle='--', linewidth=1.5, label=f'心率 {f_heart} Hz')
axvline(50, color='red', linestyle='--', linewidth=1.5, label='工频 50 Hz')
title('FFT频谱', fontsize=12, fontweight='bold')
xlabel('频率 (Hz)', fontsize=10)
ylabel('幅度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)
xlim([0, 100])

# ===== 子图5: 功率谱密度 =====
ax5 = subplot(3, 3, 5)
plot(freq_psd.data, psd.data, 'orange', linewidth=2.5)
# 标记峰值
for idx in main_peaks_idx[:3]:
    if freq_psd.data[idx] < 100:
        scatter([freq_psd.data[idx]], [psd.data[idx]],
               s=100, color='red', marker='*', zorder=5)
title('功率谱密度', fontsize=12, fontweight='bold')
xlabel('频率 (Hz)', fontsize=10)
ylabel('功率谱密度', fontsize=10)
grid(True, alpha=0.3)
xlim([0, 100])

# ===== 子图6: 时频谱图 =====
ax6 = subplot(3, 3, 6)
import matplotlib.pyplot as plt
pcm = ax6.pcolormesh(time_stft.data, freq_stft.data, 10 * np.log10(Sxx.data + 1e-10),
                     shading='gouraud', cmap='viridis')
plt.colorbar(pcm, ax=ax6, label='功率 (dB)')
title('频谱图（时频分析）', fontsize=12, fontweight='bold')
xlabel('时间 (秒)', fontsize=10)
ylabel('频率 (Hz)', fontsize=10)
ylim([0, 100])

# ===== 子图7: 滤波对比（局部放大）=====
ax7 = subplot(3, 3, 7)
t_zoom_start = 0.5
t_zoom_end = 1.5
zoom_mask = (t.data >= t_zoom_start) & (t.data <= t_zoom_end)
plot(t.data[zoom_mask], ecg_noisy.data[zoom_mask], 'r',
     linewidth=1.5, alpha=0.6, label='含噪声')
plot(t.data[zoom_mask], ecg_filtered.data[zoom_mask], 'g',
     linewidth=2.5, alpha=0.9, label='滤波后')
plot(t.data[zoom_mask], ecg_signal.data[zoom_mask], 'b--',
     linewidth=1.5, alpha=0.7, label='理想信号')
title('局部放大（0.5-1.5秒）', fontsize=12, fontweight='bold')
xlabel('时间 (秒)', fontsize=10)
ylabel('幅度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)

# ===== 子图8: 包络检测 =====
ax8 = subplot(3, 3, 8)
plot(t.data, ecg_filtered.data, 'b', linewidth=1.5, alpha=0.7, label='滤波信号')
plot(t.data, envelope, 'r', linewidth=2.5, alpha=0.8, label='包络')
plot(t.data, -envelope, 'r', linewidth=2.5, alpha=0.8)
fill_between(t.data, -envelope, envelope, alpha=0.2, color='red')
title('Hilbert包络检测', fontsize=12, fontweight='bold')
xlabel('时间 (秒)', fontsize=10)
ylabel('幅度', fontsize=10)
legend(fontsize=9)
grid(True, alpha=0.3)
xlim([0, 3])

# ===== 子图9: 系统信息 =====
ax9 = subplot(3, 3, 9)
ax9.axis('off')

info_text = f"""
╔═══════════════════════════════════════════╗
║    ECG信号处理与分析结果                  ║
╚═══════════════════════════════════════════╝

【信号参数】
  采样频率: {fs:.0f} Hz
  信号时长: {T:.1f} 秒
  采样点数: {len(t)}
  心率频率: {f_heart:.1f} Hz (~{f_heart*60:.0f} bpm)

【噪声成分】
  基线漂移: 0.3 Hz
  工频干扰: 50 Hz
  白噪声: 高斯分布

【滤波器设计】
  1. 高通: 0.5 Hz (3阶Butterworth)
  2. 陷波: 49-51 Hz (4阶Butterworth)
  3. 低通: 100 Hz (5阶Butterworth)

【性能指标】
  滤波前 SNR: {snr_before:.2f} dB
  滤波后 SNR: {snr_after:.2f} dB
  SNR 改善: {snr_improvement:.2f} dB

【频谱分析】
  频率分辨率: {freqs_fft.data[1]:.4f} Hz
  检测到 {len(main_peaks_idx)} 个主频率峰值

【HaLa 功能展示】
  ✓ FFT 快速傅里叶变换
  ✓ 功率谱密度分析
  ✓ 短时傅里叶变换（STFT）
  ✓ Butterworth 数字滤波
  ✓ Hilbert 解析信号
  ✓ 多级滤波策略
  ✓ 时频域综合分析
"""

ax9.text(0.05, 0.95, info_text,
         transform=ax9.transAxes,
         fontsize=8.5,
         verticalalignment='top',
         fontfamily='monospace',
         bbox=dict(boxstyle='round',
                  facecolor='lightblue',
                  alpha=0.2,
                  edgecolor='darkblue',
                  linewidth=2))

# 总标题
suptitle('ECG信号处理完整工作流 - HaLa 信号处理演示',
         fontsize=16, fontweight='bold', y=0.995)

# 调整布局
tight_layout(rect=[0, 0, 1, 0.99])

print("✓ 可视化完成（9面板综合展示）")
print("\n" + "=" * 80)
print("分析完成！展示了 HaLa 在信号处理领域的专业能力：")
print("  1. 信号生成 - 多谐波叠加、噪声模拟")
print("  2. 频谱分析 - FFT、功率谱、频谱图")
print("  3. 数字滤波 - 高通、低通、陷波滤波器")
print("  4. 时频分析 - 短时傅里叶变换")
print("  5. 解析信号 - Hilbert变换、包络检测")
print("  6. 性能评估 - SNR计算、滤波效果验证")
print("=" * 80)

# show()  # 取消注释以显示
