"""
FFT基准测试（1D/2D/3D）
"""
import numpy as np
from typing import List, Dict, Any
import scipy.fft as fft


class FFTBenchmark:
    """FFT基准测试"""

    def __init__(self):
        self.sizes_1d = [1024, 4096, 16384, 65536]
        self.sizes_2d = [64, 128, 256, 512]
        self.sizes_3d = [32, 64, 128]

    def get_benchmarks(self) -> List[Dict[str, Any]]:
        """获取所有FFT基准测试"""
        benchmarks = []

        # 1D FFT
        benchmarks.extend(self._fft_1d_benchmarks())

        # 2D FFT
        benchmarks.extend(self._fft_2d_benchmarks())

        # 3D FFT
        benchmarks.extend(self._fft_3d_benchmarks())

        return benchmarks

    def _fft_1d_benchmarks(self) -> List[Dict[str, Any]]:
        """1D FFT基准测试"""
        benchmarks = []

        for size in self.sizes_1d:
            # 复数FFT
            benchmarks.append({
                'name': f'FFT_1D_Complex_n{size}',
                'func': self._fft_1d_complex,
                'args': [size],
                'category': 'FFT_1D',
                'metadata': {'size': size, 'type': 'complex'},
            })

            # 实数FFT
            benchmarks.append({
                'name': f'FFT_1D_Real_n{size}',
                'func': self._fft_1d_real,
                'args': [size],
                'category': 'FFT_1D',
                'metadata': {'size': size, 'type': 'real'},
            })

            # 逆FFT
            benchmarks.append({
                'name': f'IFFT_1D_n{size}',
                'func': self._ifft_1d,
                'args': [size],
                'category': 'FFT_1D',
                'metadata': {'size': size, 'type': 'inverse'},
            })

        return benchmarks

    def _fft_2d_benchmarks(self) -> List[Dict[str, Any]]:
        """2D FFT基准测试"""
        benchmarks = []

        for size in self.sizes_2d:
            # 复数2D FFT
            benchmarks.append({
                'name': f'FFT_2D_Complex_{size}x{size}',
                'func': self._fft_2d_complex,
                'args': [size],
                'category': 'FFT_2D',
                'metadata': {'size': size, 'type': 'complex'},
            })

            # 实数2D FFT
            benchmarks.append({
                'name': f'FFT_2D_Real_{size}x{size}',
                'func': self._fft_2d_real,
                'args': [size],
                'category': 'FFT_2D',
                'metadata': {'size': size, 'type': 'real'},
            })

        return benchmarks

    def _fft_3d_benchmarks(self) -> List[Dict[str, Any]]:
        """3D FFT基准测试"""
        benchmarks = []

        for size in self.sizes_3d:
            # 复数3D FFT
            benchmarks.append({
                'name': f'FFT_3D_Complex_{size}x{size}x{size}',
                'func': self._fft_3d_complex,
                'args': [size],
                'category': 'FFT_3D',
                'metadata': {'size': size, 'type': 'complex'},
            })

            # 实数3D FFT
            benchmarks.append({
                'name': f'FFT_3D_Real_{size}x{size}x{size}',
                'func': self._fft_3d_real,
                'args': [size],
                'category': 'FFT_3D',
                'metadata': {'size': size, 'type': 'real'},
            })

        return benchmarks

    # 1D FFT实现
    def _fft_1d_complex(self, n: int):
        """1D复数FFT"""
        x = np.random.randn(n) + 1j * np.random.randn(n)
        return fft.fft(x)

    def _fft_1d_real(self, n: int):
        """1D实数FFT"""
        x = np.random.randn(n)
        return fft.rfft(x)

    def _ifft_1d(self, n: int):
        """1D逆FFT"""
        x = np.random.randn(n) + 1j * np.random.randn(n)
        return fft.ifft(x)

    # 2D FFT实现
    def _fft_2d_complex(self, n: int):
        """2D复数FFT"""
        x = np.random.randn(n, n) + 1j * np.random.randn(n, n)
        return fft.fft2(x)

    def _fft_2d_real(self, n: int):
        """2D实数FFT"""
        x = np.random.randn(n, n)
        return fft.rfft2(x)

    # 3D FFT实现
    def _fft_3d_complex(self, n: int):
        """3D复数FFT"""
        x = np.random.randn(n, n, n) + 1j * np.random.randn(n, n, n)
        return fft.fftn(x)

    def _fft_3d_real(self, n: int):
        """3D实数FFT"""
        x = np.random.randn(n, n, n)
        return fft.rfftn(x)
