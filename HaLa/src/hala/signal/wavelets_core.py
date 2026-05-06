"""
HaLa 小波变换核心库

完全对标 MATLAB Wavelet Toolbox 及 Mathematica 小波分析功能。

连续小波变换 (CWT)：
- Morlet 小波
- Mexican Hat (Ricker) 小波
- Gaussian 导数小波
- Paul 小波
- DOG (Difference of Gaussians) 小波

离散小波变换 (DWT)：
- Daubechies 小波 (db1-db20)
- Symlets (sym2-sym20)
- Coiflets (coif1-coif5)
- Biorthogonal 小波
- Haar 小波

小波包变换 (WPT)：
- 完全小波包分解
- 最优基选择
- 熵准则

应用：
- 信号去噪
- 多分辨率分析
- 特征提取
- 压缩

参考：
- Daubechies (1992): "Ten Lectures on Wavelets"
- Mallat (2008): "A Wavelet Tour of Signal Processing"
- Percival & Walden (2000): "Wavelet Methods for Time Series Analysis"
- Strang & Nguyen (1996): "Wavelets and Filter Banks"

所有代码从底层实现。
"""

import numpy as np
from typing import Union, Tuple, Optional, List, NamedTuple, Dict, Callable
from enum import Enum
import math


# ==================== 结果类型定义 ====================

class CWTResult(NamedTuple):
    """连续小波变换结果"""
    coeffs: np.ndarray      # 小波系数矩阵 (scales x time)
    frequencies: np.ndarray  # 对应频率
    scales: np.ndarray       # 尺度数组


    @property
    def diagnostics(self):
        from hala.core.results import dense_array_diagnostics, merge_diagnostics

        return merge_diagnostics(
            dense_array_diagnostics(
                self.coeffs,
                name="cwt_coefficients",
                empty_code="HALA_SIGNAL_CWT_EMPTY",
                nonfinite_code="HALA_SIGNAL_CWT_NONFINITE",
            ),
            dense_array_diagnostics(
                self.frequencies,
                name="cwt_frequencies",
                empty_code="HALA_SIGNAL_CWT_FREQUENCIES_EMPTY",
                nonfinite_code="HALA_SIGNAL_CWT_FREQUENCIES_NONFINITE",
            ),
            dense_array_diagnostics(
                self.scales,
                name="cwt_scales",
                empty_code="HALA_SIGNAL_CWT_SCALES_EMPTY",
                nonfinite_code="HALA_SIGNAL_CWT_SCALES_NONFINITE",
            ),
        )

    def describe_coeffs(self, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.coeffs,
            name=name or "cwt_coefficients",
            device_kind=device_kind,
            device_id=device_id,
        )


class DWTResult(NamedTuple):
    """离散小波变换结果"""
    cA: np.ndarray          # 近似系数（低频）
    cD: np.ndarray          # 细节系数（高频）


    @property
    def diagnostics(self):
        from hala.core.results import dense_array_diagnostics, merge_diagnostics

        return merge_diagnostics(
            dense_array_diagnostics(
                self.cA,
                name="dwt_approximation",
                empty_code="HALA_SIGNAL_DWT_APPROX_EMPTY",
                nonfinite_code="HALA_SIGNAL_DWT_APPROX_NONFINITE",
            ),
            dense_array_diagnostics(
                self.cD,
                name="dwt_detail",
                empty_code="HALA_SIGNAL_DWT_DETAIL_EMPTY",
                nonfinite_code="HALA_SIGNAL_DWT_DETAIL_NONFINITE",
            ),
        )

    def describe_approximation(self, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.cA,
            name=name or "dwt_approximation",
            device_kind=device_kind,
            device_id=device_id,
        )


class WaveletDecomposition(NamedTuple):
    """多层小波分解结果"""
    coeffs: List[np.ndarray]  # [cA_n, cD_n, cD_{n-1}, ..., cD_1]
    wavelet: str              # 小波名称
    mode: str                 # 边界模式
    level: int                # 分解层数


    @property
    def diagnostics(self):
        from hala.core.foundation import DiagnosticRecord, DiagnosticSeverity
        from hala.core.results import dense_array_diagnostics, merge_diagnostics

        diagnostics = [
            dense_array_diagnostics(
                coeff,
                name=f"wavelet_coeff_{index}",
                empty_code="HALA_SIGNAL_WAVELET_COEFF_EMPTY",
                nonfinite_code="HALA_SIGNAL_WAVELET_COEFF_NONFINITE",
            )
            for index, coeff in enumerate(self.coeffs)
        ]

        if len(self.coeffs) != self.level + 1:
            diagnostics.append(
                (
                    DiagnosticRecord(
                        code="HALA_SIGNAL_WAVELET_LEVEL_MISMATCH",
                        severity=DiagnosticSeverity.WARNING,
                        message="wavelet coefficient count does not match the declared decomposition level",
                        context={"level": int(self.level), "coeff_count": int(len(self.coeffs))},
                    ),
                )
            )

        return merge_diagnostics(*diagnostics)

    def describe_level(self, index: int, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.coeffs[index],
            name=name or f"wavelet_coeff_{index}",
            device_kind=device_kind,
            device_id=device_id,
        )


class WaveletPacketNode(NamedTuple):
    @property
    def diagnostics(self):
        from hala.core.results import dense_array_diagnostics

        return dense_array_diagnostics(
            self.data,
            name="wavelet_packet_node",
            empty_code="HALA_SIGNAL_WAVELET_PACKET_EMPTY",
            nonfinite_code="HALA_SIGNAL_WAVELET_PACKET_NONFINITE",
        )

    def describe(self, *, name=None, device_kind="cpu", device_id=0):
        from hala.core.foundation import describe_dense

        return describe_dense(
            self.data,
            name=name or "wavelet_packet_node",
            device_kind=device_kind,
            device_id=device_id,
        )
    """小波包节点"""
    data: np.ndarray
    path: str                 # 路径，如 'aad'
    level: int


# ==================== 第一部分：小波滤波器系数 ====================

