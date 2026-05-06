"""
HaLa 核心算法模块

此模块包含所有底层数值算法的完整实现，不依赖外部库（除了基础的NumPy数组操作）。

算法实现参考了以下开源项目的思路，但所有代码完全重写：
- LAPACK/BLAS - 线性代数算法
- FFTPACK - FFT算法
- ODEPACK - ODE求解器
- MINPACK - 优化算法
- NumPy/SciPy - 算法设计思路

模块组织：
- fft_core.py - FFT核心算法（Cooley-Tukey, Bluestein）
- linalg_core.py - 线性代数核心算法（LU, QR, SVD, 特征值）
- ode_core.py - ODE求解器核心算法（RK45, BDF, Adams）
- optim_core.py - 优化算法核心实现（BFGS, Nelder-Mead, 共轭梯度）
- integrate_core.py - 数值积分核心算法（自适应Simpson, Gauss-Kronrod）
- special_core.py - 特殊函数核心实现（Gamma, Bessel, 误差函数）
"""

from hala.numeric.algorithms.fft_core import (
    fft_1d, ifft_1d,
    rfft_1d, irfft_1d,
    fft_2d, ifft_2d,
    fftfreq, rfftfreq,
    fftshift, ifftshift,
)

__all__ = [
    # FFT 算法
    "fft_1d",
    "ifft_1d",
    "rfft_1d",
    "irfft_1d",
    "fft_2d",
    "ifft_2d",
    "fftfreq",
    "rfftfreq",
    "fftshift",
    "ifftshift",
]
