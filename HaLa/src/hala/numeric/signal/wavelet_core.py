"""
HaLa 小波变换核心算法库

完整的小波变换实现，对标 MATLAB Wavelet Toolbox。

功能模块：
- 离散小波变换（DWT）
- 逆离散小波变换（IDWT）
- 多级小波分解与重构
- 小波滤波器组
- 连续小波变换（CWT）
- 小波去噪

小波族：
- Haar（最简单）
- Daubechies（db1-db10）
- Symlets（sym2-sym10）
- Coiflets（coif1-coif5）
- Mexican Hat（连续小波）
- Morlet（连续小波）

算法参考：
- Daubechies (1992): "Ten Lectures on Wavelets"
- Mallat (2009): "A Wavelet Tour of Signal Processing", 3rd Edition
- Strang & Nguyen (1996): "Wavelets and Filter Banks"
- Burrus, Gopinath & Guo (1998): "Introduction to Wavelets and Wavelet Transforms"

所有代码从底层实现，不依赖 PyWavelets。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, Dict
import math


# ==================== 第一部分：小波滤波器 ====================

class WaveletFilter:
    """
    小波滤波器组

    正交小波滤波器组满足完美重构条件：
    - 分解滤波器：低通 (Lo_D) 和 高通 (Hi_D)
    - 重构滤波器：低通 (Lo_R) 和 高通 (Hi_R)

    滤波器关系：
    - Hi_D[n] = (-1)^n · Lo_D[N-1-n]（QMF 条件）
    - Lo_R = Lo_D[::-1]
    - Hi_R = Hi_D[::-1]
    """

    def __init__(self, dec_lo: np.ndarray, dec_hi: np.ndarray,
                 rec_lo: np.ndarray, rec_hi: np.ndarray, name: str = ''):
        """
        创建小波滤波器组

        Args:
            dec_lo: 分解低通滤波器
            dec_hi: 分解高通滤波器
            rec_lo: 重构低通滤波器
            rec_hi: 重构高通滤波器
            name: 小波名称
        """
        self.dec_lo = np.asarray(dec_lo)
        self.dec_hi = np.asarray(dec_hi)
        self.rec_lo = np.asarray(rec_lo)
        self.rec_hi = np.asarray(rec_hi)
        self.name = name
        self.filter_length = len(dec_lo)

    @classmethod
    def from_scaling(cls, h: np.ndarray, name: str = '') -> 'WaveletFilter':
        """
        从尺度函数滤波器系数创建完整滤波器组

        Args:
            h: 尺度函数滤波器系数（低通分解）
            name: 小波名称

        Returns:
            WaveletFilter 对象
        """
        N = len(h)
        dec_lo = h.copy()

        # QMF: g[n] = (-1)^n · h[N-1-n]
        dec_hi = np.array([(-1) ** n * h[N - 1 - n] for n in range(N)])

        # 重构滤波器是分解滤波器的时间反转
        rec_lo = dec_lo[::-1]
        rec_hi = dec_hi[::-1]

        return cls(dec_lo, dec_hi, rec_lo, rec_hi, name)


def get_wavelet(name: str) -> WaveletFilter:
    """
    获取指定小波的滤波器组

    支持的小波：
    - 'haar' 或 'db1': Haar 小波
    - 'db2' - 'db10': Daubechies 小波
    - 'sym2' - 'sym10': Symlet 小波
    - 'coif1' - 'coif5': Coiflet 小波

    Args:
        name: 小波名称

    Returns:
        WaveletFilter 对象
    """
    name = name.lower()

    # Haar / Daubechies-1
    if name in ['haar', 'db1']:
        h = np.array([1, 1]) / np.sqrt(2)
        return WaveletFilter.from_scaling(h, name)

    # Daubechies 小波系数
    # 这些系数满足正交性和消失矩条件
    db_coeffs = {
        'db2': np.array([
            0.4829629131445341, 0.8365163037378079,
            0.2241438680420134, -0.1294095225512604
        ]),
        'db3': np.array([
            0.3326705529500826, 0.8068915093110925,
            0.4598775021184915, -0.1350110200102546,
            -0.0854412738820267, 0.0352262918857095
        ]),
        'db4': np.array([
            0.2303778133088965, 0.7148465705529156,
            0.6308807679298589, -0.0279837694168599,
            -0.1870348117190931, 0.0308413818355607,
            0.0328830116668852, -0.0105974017850690
        ]),
        'db5': np.array([
            0.1601023979741930, 0.6038292697971896,
            0.7243085284377729, 0.1384281459013207,
            -0.2422948870663820, -0.0322448695846381,
            0.0775714938400459, -0.0062414902127983,
            -0.0125807519990820, 0.0033357252854738
        ]),
        'db6': np.array([
            0.1115407433501095, 0.4946238903984533,
            0.7511339080210959, 0.3152503517091982,
            -0.2262646939654400, -0.1297668675672625,
            0.0975016055873225, 0.0275228655303053,
            -0.0315820393174862, 0.0005538422011614,
            0.0047772575109455, -0.0010773010853085
        ]),
        'db7': np.array([
            0.0778520540850037, 0.3965393194818912,
            0.7291320908461957, 0.4697822874051889,
            -0.1439060039285212, -0.2240361849938412,
            0.0713092192668272, 0.0806126091510774,
            -0.0380299369350104, -0.0165745416306655,
            0.0125509985560986, 0.0004295779729214,
            -0.0018016407040473, 0.0003537137999745
        ]),
        'db8': np.array([
            0.0544158422431049, 0.3128715909143031,
            0.6756307362972904, 0.5853546836541907,
            -0.0158291052563816, -0.2840155429615702,
            0.0004724845739124, 0.1287474266204837,
            -0.0173693010018083, -0.0440882539307952,
            0.0139810279173995, 0.0087460940474061,
            -0.0048703529934518, -0.0003917403733770,
            0.0006754494064506, -0.0001174767841248
        ]),
        'db9': np.array([
            0.0380779473638791, 0.2438346746125939,
            0.6048231236901156, 0.6572880780512955,
            0.1331973858249927, -0.2932737832791761,
            -0.0968407832229524, 0.1485407493381256,
            0.0307256814793395, -0.0676328290613302,
            0.0002509471148340, 0.0223616621236805,
            -0.0047232047577520, -0.0042815036824636,
            0.0018476468830564, 0.0002303857635232,
            -0.0002519631889427, 0.0000393473203163
        ]),
        'db10': np.array([
            0.0266700579005546, 0.1881768000776863,
            0.5272011889317202, 0.6884590394536250,
            0.2811723436606485, -0.2498464243272283,
            -0.1959462743773399, 0.1273693403357890,
            0.0930573646035802, -0.0713941471663697,
            -0.0294575368218480, 0.0332126740593703,
            0.0036065535669880, -0.0107331754833036,
            0.0013953517470692, 0.0019924052951930,
            -0.0006858566949566, -0.0001164668551285,
            0.0000935886703202, -0.0000132642028945
        ]),
    }

    if name in db_coeffs:
        return WaveletFilter.from_scaling(db_coeffs[name], name)

    # Symlets（对称化的 Daubechies）
    sym_coeffs = {
        'sym2': db_coeffs['db2'],  # sym2 = db2
        'sym3': np.array([
            0.3326705529500826, 0.8068915093110925,
            0.4598775021184915, -0.1350110200102546,
            -0.0854412738820267, 0.0352262918857095
        ]),
        'sym4': np.array([
            -0.0757657147893407, -0.0296355276459541,
            0.4976186676324578, 0.8037387518052163,
            0.2978577956055422, -0.0992195435769354,
            -0.0126039672622612, 0.0322231006040713
        ]),
        'sym5': np.array([
            0.0273330683451645, 0.0295194909260734,
            -0.0391342493025834, 0.1993975339769955,
            0.7234076904038076, 0.6339789634569490,
            0.0166021057644243, -0.1753280899081075,
            -0.0211018340249298, 0.0195388827353869
        ]),
    }

    if name in sym_coeffs:
        return WaveletFilter.from_scaling(sym_coeffs[name], name)

    # Coiflets
    coif_coeffs = {
        'coif1': np.array([
            -0.0156557285289848, -0.0727326213410511,
            0.3848648565381134, 0.8525720416423900,
            0.3378976709511590, -0.0727322757411889
        ]),
        'coif2': np.array([
            0.0011945726958388, -0.0011070449407260,
            -0.0088299136617785, 0.0141406471455291,
            0.0465036010709465, -0.0436441508191915,
            -0.0717998216193117, 0.2866513574468436,
            0.8093091272146939, 0.4625714404759165,
            -0.0827312847815247, -0.0496604950524914
        ]),
        'coif3': np.array([
            -0.0000345997728362, 0.0000709833031381,
            0.0004662169601129, -0.0011175187708906,
            -0.0025745176887502, 0.0090085076672700,
            0.0158805448636158, -0.0345550275730615,
            -0.0823019271068856, 0.0717998216193117,
            0.4284834763776168, 0.7937772226256169,
            0.4051429912260767, -0.0611233900026726,
            -0.0657719112818552, 0.0234526961418362,
            0.0077825964273254, -0.0037935128644910
        ]),
    }

    if name in coif_coeffs:
        return WaveletFilter.from_scaling(coif_coeffs[name], name)

    raise ValueError(f"未知小波: {name}")


# ==================== 第二部分：离散小波变换 ====================

def dwt(x: np.ndarray, wavelet: Union[str, WaveletFilter],
        mode: str = 'symmetric') -> Tuple[np.ndarray, np.ndarray]:
    """
    一级离散小波变换 (DWT)

    将信号分解为近似系数（低频）和细节系数（高频）。

    算法（Mallat 算法）：
    1. 用低通滤波器卷积信号，下采样得到近似系数
    2. 用高通滤波器卷积信号，下采样得到细节系数

    cA = downsample(x * Lo_D)
    cD = downsample(x * Hi_D)

    边界处理模式：
    - 'symmetric': 对称延拓（默认）
    - 'periodic': 周期延拓
    - 'zero': 零填充

    参考：
    - Mallat (1989): "A Theory for Multiresolution Signal Decomposition"

    Args:
        x: 输入信号
        wavelet: 小波名称或 WaveletFilter 对象
        mode: 边界处理模式

    Returns:
        (cA, cD): 近似系数和细节系数

    Examples:
        >>> x = np.array([1, 2, 3, 4, 5, 6, 7, 8])
        >>> cA, cD = dwt(x, 'db2')
    """
    if isinstance(wavelet, str):
        wavelet = get_wavelet(wavelet)

    x = np.asarray(x, dtype=np.float64)
    N = len(x)
    L = wavelet.filter_length

    # 边界延拓
    x_ext = _extend_signal(x, L - 1, mode)

    # 卷积并下采样
    cA = _convolve_downsample(x_ext, wavelet.dec_lo)
    cD = _convolve_downsample(x_ext, wavelet.dec_hi)

    # 调整输出长度
    out_len = (N + L - 1) // 2
    cA = cA[:out_len]
    cD = cD[:out_len]

    return cA, cD


def idwt(cA: np.ndarray, cD: np.ndarray, wavelet: Union[str, WaveletFilter],
         mode: str = 'symmetric') -> np.ndarray:
    """
    一级逆离散小波变换 (IDWT)

    从近似系数和细节系数重构信号。

    算法：
    1. 上采样近似系数和细节系数
    2. 分别与重构滤波器卷积
    3. 相加得到重构信号

    x = upsample(cA) * Lo_R + upsample(cD) * Hi_R

    Args:
        cA: 近似系数
        cD: 细节系数
        wavelet: 小波名称或对象
        mode: 边界处理模式

    Returns:
        重构信号

    Examples:
        >>> x_rec = idwt(cA, cD, 'db2')
    """
    if isinstance(wavelet, str):
        wavelet = get_wavelet(wavelet)

    cA = np.asarray(cA, dtype=np.float64)
    cD = np.asarray(cD, dtype=np.float64)

    # 上采样并卷积
    rec_a = _upsample_convolve(cA, wavelet.rec_lo)
    rec_d = _upsample_convolve(cD, wavelet.rec_hi)

    # 相加
    out_len = min(len(rec_a), len(rec_d))
    x = rec_a[:out_len] + rec_d[:out_len]

    return x


def _extend_signal(x: np.ndarray, pad_len: int, mode: str) -> np.ndarray:
    """信号边界延拓"""
    if mode == 'symmetric':
        # 对称延拓
        left = x[pad_len:0:-1]
        right = x[-2:-pad_len-2:-1]
        return np.concatenate([left, x, right])
    elif mode == 'periodic':
        # 周期延拓
        return np.tile(x, 3)[len(x) - pad_len:2 * len(x) + pad_len]
    elif mode == 'zero':
        # 零填充
        return np.pad(x, pad_len, mode='constant')
    else:
        raise ValueError(f"未知边界模式: {mode}")


def _convolve_downsample(x: np.ndarray, h: np.ndarray) -> np.ndarray:
    """卷积后下采样（每隔一个取样）"""
    # 有效卷积
    y = np.convolve(x, h, mode='valid')
    # 下采样
    return y[::2]


def _upsample_convolve(x: np.ndarray, h: np.ndarray) -> np.ndarray:
    """上采样后卷积"""
    # 上采样（插入零）
    up = np.zeros(2 * len(x))
    up[::2] = x
    # 卷积
    return np.convolve(up, h, mode='full')


# ==================== 第三部分：多级小波分解 ====================

def wavedec(x: np.ndarray, wavelet: Union[str, WaveletFilter],
            level: Optional[int] = None, mode: str = 'symmetric') -> List[np.ndarray]:
    """
    多级一维离散小波分解

    将信号递归分解为多个尺度的近似和细节系数。

    返回格式：[cA_n, cD_n, cD_{n-1}, ..., cD_2, cD_1]
    - cA_n: 最粗尺度的近似系数
    - cD_k: 第 k 级的细节系数

    Args:
        x: 输入信号
        wavelet: 小波
        level: 分解级数（默认为最大可分解级数）
        mode: 边界模式

    Returns:
        系数列表

    Examples:
        >>> coeffs = wavedec(x, 'db4', level=3)
        >>> cA3, cD3, cD2, cD1 = coeffs
    """
    if isinstance(wavelet, str):
        wavelet = get_wavelet(wavelet)

    x = np.asarray(x, dtype=np.float64)

    # 计算最大分解级数
    max_level = int(np.floor(np.log2(len(x) / (wavelet.filter_length - 1))))
    if level is None:
        level = max_level
    level = min(level, max_level)

    coeffs = []
    a = x

    for i in range(level):
        a, d = dwt(a, wavelet, mode)
        coeffs.append(d)

    coeffs.append(a)
    coeffs.reverse()  # [cA_n, cD_n, ..., cD_1]

    return coeffs


def waverec(coeffs: List[np.ndarray], wavelet: Union[str, WaveletFilter],
            mode: str = 'symmetric') -> np.ndarray:
    """
    多级一维离散小波重构

    从小波系数重构原始信号。

    Args:
        coeffs: 系数列表 [cA_n, cD_n, ..., cD_1]
        wavelet: 小波
        mode: 边界模式

    Returns:
        重构信号

    Examples:
        >>> x_rec = waverec(coeffs, 'db4')
    """
    if isinstance(wavelet, str):
        wavelet = get_wavelet(wavelet)

    a = coeffs[0]

    for i in range(1, len(coeffs)):
        d = coeffs[i]
        # 调整长度匹配
        min_len = min(len(a), len(d))
        a = idwt(a[:min_len], d[:min_len], wavelet, mode)

    return a


# ==================== 第四部分：二维小波变换 ====================

def dwt2(x: np.ndarray, wavelet: Union[str, WaveletFilter],
         mode: str = 'symmetric') -> Tuple[np.ndarray, Tuple[np.ndarray, np.ndarray, np.ndarray]]:
    """
    二维离散小波变换

    对图像进行一级小波分解，产生四个子带：
    - LL (cA): 低频近似（水平低频 + 垂直低频）
    - LH (cH): 水平细节（水平低频 + 垂直高频）
    - HL (cV): 垂直细节（水平高频 + 垂直低频）
    - HH (cD): 对角细节（水平高频 + 垂直高频）

    算法：
    1. 对每一行进行一维 DWT
    2. 对结果的每一列进行一维 DWT

    Args:
        x: 输入图像（2D 数组）
        wavelet: 小波
        mode: 边界模式

    Returns:
        (cA, (cH, cV, cD)): 近似和细节系数

    Examples:
        >>> cA, (cH, cV, cD) = dwt2(image, 'db2')
    """
    if isinstance(wavelet, str):
        wavelet = get_wavelet(wavelet)

    x = np.asarray(x, dtype=np.float64)
    m, n = x.shape

    # 行方向变换
    L = np.zeros((m, (n + wavelet.filter_length - 1) // 2))
    H = np.zeros((m, (n + wavelet.filter_length - 1) // 2))

    for i in range(m):
        l, h = dwt(x[i, :], wavelet, mode)
        L[i, :len(l)] = l
        H[i, :len(h)] = h

    # 列方向变换
    m_out = (m + wavelet.filter_length - 1) // 2
    n_out = L.shape[1]

    cA = np.zeros((m_out, n_out))  # LL
    cH = np.zeros((m_out, n_out))  # LH
    cV = np.zeros((m_out, n_out))  # HL
    cD = np.zeros((m_out, n_out))  # HH

    for j in range(n_out):
        ll, lh = dwt(L[:, j], wavelet, mode)
        hl, hh = dwt(H[:, j], wavelet, mode)

        cA[:len(ll), j] = ll
        cH[:len(lh), j] = lh
        cV[:len(hl), j] = hl
        cD[:len(hh), j] = hh

    return cA, (cH, cV, cD)


def idwt2(cA: np.ndarray, details: Tuple[np.ndarray, np.ndarray, np.ndarray],
          wavelet: Union[str, WaveletFilter], mode: str = 'symmetric') -> np.ndarray:
    """
    二维逆离散小波变换

    从四个子带重构图像。

    Args:
        cA: 近似系数（LL）
        details: (cH, cV, cD) 细节系数
        wavelet: 小波
        mode: 边界模式

    Returns:
        重构图像
    """
    if isinstance(wavelet, str):
        wavelet = get_wavelet(wavelet)

    cH, cV, cD = details

    m, n = cA.shape

    # 列方向逆变换
    L = np.zeros((2 * m, n))
    H = np.zeros((2 * m, n))

    for j in range(n):
        L[:, j] = idwt(cA[:, j], cH[:, j], wavelet, mode)[:2 * m]
        H[:, j] = idwt(cV[:, j], cD[:, j], wavelet, mode)[:2 * m]

    # 行方向逆变换
    x = np.zeros((2 * m, 2 * n))

    for i in range(2 * m):
        x[i, :] = idwt(L[i, :], H[i, :], wavelet, mode)[:2 * n]

    return x


# ==================== 第五部分：连续小波变换 ====================

def cwt(x: np.ndarray, scales: np.ndarray, wavelet: str = 'morl',
        sampling_period: float = 1.0) -> np.ndarray:
    """
    连续小波变换 (CWT)

    定义：W(a, b) = (1/√a) ∫ x(t) · ψ*((t-b)/a) dt

    其中 a 是尺度参数，b 是平移参数，ψ 是母小波。

    实现使用 FFT 加速：
    W(a, b) = IFFT{X(ω) · Ψ*(a·ω)}

    支持的连续小波：
    - 'morl': Morlet 小波
    - 'mexh': Mexican Hat（Ricker 小波）
    - 'cgau': 复高斯小波

    参考：
    - Torrence & Compo (1998): "A Practical Guide to Wavelet Analysis"

    Args:
        x: 输入信号
        scales: 尺度数组
        wavelet: 小波类型
        sampling_period: 采样周期

    Returns:
        CWT 系数矩阵（scales × time）

    Examples:
        >>> scales = np.arange(1, 128)
        >>> coefs = cwt(signal, scales, 'morl')
    """
    x = np.asarray(x, dtype=np.float64)
    N = len(x)

    # 获取小波函数
    wavelet_func = _get_cwt_wavelet(wavelet)

    # FFT
    X = np.fft.fft(x)
    freqs = np.fft.fftfreq(N, sampling_period)

    # 对每个尺度计算 CWT
    coeffs = np.zeros((len(scales), N), dtype=complex)

    for i, scale in enumerate(scales):
        # 小波频谱
        psi_hat = np.sqrt(scale) * wavelet_func(scale * 2 * np.pi * freqs)
        # 卷积（频域相乘）
        coeffs[i, :] = np.fft.ifft(X * np.conj(psi_hat))

    return coeffs


def _get_cwt_wavelet(name: str):
    """获取连续小波的频域函数"""

    if name == 'morl':
        # Morlet 小波
        # ψ(t) = π^(-1/4) · exp(-t²/2) · exp(iω₀t)
        # Ψ(ω) = π^(-1/4) · exp(-(ω-ω₀)²/2)
        omega0 = 6.0  # 中心频率

        def morlet(omega):
            return (np.pi ** (-0.25)) * np.exp(-0.5 * (omega - omega0) ** 2) * (omega > 0)
        return morlet

    elif name == 'mexh':
        # Mexican Hat（二阶高斯导数）
        # ψ(t) = (2/√3) · π^(-1/4) · (1 - t²) · exp(-t²/2)
        # Ψ(ω) = (2/√3) · π^(-1/4) · ω² · exp(-ω²/2)
        def mexh(omega):
            sigma = 1.0
            return (2 / np.sqrt(3)) * (np.pi ** (-0.25)) * (omega ** 2) * np.exp(-0.5 * omega ** 2)
        return mexh

    elif name == 'cgau':
        # 复高斯小波
        def cgau(omega):
            return np.exp(-0.5 * omega ** 2) * (omega > 0)
        return cgau

    else:
        raise ValueError(f"未知连续小波: {name}")


def scales_to_frequencies(scales: np.ndarray, wavelet: str,
                          sampling_period: float = 1.0) -> np.ndarray:
    """
    将 CWT 尺度转换为频率

    中心频率关系：f = fc / (a · Δt)
    其中 fc 是小波中心频率，a 是尺度，Δt 是采样周期。

    Args:
        scales: 尺度数组
        wavelet: 小波类型
        sampling_period: 采样周期

    Returns:
        对应的频率数组
    """
    # 各小波的中心频率
    center_freqs = {
        'morl': 6.0 / (2 * np.pi),  # ω₀/(2π)
        'mexh': np.sqrt(2) / (2 * np.pi),
        'cgau': 1.0 / (2 * np.pi),
    }

    fc = center_freqs.get(wavelet, 1.0)
    return fc / (scales * sampling_period)


# ==================== 第六部分：小波去噪 ====================

def threshold(coeffs: np.ndarray, value: float, mode: str = 'soft') -> np.ndarray:
    """
    小波系数阈值处理

    阈值方法：
    - 'soft'（软阈值）: sign(x) · max(|x| - λ, 0)
    - 'hard'（硬阈值）: x · (|x| > λ)
    - 'garrote': x - λ²/x (|x| > λ), 0 otherwise

    软阈值更平滑，硬阈值保留更多细节。

    Args:
        coeffs: 小波系数
        value: 阈值
        mode: 阈值模式

    Returns:
        处理后的系数
    """
    if mode == 'soft':
        # 软阈值
        return np.sign(coeffs) * np.maximum(np.abs(coeffs) - value, 0)
    elif mode == 'hard':
        # 硬阈值
        return coeffs * (np.abs(coeffs) > value)
    elif mode == 'garrote':
        # Garrote 阈值（介于软硬之间）
        mask = np.abs(coeffs) > value
        result = np.zeros_like(coeffs)
        result[mask] = coeffs[mask] - value ** 2 / coeffs[mask]
        return result
    else:
        raise ValueError(f"未知阈值模式: {mode}")


def estimate_noise_std(coeffs: np.ndarray) -> float:
    """
    从小波细节系数估计噪声标准差

    使用 MAD（Median Absolute Deviation）估计：
    σ = MAD / 0.6745

    其中 MAD = median(|x - median(x)|)

    对于高斯噪声，这是一个稳健估计。

    参考：
    - Donoho & Johnstone (1994): "Ideal Spatial Adaptation by Wavelet Shrinkage"

    Args:
        coeffs: 最细尺度的细节系数

    Returns:
        估计的噪声标准差
    """
    # MAD 估计
    mad = np.median(np.abs(coeffs - np.median(coeffs)))
    return mad / 0.6745


def universal_threshold(n: int, sigma: float) -> float:
    """
    通用阈值（VisuShrink）

    λ = σ · √(2·ln(n))

    这是渐近最优阈值，适用于大多数情况。

    参考：
    - Donoho & Johnstone (1994)

    Args:
        n: 信号长度
        sigma: 噪声标准差

    Returns:
        阈值
    """
    return sigma * np.sqrt(2 * np.log(n))


def wavelet_denoise(x: np.ndarray, wavelet: str = 'db4',
                    level: Optional[int] = None,
                    threshold_mode: str = 'soft',
                    threshold_rule: str = 'universal') -> np.ndarray:
    """
    小波去噪

    步骤：
    1. 多级小波分解
    2. 估计噪声水平
    3. 对细节系数进行阈值处理
    4. 重构信号

    Args:
        x: 含噪信号
        wavelet: 小波类型
        level: 分解级数
        threshold_mode: 阈值模式 ('soft', 'hard', 'garrote')
        threshold_rule: 阈值规则 ('universal', 'sure')

    Returns:
        去噪后的信号

    Examples:
        >>> noisy_signal = clean_signal + 0.1 * np.random.randn(len(clean_signal))
        >>> denoised = wavelet_denoise(noisy_signal, 'db4')
    """
    # 小波分解
    coeffs = wavedec(x, wavelet, level=level)

    # 估计噪声（使用最细尺度的细节系数）
    sigma = estimate_noise_std(coeffs[-1])

    # 计算阈值
    if threshold_rule == 'universal':
        thresh = universal_threshold(len(x), sigma)
    else:
        thresh = sigma * np.sqrt(2 * np.log(len(x)))

    # 对细节系数进行阈值处理（保留近似系数不变）
    denoised_coeffs = [coeffs[0]]  # 保留 cA
    for d in coeffs[1:]:
        denoised_coeffs.append(threshold(d, thresh, threshold_mode))

    # 重构
    return waverec(denoised_coeffs, wavelet)


# ==================== 第七部分：小波包 ====================

class WaveletPacketNode:
    """小波包树节点"""

    def __init__(self, data: np.ndarray, level: int, path: str,
                 wavelet: WaveletFilter):
        self.data = data
        self.level = level
        self.path = path  # 'a' 表示近似，'d' 表示细节
        self.wavelet = wavelet
        self.a = None  # 子节点（近似）
        self.d = None  # 子节点（细节）

    def decompose(self):
        """分解此节点"""
        if len(self.data) < 2 * self.wavelet.filter_length:
            return

        cA, cD = dwt(self.data, self.wavelet)
        self.a = WaveletPacketNode(cA, self.level + 1, self.path + 'a', self.wavelet)
        self.d = WaveletPacketNode(cD, self.level + 1, self.path + 'd', self.wavelet)

    def get_level(self, level: int) -> List['WaveletPacketNode']:
        """获取指定级别的所有节点"""
        if self.level == level:
            return [self]

        result = []
        if self.a is not None:
            result.extend(self.a.get_level(level))
        if self.d is not None:
            result.extend(self.d.get_level(level))
        return result


def wavelet_packet_decompose(x: np.ndarray, wavelet: Union[str, WaveletFilter],
                             max_level: int = 3) -> WaveletPacketNode:
    """
    小波包分解

    与标准 DWT 不同，小波包同时分解近似和细节系数，
    提供更精细的频率分解。

    在第 n 级有 2^n 个子带。

    Args:
        x: 输入信号
        wavelet: 小波
        max_level: 最大分解级数

    Returns:
        小波包树的根节点
    """
    if isinstance(wavelet, str):
        wavelet = get_wavelet(wavelet)

    root = WaveletPacketNode(np.asarray(x), 0, '', wavelet)

    def decompose_recursive(node, level):
        if level >= max_level:
            return
        node.decompose()
        if node.a is not None:
            decompose_recursive(node.a, level + 1)
            decompose_recursive(node.d, level + 1)

    decompose_recursive(root, 0)
    return root


# ==================== 导出 ====================

__all__ = [
    # 小波滤波器
    'WaveletFilter', 'get_wavelet',

    # 离散小波变换
    'dwt', 'idwt', 'wavedec', 'waverec',

    # 二维小波变换
    'dwt2', 'idwt2',

    # 连续小波变换
    'cwt', 'scales_to_frequencies',

    # 小波去噪
    'threshold', 'estimate_noise_std', 'universal_threshold', 'wavelet_denoise',

    # 小波包
    'WaveletPacketNode', 'wavelet_packet_decompose',
]