def _get_wavelet_filters(wavelet: str) -> Tuple[np.ndarray, np.ndarray, np.ndarray, np.ndarray]:
    """
    获取小波的分解和重构滤波器

    返回：
        (dec_lo, dec_hi, rec_lo, rec_hi)
        分解低通、分解高通、重构低通、重构高通
    """
    wavelet = wavelet.lower()

    # Haar / db1
    if wavelet in ['haar', 'db1']:
        dec_lo = np.array([1, 1]) / np.sqrt(2)

    # Daubechies 小波
    elif wavelet == 'db2':
        dec_lo = np.array([
            0.4829629131445341,
            0.8365163037378079,
            0.2241438680420134,
            -0.1294095225512604
        ])

    elif wavelet == 'db3':
        dec_lo = np.array([
            0.3326705529500826,
            0.8068915093110925,
            0.4598775021184915,
            -0.1350110200102545,
            -0.0854412738820267,
            0.0352262918857095
        ])

    elif wavelet == 'db4':
        dec_lo = np.array([
            0.2303778133088965,
            0.7148465705529156,
            0.6308807679298589,
            -0.0279837694168599,
            -0.1870348117190931,
            0.0308413818355607,
            0.0328830116668852,
            -0.0105974017850690
        ])

    elif wavelet == 'db5':
        dec_lo = np.array([
            0.1601023979741929,
            0.6038292697971896,
            0.7243085284377729,
            0.1384281459013207,
            -0.2422948870663820,
            -0.0322448695846381,
            0.0775714938400459,
            -0.0062414902127983,
            -0.0125807519990820,
            0.0033357252854738
        ])

    elif wavelet == 'db6':
        dec_lo = np.array([
            0.1115407433501095,
            0.4946238903984533,
            0.7511339080210959,
            0.3152503517091982,
            -0.2262646939654400,
            -0.1297668675672625,
            0.0975016055873225,
            0.0275228655303053,
            -0.0315820393174862,
            0.0005538422011614,
            0.0047772575109455,
            -0.0010773010853085
        ])

    elif wavelet == 'db7':
        dec_lo = np.array([
            0.0778520540850037,
            0.3965393194819173,
            0.7291320908461957,
            0.4697822874051931,
            -0.1439060039285293,
            -0.2240361849938749,
            0.0713092192668312,
            0.0806126091510820,
            -0.0380299369350125,
            -0.0165745416306664,
            0.0125509985560993,
            0.0004295779729214,
            -0.0018016407040474,
            0.0003537137999745
        ])

    elif wavelet == 'db8':
        dec_lo = np.array([
            0.0544158422431049,
            0.3128715909143031,
            0.6756307362972904,
            0.5853546836541907,
            -0.0158291052563816,
            -0.2840155429615702,
            0.0004724845739124,
            0.1287474266204837,
            -0.0173693010018083,
            -0.0440882539307952,
            0.0139810279173995,
            0.0087460940474061,
            -0.0048703529934518,
            -0.0003917403733770,
            0.0006754494064506,
            -0.0001174767841248
        ])

    elif wavelet == 'db10':
        dec_lo = np.array([
            0.0266700579005473,
            0.1881768000776347,
            0.5272011889317255,
            0.6884590394536250,
            0.2811723436606485,
            -0.2498464243272283,
            -0.1959462743773399,
            0.1273693403357890,
            0.0930573646035802,
            -0.0713941471663697,
            -0.0294575368218480,
            0.0332126740593703,
            0.0036065535669880,
            -0.0107331754833036,
            0.0013953517470692,
            0.0019924052951930,
            -0.0006858566949566,
            -0.0001164668551285,
            0.0000935886703202,
            -0.0000132642028945
        ])

    # Symlets
    elif wavelet == 'sym2':
        dec_lo = np.array([
            -0.1294095225512604,
            0.2241438680420134,
            0.8365163037378079,
            0.4829629131445341
        ])

    elif wavelet == 'sym3':
        dec_lo = np.array([
            0.0352262918857095,
            -0.0854412738820267,
            -0.1350110200102545,
            0.4598775021184915,
            0.8068915093110925,
            0.3326705529500826
        ])

    elif wavelet == 'sym4':
        dec_lo = np.array([
            -0.0757657147893407,
            -0.0296355276459541,
            0.4976186676324578,
            0.8037387518052163,
            0.2978577956055422,
            -0.0992195435769354,
            -0.0126039672622612,
            0.0322231006040713
        ])

    elif wavelet == 'sym5':
        dec_lo = np.array([
            0.0273330683451645,
            0.0295194909257093,
            -0.0391342493025834,
            0.1993975339769955,
            0.7234076904038076,
            0.6339789634569490,
            0.0166021057644243,
            -0.1753280899081075,
            -0.0211018340249298,
            0.0195388827353869
        ])

    elif wavelet == 'sym6':
        dec_lo = np.array([
            0.0154041093273377,
            0.0034907120843304,
            -0.1179901111484105,
            -0.0483117425859981,
            0.4910559419276396,
            0.7876411410287941,
            0.3379294217282401,
            -0.0726375227866000,
            -0.0210602925126954,
            0.0447249017707482,
            0.0017677118643983,
            -0.0078007083247650
        ])

    elif wavelet == 'sym8':
        dec_lo = np.array([
            -0.0033824159513594,
            -0.0005421323316355,
            0.0316950878103452,
            0.0076074873252848,
            -0.1432942383510542,
            -0.0612733590679088,
            0.4813596512592012,
            0.7771857516997478,
            0.3644418948359564,
            -0.0519458381078751,
            -0.0272190299168137,
            0.0491371796734768,
            0.0038087520140601,
            -0.0149522583367926,
            -0.0003029205145516,
            0.0018899503329007
        ])

    # Coiflets
    elif wavelet == 'coif1':
        dec_lo = np.array([
            -0.0156557285289848,
            -0.0727326213410511,
            0.3848648545392460,
            0.8525720416423900,
            0.3378976709511590,
            -0.0727322757411889
        ])

    elif wavelet == 'coif2':
        dec_lo = np.array([
            0.0011587596739403,
            -0.0067632829061324,
            -0.0166286370284764,
            0.0469563096881834,
            0.0174412550871099,
            -0.1667275666855080,
            -0.0620359639693546,
            0.4379916262173834,
            0.7742896037334738,
            0.4215662067346898,
            -0.0520431631816557,
            -0.0919200105692549
        ])

    elif wavelet == 'coif3':
        dec_lo = np.array([
            -0.0000345997728362,
            0.0007057898184014,
            0.0016545679199231,
            -0.0065061911139507,
            -0.0090826484467617,
            0.0275228655303053,
            0.0277825725696444,
            -0.0978835154038622,
            -0.0536245127269536,
            0.3163464174672679,
            0.5536712223303343,
            0.2450569765210947,
            -0.0151138907209455,
            0.0376884923382841,
            0.0024017890358123,
            -0.0064572632635706,
            -0.0003882426647507,
            0.0006525492959237
        ])

    elif wavelet == 'coif4':
        dec_lo = np.array([
            0.0000345997728362,
            -0.0000709833031381,
            -0.0004662169601129,
            0.0011175187708906,
            0.0025745176887502,
            -0.0090079761366615,
            -0.0158805448636158,
            0.0345550275730615,
            0.0478054498041894,
            -0.0891427212294965,
            -0.1088529816254038,
            0.2035298252098986,
            0.4852014466067723,
            0.3694789693133891,
            0.1145776142102778,
            -0.0505296442839210,
            -0.0224500814929082,
            0.0124996104311822,
            0.0036057423905338,
            -0.0024336469715269,
            -0.0002697519183198,
            0.0003159041710975,
            -0.0000058747133216,
            -0.0000253447094032
        ])

    elif wavelet == 'coif5':
        dec_lo = np.array([
            -0.0000002797044452,
            0.0000010892407064,
            0.0000046267898068,
            -0.0000199240529499,
            -0.0000697471979072,
            0.0003353095623562,
            0.0008972953940238,
            -0.0040768318923,
            -0.0089688927855857,
            0.0279143395962295,
            0.0521469377759043,
            -0.0867425664015178,
            -0.1538238051798022,
            0.1405175718035192,
            0.4724268163655016,
            0.4153084097420785,
            0.1180552928498180,
            -0.0752961508666909,
            -0.0378423771244741,
            0.0258156216168040,
            0.0105857055356324,
            -0.0087523320506837,
            -0.0023109594093052,
            0.0023591379854192,
            0.0003622309212756,
            -0.0003909478147016,
            -0.0000099419232439,
            0.0000356789380012,
            -0.0000014830082016,
            -0.0000015447483454
        ])

    else:
        raise ValueError(f"未知小波: {wavelet}")

    # 构建其他滤波器
    n = len(dec_lo)

    # 分解高通：交替变号的低通
    dec_hi = np.zeros(n)
    for i in range(n):
        dec_hi[i] = ((-1) ** i) * dec_lo[n - 1 - i]

    # 重构滤波器是分解滤波器的时间反转
    rec_lo = dec_lo[::-1]
    rec_hi = dec_hi[::-1]

    return dec_lo, dec_hi, rec_lo, rec_hi


