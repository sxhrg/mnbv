"""
HaLa 信号处理模块测试
"""

import pytest
import numpy as np


class TestFilters:
    """滤波器设计与应用测试"""

    def test_butter_lowpass(self):
        """Butterworth 低通滤波器"""
        from hala.signal import butter, lfilter

        b, a = butter(4, 0.2)
        assert len(b) == 5
        assert len(a) == 5

    def test_filtfilt(self):
        """零相位滤波"""
        from hala.signal import butter, filtfilt

        # 生成含噪信号
        t = np.linspace(0, 1, 1000)
        signal = np.sin(2 * np.pi * 5 * t) + 0.5 * np.random.randn(1000)

        b, a = butter(4, 0.05)
        filtered = filtfilt(b, a, signal)

        # 滤波后信号能量应小于原始信号
        assert np.std(filtered) < np.std(signal)

    def test_firwin(self):
        """FIR 滤波器设计"""
        from hala.signal import firwin

        h = firwin(51, 0.3)
        assert len(h) == 51
        # FIR 滤波器系数应对称
        assert np.allclose(h, h[::-1], atol=1e-10)

    def test_freqz(self):
        """频率响应"""
        from hala.signal import butter, freqz

        b, a = butter(4, 0.2)
        w, h = freqz(b, a)

        assert len(w) > 0
        assert len(h) == len(w)


class TestSpectral:
    """频谱分析测试"""

    def test_periodogram(self):
        """周期图"""
        from hala.signal import periodogram

        fs = 1000
        t = np.arange(0, 1, 1/fs)
        x = np.sin(2 * np.pi * 100 * t)

        f, Pxx = periodogram(x, fs)

        # 频率轴应包含 0 到 fs/2
        assert f[0] == 0
        assert f[-1] <= fs / 2

        # 100Hz 处应有峰值
        peak_idx = np.argmax(Pxx)
        assert abs(f[peak_idx] - 100) < 5

    def test_welch(self):
        """Welch 功率谱估计"""
        from hala.signal import welch

        fs = 1000
        t = np.arange(0, 1, 1/fs)
        x = np.sin(2 * np.pi * 50 * t) + 0.5 * np.random.randn(len(t))

        f, Pxx = welch(x, fs)

        assert len(f) == len(Pxx)
        assert f[0] == 0


class TestWaveforms:
    """波形生成测试"""

    def test_chirp(self):
        """线性调频信号"""
        from hala.signal import chirp

        t = np.linspace(0, 1, 1000)
        signal = chirp(t, f0=1, t1=1, f1=100)

        assert len(signal) == 1000
        assert np.max(np.abs(signal)) <= 1.0 + 1e-10

    def test_square_wave(self):
        """方波"""
        from hala.signal import square

        t = np.linspace(0, 1, 1000, endpoint=False)
        signal = square(2 * np.pi * 5 * t)

        # 方波值应为 +1 或 -1
        unique_vals = np.unique(signal)
        assert all(v in [-1.0, 1.0] for v in unique_vals)


class TestCorrelation:
    """相关分析测试"""

    def test_correlate(self):
        """互相关"""
        from hala.signal import correlate

        x = np.array([1, 2, 3, 4, 5])
        y = np.array([1, 2, 3, 4, 5])

        result = correlate(x, y)
        # 自相关在零延迟处最大
        assert np.argmax(result) == len(result) // 2


class TestPeaks:
    """峰值检测测试"""

    def test_find_peaks(self):
        """峰值检测"""
        from hala.signal import find_peaks

        x = np.array([0, 1, 0, 2, 0, 3, 0, 2, 0])
        peaks = find_peaks(x)

        # 应检测到索引 1, 3, 5, 7 处的峰值
        if isinstance(peaks, tuple):
            peaks = peaks[0]
        assert 3 in peaks
        assert 5 in peaks

def test_signal_foundation_packet_tracks_public_freeze_contract():
    from hala.signal import signal_foundation_packet, signal_workspace_entry

    packet = signal_foundation_packet()
    workspace = signal_workspace_entry()

    assert packet.packet == "P1-SIGNAL-FOUNDATION-001"
    assert packet.stage.value == "foundation_freeze"
    assert packet.version_tag == "hala.signal.representation.v1"
    assert len(packet.formal_objects) == 4
    assert len(packet.acceptance_cases) == 4
    assert "signal_acceptance_report" in packet.public_capabilities
    assert "signal_foundation_freeze" in packet.public_capabilities
    assert "signal_foundation_packet" not in packet.public_capabilities
    assert workspace.entry_id == "workspace_entry.discrete_signal_representation"
    assert len(workspace.public_sample_reports) == 3
    assert workspace.acceptance_report.passed is True


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