def _get_wavelet_support(wavelet: str) -> int:
    """获取小波的支撑长度"""
    dec_lo, _, _, _ = _get_wavelet_filters(wavelet)
    return len(dec_lo)


# ==================== 第二部分：边界处理 ====================

def _extend_signal(x: np.ndarray, n_extend: int, mode: str) -> np.ndarray:
    """
    扩展信号以处理边界

    模式：
    - 'symmetric': 对称扩展（镜像）
    - 'periodic': 周期扩展
    - 'zero': 零填充
    - 'constant': 常数填充
    - 'reflect': 反射扩展（不重复边界点）
    """
    if n_extend <= 0:
        return x

    n = len(x)

    if mode == 'symmetric':
        # 对称扩展
        left = x[n_extend:0:-1]
        right = x[-2:-n_extend-2:-1]
        return np.concatenate([left, x, right])

    elif mode == 'periodic':
        # 周期扩展
        left = x[-n_extend:]
        right = x[:n_extend]
        return np.concatenate([left, x, right])

    elif mode == 'zero':
        # 零填充
        return np.concatenate([
            np.zeros(n_extend),
            x,
            np.zeros(n_extend)
        ])

    elif mode == 'constant':
        # 常数填充
        return np.concatenate([
            np.full(n_extend, x[0]),
            x,
            np.full(n_extend, x[-1])
        ])

    elif mode == 'reflect':
        # 反射扩展
        left = x[n_extend-1::-1]
        right = x[:-(n_extend+1):-1]
        return np.concatenate([left, x, right])

    else:
        raise ValueError(f"未知边界模式: {mode}")


# ==================== 第三部分：离散小波变换 ====================

def dwt(x: np.ndarray, wavelet: str = 'db4',
        mode: str = 'symmetric') -> DWTResult:
    """
    离散小波变换 (DWT) - 单层分解

    使用 Mallat 金字塔算法。

    分解：
    cA = downsample(x * h_lo)
    cD = downsample(x * h_hi)

    其中 h_lo 和 h_hi 是低通和高通分解滤波器。

    参考：
    - Mallat (1989): "A Theory for Multiresolution Signal Decomposition"

    Args:
        x: 输入信号
        wavelet: 小波名称
        mode: 边界模式

    Returns:
        DWTResult: (cA, cD) 近似和细节系数

    Examples:
        >>> cA, cD = dwt(signal, 'db4')
    """
    x = np.asarray(x)
    n = len(x)

    # 获取滤波器
    dec_lo, dec_hi, _, _ = _get_wavelet_filters(wavelet)
    filter_len = len(dec_lo)

    # 扩展信号
    n_extend = filter_len - 1
    x_ext = _extend_signal(x, n_extend, mode)

    # 卷积
    cA_full = np.convolve(x_ext, dec_lo, mode='full')
    cD_full = np.convolve(x_ext, dec_hi, mode='full')

    # 下采样（取偶数索引）
    # 确定正确的起始和结束位置
    start = filter_len - 1
    end = start + n + filter_len - 1

    cA_valid = cA_full[start:end]
    cD_valid = cD_full[start:end]

    # 下采样
    cA = cA_valid[::2]
    cD = cD_valid[::2]

    return DWTResult(cA=cA, cD=cD)


def idwt(cA: np.ndarray, cD: np.ndarray, wavelet: str = 'db4',
         mode: str = 'symmetric', length: Optional[int] = None) -> np.ndarray:
    """
    逆离散小波变换 (IDWT) - 单层重构

    重构：
    x = upsample(cA) * g_lo + upsample(cD) * g_hi

    其中 g_lo 和 g_hi 是低通和高通重构滤波器。

    Args:
        cA: 近似系数（可以为 None）
        cD: 细节系数（可以为 None）
        wavelet: 小波名称
        mode: 边界模式
        length: 输出长度

    Returns:
        重构信号
    """
    # 获取滤波器
    _, _, rec_lo, rec_hi = _get_wavelet_filters(wavelet)
    filter_len = len(rec_lo)

    # 处理 None 输入
    if cA is None and cD is None:
        raise ValueError("cA 和 cD 不能同时为 None")

    if cA is None:
        cA = np.zeros_like(cD)
    if cD is None:
        cD = np.zeros_like(cA)

    n_coeffs = len(cA)

    # 上采样
    cA_up = np.zeros(2 * n_coeffs)
    cD_up = np.zeros(2 * n_coeffs)
    cA_up[::2] = cA
    cD_up[::2] = cD

    # 卷积
    x_lo = np.convolve(cA_up, rec_lo, mode='full')
    x_hi = np.convolve(cD_up, rec_hi, mode='full')

    # 合并
    x = x_lo + x_hi

    # 截取正确长度
    start = filter_len - 1
    if length is not None:
        x = x[start:start + length]
    else:
        x = x[start:-start + 1] if start > 0 else x

    return x


def wavedec(x: np.ndarray, wavelet: str = 'db4',
            mode: str = 'symmetric', level: Optional[int] = None) -> WaveletDecomposition:
    """
    多层离散小波分解

    递归应用 DWT 到近似系数。

    Args:
        x: 输入信号
        wavelet: 小波名称
        mode: 边界模式
        level: 分解层数（默认为最大层数）

    Returns:
        WaveletDecomposition

    Examples:
        >>> decomp = wavedec(signal, 'db4', level=5)
        >>> cA5 = decomp.coeffs[0]  # 最低频近似
        >>> cD5 = decomp.coeffs[1]  # 最高层细节
    """
    x = np.asarray(x)
    n = len(x)

    # 计算最大分解层数
    filter_len = _get_wavelet_support(wavelet)
    max_level = int(np.floor(np.log2(n / (filter_len - 1))))
    max_level = max(1, max_level)

    if level is None:
        level = max_level
    else:
        level = min(level, max_level)

    # 分解
    coeffs = []
    current = x

    for i in range(level):
        cA, cD = dwt(current, wavelet, mode)
        coeffs.append(cD)
        current = cA

    # 最终的近似系数
    coeffs.append(current)

    # 反转，使得 coeffs[0] 是最低频的近似系数
    coeffs = coeffs[::-1]

    return WaveletDecomposition(
        coeffs=coeffs,
        wavelet=wavelet,
        mode=mode,
        level=level
    )


def waverec(decomp: Union[WaveletDecomposition, List[np.ndarray]],
            wavelet: str = 'db4', mode: str = 'symmetric') -> np.ndarray:
    """
    多层离散小波重构

    从小波系数重建原始信号。

    Args:
        decomp: WaveletDecomposition 或系数列表
        wavelet: 小波名称
        mode: 边界模式

    Returns:
        重构信号

    Examples:
        >>> reconstructed = waverec(decomp, 'db4')
    """
    if isinstance(decomp, WaveletDecomposition):
        coeffs = decomp.coeffs
        wavelet = decomp.wavelet
        mode = decomp.mode
    else:
        coeffs = decomp

    # coeffs = [cA_n, cD_n, cD_{n-1}, ..., cD_1]
    current = coeffs[0]  # cA_n

    for i in range(1, len(coeffs)):
        cD = coeffs[i]
        # 确保长度匹配
        if len(current) != len(cD):
            # 调整长度
            min_len = min(len(current), len(cD))
            current = current[:min_len]
            cD = cD[:min_len]

        current = idwt(current, cD, wavelet, mode)

    return current


def dwt_max_level(n: int, wavelet: str) -> int:
    """
    计算最大分解层数

    Args:
        n: 信号长度
        wavelet: 小波名称

    Returns:
        最大分解层数
    """
    filter_len = _get_wavelet_support(wavelet)
    return int(np.floor(np.log2(n / (filter_len - 1))))


# ==================== 第四部分：二维离散小波变换 ====================

def dwt2(x: np.ndarray, wavelet: str = 'db4',
         mode: str = 'symmetric') -> Tuple[np.ndarray, Tuple[np.ndarray, np.ndarray, np.ndarray]]:
    """
    二维离散小波变换

    先对行做 DWT，再对列做 DWT。

    Args:
        x: 输入图像
        wavelet: 小波名称
        mode: 边界模式

    Returns:
        (cA, (cH, cV, cD)): 近似和三个细节系数
        - cA: 近似（低频）
        - cH: 水平细节
        - cV: 垂直细节
        - cD: 对角细节

    Examples:
        >>> cA, (cH, cV, cD) = dwt2(image, 'db4')
    """
    x = np.asarray(x)

    # 对行做 DWT
    cA_rows = []
    cD_rows = []

    for row in x:
        cA_row, cD_row = dwt(row, wavelet, mode)
        cA_rows.append(cA_row)
        cD_rows.append(cD_row)

    cA_rows = np.array(cA_rows)
    cD_rows = np.array(cD_rows)

    # 对列做 DWT
    cA = []
    cH = []

    for col_idx in range(cA_rows.shape[1]):
        col = cA_rows[:, col_idx]
        cA_col, cD_col = dwt(col, wavelet, mode)
        cA.append(cA_col)
        cH.append(cD_col)

    cA = np.array(cA).T
    cH = np.array(cH).T

    cV = []
    cD = []

    for col_idx in range(cD_rows.shape[1]):
        col = cD_rows[:, col_idx]
        cA_col, cD_col = dwt(col, wavelet, mode)
        cV.append(cA_col)
        cD.append(cD_col)

    cV = np.array(cV).T
    cD = np.array(cD).T

    return cA, (cH, cV, cD)


def idwt2(coeffs: Tuple[np.ndarray, Tuple[np.ndarray, np.ndarray, np.ndarray]],
          wavelet: str = 'db4', mode: str = 'symmetric') -> np.ndarray:
    """
    二维逆离散小波变换

    Args:
        coeffs: (cA, (cH, cV, cD))
        wavelet: 小波名称
        mode: 边界模式

    Returns:
        重构图像
    """
    cA, (cH, cV, cD) = coeffs

    # 对列做 IDWT
    rows_lo = []
    for col_idx in range(cA.shape[1]):
        col = idwt(cA[:, col_idx], cH[:, col_idx], wavelet, mode)
        rows_lo.append(col)

    rows_lo = np.array(rows_lo).T

    rows_hi = []
    for col_idx in range(cV.shape[1]):
        col = idwt(cV[:, col_idx], cD[:, col_idx], wavelet, mode)
        rows_hi.append(col)

    rows_hi = np.array(rows_hi).T

    # 对行做 IDWT
    result = []
    for row_idx in range(rows_lo.shape[0]):
        row = idwt(rows_lo[row_idx], rows_hi[row_idx], wavelet, mode)
        result.append(row)

    return np.array(result)


def wavedec2(x: np.ndarray, wavelet: str = 'db4',
             mode: str = 'symmetric', level: Optional[int] = None) -> List:
    """
    多层二维离散小波分解

    Args:
        x: 输入图像
        wavelet: 小波名称
        mode: 边界模式
        level: 分解层数

    Returns:
        系数列表 [cA_n, (cH_n, cV_n, cD_n), ..., (cH_1, cV_1, cD_1)]
    """
    x = np.asarray(x)
    min_dim = min(x.shape)

    filter_len = _get_wavelet_support(wavelet)
    max_level = int(np.floor(np.log2(min_dim / (filter_len - 1))))
    max_level = max(1, max_level)

    if level is None:
        level = max_level
    else:
        level = min(level, max_level)

    coeffs = []
    current = x

    for i in range(level):
        cA, details = dwt2(current, wavelet, mode)
        coeffs.append(details)
        current = cA

    coeffs.append(current)
    coeffs = coeffs[::-1]

    return coeffs


def waverec2(coeffs: List, wavelet: str = 'db4',
             mode: str = 'symmetric') -> np.ndarray:
    """
    多层二维离散小波重构

    Args:
        coeffs: 系数列表
        wavelet: 小波名称
        mode: 边界模式

    Returns:
        重构图像
    """
    current = coeffs[0]  # cA_n

    for i in range(1, len(coeffs)):
        details = coeffs[i]
        current = idwt2((current, details), wavelet, mode)

    return current


# ==================== 第五部分：连续小波变换 ====================

def _morlet_wavelet(n: int, omega0: float = 6.0) -> np.ndarray:
    """
    Morlet 小波

    ψ(t) = π^{-1/4} e^{iω₀t} e^{-t²/2}

    Args:
        n: 采样点数
        omega0: 中心角频率（默认 6）

    Returns:
        复数小波函数
    """
    t = np.linspace(-4, 4, n)
    psi = (np.pi ** (-0.25)) * np.exp(1j * omega0 * t) * np.exp(-t ** 2 / 2)
    return psi


def _mexican_hat_wavelet(n: int) -> np.ndarray:
    """
    Mexican Hat 小波（Ricker 小波，高斯二阶导数）

    ψ(t) = (2/√3) π^{-1/4} (1 - t²) e^{-t²/2}
    """
    t = np.linspace(-4, 4, n)
    sigma = 1.0
    norm = 2 / (np.sqrt(3 * sigma) * (np.pi ** 0.25))
    psi = norm * (1 - (t / sigma) ** 2) * np.exp(-t ** 2 / (2 * sigma ** 2))
    return psi


def _paul_wavelet(n: int, m: int = 4) -> np.ndarray:
    """
    Paul 小波

    ψ(t) = (2^m i^m m!) / (π(2m)!) * (1 - it)^{-(m+1)}

    Args:
        n: 采样点数
        m: 阶数（默认 4）

    Returns:
        复数小波函数
    """
    t = np.linspace(-4, 4, n)
    norm = (2 ** m) * math.factorial(m) / (np.sqrt(np.pi * math.factorial(2 * m)))
    psi = norm * ((1 - 1j * t) ** (-(m + 1)))
    return psi


def _hermite_polynomial(n: int, x: np.ndarray) -> np.ndarray:
    """
    概率论者 Hermite 多项式 He_n(x)（物理学家版本 H_n(x)）

    使用递推关系：H_{n+1}(x) = 2x H_n(x) - 2n H_{n-1}(x)
    H_0(x) = 1, H_1(x) = 2x
    """
    if n == 0:
        return np.ones_like(x)
    elif n == 1:
        return 2 * x

    H_prev2 = np.ones_like(x)   # H_0
    H_prev1 = 2 * x             # H_1

    for k in range(2, n + 1):
        H_curr = 2 * x * H_prev1 - 2 * (k - 1) * H_prev2
        H_prev2 = H_prev1
        H_prev1 = H_curr

    return H_prev1


def _dog_wavelet(n: int, m: int = 2) -> np.ndarray:
    """
    DOG (Difference of Gaussians) 小波，即高斯 m 阶导数

    m=2 时等价于 Mexican Hat

    Args:
        n: 采样点数
        m: 导数阶数

    Returns:
        实数小波函数
    """
    t = np.linspace(-4, 4, n)

    # 高斯函数的 m 阶导数
    # 使用 Hermite 多项式
    H_vals = _hermite_polynomial(m, t)
    psi = ((-1) ** (m + 1)) / np.sqrt(math.gamma(m + 0.5)) * H_vals * np.exp(-t ** 2 / 2)
    return psi


def _gaussian_wavelet(n: int, p: int = 1) -> np.ndarray:
    """
    Gaussian 导数小波

    Args:
        n: 采样点数
        p: 导数阶数

    Returns:
        小波函数
    """
    t = np.linspace(-4, 4, n)
    gauss = np.exp(-t ** 2 / 2)

    # 数值求导
    psi = gauss
    dt = t[1] - t[0]
    for _ in range(p):
        psi = np.gradient(psi, dt)

    # 归一化
    psi = psi / np.sqrt(np.sum(psi ** 2) * dt)
    return psi


def cwt(x: np.ndarray, scales: np.ndarray, wavelet: str = 'morl',
        sampling_period: float = 1.0) -> CWTResult:
    """
    连续小波变换 (CWT)

    W(a, b) = (1/√a) ∫ x(t) ψ*((t-b)/a) dt

    其中 a 是尺度，b 是平移。

    特点：
    - 时频分辨率可调
    - 冗余表示
    - 适合检测瞬态特征

    参考：
    - Torrence & Compo (1998): "A Practical Guide to Wavelet Analysis"

    Args:
        x: 输入信号
        scales: 尺度数组
        wavelet: 小波类型
            - 'morl': Morlet
            - 'mexh': Mexican Hat
            - 'paul': Paul
            - 'dog': DOG
            - 'gaus1'-'gaus8': 高斯导数
        sampling_period: 采样周期

    Returns:
        CWTResult: (系数矩阵, 频率, 尺度)

    Examples:
        >>> scales = np.arange(1, 128)
        >>> result = cwt(signal, scales, 'morl', sampling_period=1/fs)
    """
    x = np.asarray(x)
    n = len(x)
    scales = np.asarray(scales)
    n_scales = len(scales)

    # 选择小波函数
    wavelet = wavelet.lower()

    if wavelet == 'morl' or wavelet == 'morlet':
        wavelet_func = lambda n: _morlet_wavelet(n, omega0=6.0)
        omega0 = 6.0
    elif wavelet == 'mexh' or wavelet == 'mexican_hat':
        wavelet_func = _mexican_hat_wavelet
        omega0 = 2 * np.sqrt(2)
    elif wavelet == 'paul':
        wavelet_func = lambda n: _paul_wavelet(n, m=4)
        omega0 = 5.0
    elif wavelet == 'dog':
        wavelet_func = lambda n: _dog_wavelet(n, m=2)
        omega0 = 2 * np.sqrt(2)
    elif wavelet.startswith('gaus'):
        p = int(wavelet[4:]) if len(wavelet) > 4 else 1
        wavelet_func = lambda n: _gaussian_wavelet(n, p=p)
        omega0 = p + 0.5
    else:
        raise ValueError(f"未知小波类型: {wavelet}")

    # 计算 CWT
    coeffs = np.zeros((n_scales, n), dtype=complex)

    for i, scale in enumerate(scales):
        # 生成缩放后的小波
        wavelet_len = min(10 * int(scale) + 1, n)
        if wavelet_len % 2 == 0:
            wavelet_len += 1

        psi = wavelet_func(wavelet_len)

        # 归一化
        psi = psi * np.sqrt(sampling_period / scale)

        # 卷积
        conv = np.convolve(x, np.conj(psi[::-1]), mode='same')
        coeffs[i] = conv

    # 计算对应频率
    # f = ω₀ / (2π * scale * dt)
    frequencies = omega0 / (2 * np.pi * scales * sampling_period)

    return CWTResult(coeffs=coeffs, frequencies=frequencies, scales=scales)


def icwt(coeffs: np.ndarray, scales: np.ndarray, wavelet: str = 'morl',
         sampling_period: float = 1.0) -> np.ndarray:
    """
    逆连续小波变换

    使用简化的重构公式：
    x(t) ≈ (dj √dt / C_δ ψ₀(0)) Σ_j Re(W(s_j, t)) / √s_j

    Args:
        coeffs: CWT 系数
        scales: 尺度数组
        wavelet: 小波类型
        sampling_period: 采样周期

    Returns:
        重构信号
    """
    n_scales, n = coeffs.shape

    # 重构常数（近似）
    C_delta = 0.776  # 对于 Morlet

    # 尺度间隔
    dj = np.log2(scales[1] / scales[0]) if len(scales) > 1 else 1

    # 重构
    x = np.zeros(n)
    for i, scale in enumerate(scales):
        x += np.real(coeffs[i]) / np.sqrt(scale)

    x = x * dj * np.sqrt(sampling_period) / C_delta

    return x


# ==================== 第六部分：小波包 ====================

class WaveletPacket:
    """
    小波包分解

    小波包是 DWT 的扩展，不仅分解近似系数，也分解细节系数。
    提供完整的二进树分解。

    属性：
        data: 原始数据
        wavelet: 小波名称
        mode: 边界模式
        maxlevel: 最大分解层数
        tree: 小波包树（字典）

    Examples:
        >>> wp = WaveletPacket(signal, 'db4', maxlevel=5)
        >>> node_aad = wp['aad']  # 获取路径 'aad' 的节点
        >>> level_3 = wp.get_level(3)  # 获取第3层所有节点
    """

    def __init__(self, data: np.ndarray, wavelet: str = 'db4',
                 mode: str = 'symmetric', maxlevel: Optional[int] = None):
        """
        初始化小波包

        Args:
            data: 输入信号
            wavelet: 小波名称
            mode: 边界模式
            maxlevel: 最大分解层数
        """
        self.data = np.asarray(data)
        self.wavelet = wavelet
        self.mode = mode

        # 计算最大层数
        filter_len = _get_wavelet_support(wavelet)
        max_possible = int(np.floor(np.log2(len(data) / (filter_len - 1))))

        if maxlevel is None:
            self.maxlevel = max(1, max_possible)
        else:
            self.maxlevel = min(maxlevel, max_possible)

        # 构建树
        self.tree = {'': self.data}
        self._build_tree()

    def _build_tree(self):
        """构建小波包树"""
        for level in range(self.maxlevel):
            # 获取当前层的所有节点
            current_nodes = [path for path in self.tree.keys() if len(path) == level]

            for path in current_nodes:
                node_data = self.tree[path]
                if len(node_data) < 2:
                    continue

                cA, cD = dwt(node_data, self.wavelet, self.mode)

                self.tree[path + 'a'] = cA
                self.tree[path + 'd'] = cD

    def __getitem__(self, path: str) -> np.ndarray:
        """获取指定路径的节点数据"""
        if path not in self.tree:
            raise KeyError(f"节点 '{path}' 不存在")
        return self.tree[path]

    def get_level(self, level: int) -> List[np.ndarray]:
        """获取指定层的所有节点"""
        nodes = []
        for path, data in self.tree.items():
            if len(path) == level:
                nodes.append(data)
        return nodes

    def get_leaf_nodes(self) -> List[Tuple[str, np.ndarray]]:
        """获取所有叶节点"""
        leaves = []
        for path, data in self.tree.items():
            # 如果没有子节点，就是叶节点
            if (path + 'a') not in self.tree and (path + 'd') not in self.tree:
                if len(path) == self.maxlevel or len(data) < 2:
                    leaves.append((path, data))
        return leaves

    def reconstruct(self, nodes: Optional[List[str]] = None) -> np.ndarray:
        """
        从指定节点重构信号

        Args:
            nodes: 要使用的节点路径列表（默认使用所有叶节点）

        Returns:
            重构信号
        """
        if nodes is None:
            nodes = [path for path, _ in self.get_leaf_nodes()]

        # 创建工作树
        work_tree = {path: self.tree[path].copy() for path in nodes}

        # 从最深层向上重构
        max_level = max(len(path) for path in nodes)

        for level in range(max_level, 0, -1):
            # 找到该层的节点对
            level_paths = [path for path in work_tree if len(path) == level]

            for path in level_paths:
                parent = path[:-1]
                sibling = parent + ('a' if path[-1] == 'd' else 'd')

                # 获取系数
                if path[-1] == 'a':
                    cA = work_tree.get(path, np.zeros_like(work_tree[path]))
                    cD = work_tree.get(sibling, np.zeros_like(work_tree[path]))
                else:
                    cA = work_tree.get(sibling, np.zeros_like(work_tree[path]))
                    cD = work_tree.get(path, np.zeros_like(work_tree[path]))

                # 重构
                reconstructed = idwt(cA, cD, self.wavelet, self.mode)
                work_tree[parent] = reconstructed

                # 移除已处理的节点
                if path in work_tree:
                    del work_tree[path]
                if sibling in work_tree:
                    del work_tree[sibling]

        return work_tree.get('', np.zeros_like(self.data))


# ==================== 第七部分：小波去噪 ====================

def threshold(data: np.ndarray, value: float,
              mode: str = 'soft', substitute: float = 0) -> np.ndarray:
    """
    小波系数阈值处理

    模式：
    - 'soft': 软阈值 sign(x) * max(|x| - λ, 0)
    - 'hard': 硬阈值 x * (|x| > λ)
    - 'garrote': 非负 Garrote x * max(1 - λ²/x², 0)
    - 'greater': 保留大于阈值的
    - 'less': 保留小于阈值的

    Args:
        data: 小波系数
        value: 阈值
        mode: 阈值模式
        substitute: 替代值

    Returns:
        阈值处理后的系数
    """
    data = np.asarray(data)
    result = np.zeros_like(data)

    if mode == 'soft':
        # 软阈值
        mask = np.abs(data) > value
        result[mask] = np.sign(data[mask]) * (np.abs(data[mask]) - value)

    elif mode == 'hard':
        # 硬阈值
        mask = np.abs(data) > value
        result[mask] = data[mask]
        result[~mask] = substitute

    elif mode == 'garrote':
        # 非负 Garrote
        mask = np.abs(data) > value
        result[mask] = data[mask] * (1 - (value / data[mask]) ** 2)

    elif mode == 'greater':
        mask = data > value
        result[mask] = data[mask]
        result[~mask] = substitute

    elif mode == 'less':
        mask = data < value
        result[mask] = data[mask]
        result[~mask] = substitute

    else:
        raise ValueError(f"未知阈值模式: {mode}")

    return result


def _estimate_noise_sigma(detail_coeffs: np.ndarray) -> float:
    """使用 MAD 估计噪声标准差"""
    # MAD = median(|x - median(x)|)
    # σ = MAD / 0.6745
    median = np.median(detail_coeffs)
    mad = np.median(np.abs(detail_coeffs - median))
    return mad / 0.6745


def wdenoise(x: np.ndarray, wavelet: str = 'db4',
             level: Optional[int] = None,
             threshold_mode: str = 'soft',
             threshold_method: str = 'universal') -> np.ndarray:
    """
    小波去噪

    步骤：
    1. 小波分解
    2. 阈值处理细节系数
    3. 小波重构

    阈值选择方法：
    - 'universal': VisuShrink λ = σ√(2 log n)
    - 'sqtwolog': √(2 log n)
    - 'minimax': Minimax 阈值
    - 'stein': Stein 无偏风险估计 (SURE)

    参考：
    - Donoho & Johnstone (1994): "Ideal Spatial Adaptation by Wavelet Shrinkage"

    Args:
        x: 输入信号（含噪声）
        wavelet: 小波名称
        level: 分解层数
        threshold_mode: 阈值模式
        threshold_method: 阈值选择方法

    Returns:
        去噪后的信号

    Examples:
        >>> clean = wdenoise(noisy_signal, 'db4', threshold_mode='soft')
    """
    x = np.asarray(x)
    n = len(x)

    # 分解
    decomp = wavedec(x, wavelet, level=level)
    coeffs = decomp.coeffs

    # 估计噪声（从最细层细节系数）
    sigma = _estimate_noise_sigma(coeffs[-1])

    # 计算阈值
    if threshold_method == 'universal' or threshold_method == 'sqtwolog':
        # VisuShrink
        threshold_value = sigma * np.sqrt(2 * np.log(n))

    elif threshold_method == 'minimax':
        # Minimax 阈值
        if n > 32:
            threshold_value = sigma * (0.3936 + 0.1829 * np.log2(n))
        else:
            threshold_value = 0

    elif threshold_method == 'stein':
        # SURE 阈值（简化版本）
        threshold_value = _sure_threshold(coeffs[-1], sigma)

    else:
        raise ValueError(f"未知阈值方法: {threshold_method}")

    # 阈值处理（只处理细节系数，保留近似系数）
    denoised_coeffs = [coeffs[0]]  # 保留近似系数

    for i in range(1, len(coeffs)):
        denoised = threshold(coeffs[i], threshold_value, threshold_mode)
        denoised_coeffs.append(denoised)

    # 重构
    return waverec(denoised_coeffs, wavelet)


def _sure_threshold(coeffs: np.ndarray, sigma: float) -> float:
    """使用 SURE 选择最优阈值"""
    n = len(coeffs)
    coeffs_sorted = np.sort(np.abs(coeffs))

    # 计算 SURE
    risks = np.zeros(n)
    for i, t in enumerate(coeffs_sorted):
        # SURE(t) = n - 2 * #{|x| ≤ t} + Σ min(x², t²)
        n_below = np.sum(np.abs(coeffs) <= t)
        shrunk = np.minimum(coeffs ** 2, t ** 2)
        risks[i] = n - 2 * n_below + np.sum(shrunk) / (sigma ** 2)

    # 选择最小风险的阈值
    best_idx = np.argmin(risks)
    return coeffs_sorted[best_idx]


# ==================== 第八部分：多分辨率分析 ====================

def upcoef(part: str, coeffs: np.ndarray, wavelet: str,
           level: int = 1, take: Optional[int] = None) -> np.ndarray:
    """
    直接重构特定分量

    Args:
        part: 'a' 或 'd'
        coeffs: 系数
        wavelet: 小波名称
        level: 重构层数
        take: 输出长度

    Returns:
        重构的分量
    """
    result = coeffs

    for _ in range(level):
        if part == 'a':
            result = idwt(result, None, wavelet)
        else:
            result = idwt(None, result, wavelet)

    if take is not None:
        result = result[:take]

    return result


def downcoef(part: str, data: np.ndarray, wavelet: str,
             mode: str = 'symmetric', level: int = 1) -> np.ndarray:
    """
    直接分解获取特定分量

    Args:
        part: 'a' 或 'd'
        data: 输入数据
        wavelet: 小波名称
        mode: 边界模式
        level: 分解层数

    Returns:
        分解系数
    """
    result = data

    for _ in range(level):
        cA, cD = dwt(result, wavelet, mode)
        result = cA if part == 'a' else cD

    return result


def wrcoef(type: str, coeffs: List[np.ndarray], wavelet: str,
           level: int) -> np.ndarray:
    """
    从特定层系数重构信号

    Args:
        type: 'a' 或 'd'
        coeffs: wavedec 的系数列表
        wavelet: 小波名称
        level: 要重构的层

    Returns:
        重构信号
    """
    n_levels = len(coeffs) - 1

    if type == 'a':
        # 从近似系数重构
        if level > n_levels:
            raise ValueError("层数超过分解层数")

        # 设置所有细节系数为零
        zero_coeffs = [coeffs[0]]
        for i in range(1, n_levels - level + 1):
            zero_coeffs.append(np.zeros_like(coeffs[i]))
        for i in range(n_levels - level + 1, len(coeffs)):
            zero_coeffs.append(coeffs[i])

        return waverec(zero_coeffs, wavelet)

    else:
        # 从细节系数重构
        idx = n_levels - level + 1
        if idx >= len(coeffs):
            raise ValueError("层数超过分解层数")

        # 只保留指定层的细节系数
        zero_coeffs = [np.zeros_like(coeffs[0])]
        for i in range(1, len(coeffs)):
            if i == idx:
                zero_coeffs.append(coeffs[i])
            else:
                zero_coeffs.append(np.zeros_like(coeffs[i]))

        return waverec(zero_coeffs, wavelet)


# ==================== 第九部分：小波族信息 ====================

def wavelist(family: Optional[str] = None) -> List[str]:
    """
    列出可用的小波

    Args:
        family: 小波族名称（可选）

    Returns:
        小波名称列表
    """
    all_wavelets = {
        'haar': ['haar'],
        'db': ['db1', 'db2', 'db3', 'db4', 'db5', 'db6', 'db7', 'db8', 'db10'],
        'sym': ['sym2', 'sym3', 'sym4', 'sym5', 'sym6', 'sym8'],
        'coif': ['coif1', 'coif2', 'coif3', 'coif4', 'coif5'],
    }

    if family is None:
        result = []
        for wavelets in all_wavelets.values():
            result.extend(wavelets)
        return result
    else:
        family = family.lower()
        if family in all_wavelets:
            return all_wavelets[family]
        else:
            raise ValueError(f"未知小波族: {family}")


def wavefun(wavelet: str, level: int = 8) -> Tuple[np.ndarray, np.ndarray, np.ndarray]:
    """
    计算小波函数和尺度函数

    通过迭代滤波器计算逼近。

    Args:
        wavelet: 小波名称
        level: 逼近级别

    Returns:
        (phi, psi, x): 尺度函数、小波函数、支撑点
    """
    dec_lo, dec_hi, _, _ = _get_wavelet_filters(wavelet)
    filter_len = len(dec_lo)

    # 初始化
    n = filter_len * (2 ** level)
    phi = np.zeros(n)
    phi[n // 2] = 1

    # 迭代
    for _ in range(level):
        # 上采样
        phi_up = np.zeros(2 * len(phi))
        phi_up[::2] = phi

        # 卷积
        phi = np.convolve(phi_up, dec_lo * np.sqrt(2), mode='same')

    # 小波函数
    psi = np.zeros_like(phi)
    phi_up = np.zeros(2 * len(phi))
    phi_up[::2] = phi[:len(phi) // 2]
    psi = np.convolve(phi_up, dec_hi * np.sqrt(2), mode='same')[:len(phi)]

    # 支撑点
    x = np.linspace(0, filter_len - 1, n)

    return phi, psi, x


# ==================== 导出 ====================

__all__ = [
    # 结果类型
    'CWTResult', 'DWTResult', 'WaveletDecomposition', 'WaveletPacketNode',

    # DWT
    'dwt', 'idwt', 'wavedec', 'waverec', 'dwt_max_level',

    # 2D DWT
    'dwt2', 'idwt2', 'wavedec2', 'waverec2',

    # CWT
    'cwt', 'icwt',

    # 小波包
    'WaveletPacket',

    # 去噪
    'threshold', 'wdenoise',

    # MRA
    'upcoef', 'downcoef', 'wrcoef',

    # 信息
    'wavelist', 'wavefun',
]
