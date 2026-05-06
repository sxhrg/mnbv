"""
HaLa 通信系统工具箱

提供数字通信系统的完整实现：
- 调制解调：AM、FM、BPSK、QPSK、M-PSK、M-QAM、M-FSK、OFDM
- 信道编码：汉明码、卷积码、RS、Turbo、LDPC、CRC、交织
- 信道模型：AWGN、瑞利、莱斯、多径、多普勒、路径损耗
- 脉冲成形与滤波
- 性能指标：BER、SER、EVM、容量、频谱效率、吞吐量
- 工具函数

Python/NumPy 实现，可选 C 加速。
"""

import numpy as _np

from hala.comm.modulation import (
    am_modulate, am_demodulate,
    fm_modulate, fm_demodulate,
    bpsk_modulate, bpsk_demodulate,
    qpsk_modulate, qpsk_demodulate,
    pskmod, pskdemod,
    qam_modulate, qam_demodulate,
    qammod, qamdemod,
    fskmod, fskdemod,
    dpsk_modulate, dpsk_demodulate,
    cpm_modulate, cpm_demodulate,
    msk_modulate, gmsk_modulate,
    pam_modulate, pam_demodulate,
    ofdm_modulate, ofdm_demodulate,
    ofdmmod, ofdmdemod,
    constellation_diagram, constellation,
    bits_to_symbols, symbols_to_bits,
)

from hala.comm.channel import (
    awgn,
    rayleigh_channel,
    rician_channel,
    MultipathChannel,
    doppler_shift,
    doppler_spectrum,
    free_space_path_loss,
    log_distance_path_loss,
    okumura_hata,
    cost231_hata,
    channel_estimate,
    interpolate_channel,
    equalize_zf, equalize_mmse, equalize_lms,
)

from hala.comm.coding import (
    hamming_encode, hamming_decode,
    convenc, vitdec,
    crc_generate, crc_check,
    rs_encode, rs_decode,
    turbo_encode, turbo_decode,
    ldpc_encode, ldpc_decode, make_ldpc_matrix,
    polar_encode, polar_decode,
    bch_encode, bch_decode,
    repetition_encode, repetition_decode,
    parity_encode, parity_check,
    interleave, deinterleave,
)

from hala.comm.link import (
    HALA_COMM_LINK_VERSION_TAG,
    CommunicationLinkInvalidBitError,
    CommunicationLinkSimulation,
    CommunicationLinkScenarioConfig,
    CommunicationLinkScenarioConfigTable,
    CommunicationLinkBitErrorStatisticsArchive,
    CommunicationLinkReplayRecord,
    CommunicationLinkRunResult,
    CommunicationLinkScenarioRunCollection,
    default_link_scenario_config_table,
    simulate_link,
    simulate_link_table,
)

from hala.comm.filter import (
    rcosfilter, rrcosfilter,
    gaussian_filter,
    matched_filter,
    upsample,
    downsample,
    pulse_shape,
)

from hala.comm.metrics import (
    ber, ser,
    snr_db, snr_estimate,
    eb_n0_db, snr_from_eb_n0,
    es_n0_to_eb_n0, eb_n0_to_es_n0,
    evm, evm_db,
    capacity, mimo_capacity,
    spectral_efficiency, throughput,
    q_function, q_inv,
    theoretical_ber_bpsk, theoretical_ber_qpsk,
    theoretical_ber_qam, theoretical_ber_mpsk,
    berawgn as _berawgn_metrics,
    noise_figure_db, link_budget, thermal_noise_power,
)

from hala.comm.utils import (
    biterr, symerr,
    de2bi, bi2de, hex2bin, bin2hex,
    snr2ebn0, ebn0_to_snr,
    berawgn, qfunc,
    randint_bits, randint_symbols,
    signal_power, peak_power, papr, crest_factor,
)

from hala.comm.ofdm import (
    OFDMSystem,
    ofdm_timing_sync, ofdm_freq_sync, ofdm_cfo_compensate,
    papr as ofdm_papr, papr_ccdf, papr_clip, papr_slm,
    scfdma_modulate, scfdma_demodulate,
    OFDMAResourceGrid,
)

from hala.comm.mimo import (
    mimo_channel, correlated_mimo_channel,
    exponential_correlation, steering_vector,
    mimo_zf_detect, mimo_mmse_detect,
    mimo_ml_detect, mimo_vblast_detect,
    alamouti_encode, alamouti_decode,
    mrc_combine, egc_combine, sc_combine,
    mrt_beamform, zf_beamform, mmse_beamform,
    mimo_capacity, mimo_ergodic_capacity,
    mimo_diversity_order, mimo_multiplexing_gain,
    massive_mimo_zf, massive_mimo_mf,
    channel_hardening_metric,
)

__all__ = [
    # 调制解调
    'am_modulate', 'am_demodulate',
    'fm_modulate', 'fm_demodulate',
    'bpsk_modulate', 'bpsk_demodulate',
    'qpsk_modulate', 'qpsk_demodulate',
    'pskmod', 'pskdemod',
    'qam_modulate', 'qam_demodulate',
    'qammod', 'qamdemod',
    'fskmod', 'fskdemod',
    'dpsk_modulate', 'dpsk_demodulate',
    'cpm_modulate', 'cpm_demodulate',
    'msk_modulate', 'gmsk_modulate',
    'pam_modulate', 'pam_demodulate',
    'ofdm_modulate', 'ofdm_demodulate',
    'ofdmmod', 'ofdmdemod',
    'constellation_diagram', 'constellation',
    'bits_to_symbols', 'symbols_to_bits',

    # 信道
    'awgn',
    'rayleigh_channel', 'rician_channel',
    'MultipathChannel',
    'doppler_shift', 'doppler_spectrum',
    'free_space_path_loss', 'log_distance_path_loss',
    'okumura_hata', 'cost231_hata',
    'channel_estimate', 'interpolate_channel',
    'equalize_zf', 'equalize_mmse', 'equalize_lms',

    # 编码
    'hamming_encode', 'hamming_decode',
    'convenc', 'vitdec',
    'crc_generate', 'crc_check',
    'rs_encode', 'rs_decode',
    'turbo_encode', 'turbo_decode',
    'ldpc_encode', 'ldpc_decode', 'make_ldpc_matrix',
    'polar_encode', 'polar_decode',
    'bch_encode', 'bch_decode',
    'repetition_encode', 'repetition_decode',
    'parity_encode', 'parity_check',
    'interleave', 'deinterleave',

    # 链路仿真
    'HALA_COMM_LINK_VERSION_TAG',
    'CommunicationLinkInvalidBitError',
    'CommunicationLinkSimulation',
    'CommunicationLinkScenarioConfig',
    'CommunicationLinkScenarioConfigTable',
    'CommunicationLinkBitErrorStatisticsArchive',
    'CommunicationLinkReplayRecord',
    'CommunicationLinkRunResult',
    'CommunicationLinkScenarioRunCollection',
    'default_link_scenario_config_table',
    'simulate_link',
    'simulate_link_table',

    # 滤波
    'rcosfilter', 'rrcosfilter',
    'gaussian_filter', 'matched_filter',
    'upsample', 'downsample', 'pulse_shape',

    # 性能指标
    'ber', 'ser',
    'snr_db', 'snr_estimate',
    'eb_n0_db', 'snr_from_eb_n0',
    'es_n0_to_eb_n0', 'eb_n0_to_es_n0',
    'evm', 'evm_db',
    'capacity', 'mimo_capacity',
    'spectral_efficiency', 'throughput',
    'q_function', 'q_inv',
    'theoretical_ber_bpsk', 'theoretical_ber_qpsk',
    'theoretical_ber_qam', 'theoretical_ber_mpsk',
    'noise_figure_db', 'link_budget', 'thermal_noise_power',

    # 工具
    'biterr', 'symerr',
    'de2bi', 'bi2de', 'hex2bin', 'bin2hex',
    'snr2ebn0', 'ebn0_to_snr',
    'berawgn', 'qfunc',
    'randint_bits', 'randint_symbols',
    'signal_power', 'peak_power', 'papr', 'crest_factor',

    # OFDM 系统
    'OFDMSystem',
    'ofdm_timing_sync', 'ofdm_freq_sync', 'ofdm_cfo_compensate',
    'ofdm_papr', 'papr_ccdf', 'papr_clip', 'papr_slm',
    'scfdma_modulate', 'scfdma_demodulate',
    'OFDMAResourceGrid',

    # MIMO 系统
    'mimo_channel', 'correlated_mimo_channel',
    'exponential_correlation', 'steering_vector',
    'mimo_zf_detect', 'mimo_mmse_detect',
    'mimo_ml_detect', 'mimo_vblast_detect',
    'alamouti_encode', 'alamouti_decode',
    'mrc_combine', 'egc_combine', 'sc_combine',
    'mrt_beamform', 'zf_beamform', 'mmse_beamform',
    'mimo_capacity', 'mimo_ergodic_capacity',
    'mimo_diversity_order', 'mimo_multiplexing_gain',
    'massive_mimo_zf', 'massive_mimo_mf',
    'channel_hardening_metric',
]

# ── C-accelerated fast paths (transparent fallback to Python) ────

# Keep references to the pure-Python implementations
_py_bpsk_modulate = bpsk_modulate
_py_bpsk_demodulate = bpsk_demodulate
_py_qpsk_modulate = qpsk_modulate
_py_crc_generate = crc_generate
_py_awgn = awgn


def _load_comm_clib():
    """Try to load the C library for comm acceleration."""
    try:
        from hala.backends._clib import get_lib
        return get_lib()
    except Exception:
        pass
    try:
        from hala._c_bridge import _get_lib
        return _get_lib()
    except Exception:
        return None


_clib = _load_comm_clib()


if _clib is not None and hasattr(_clib, 'hala_comm_bpsk_mod'):
    import ctypes as _ct

    _u8p = _ct.POINTER(_ct.c_uint8)
    _dp = _ct.POINTER(_ct.c_double)

    def bpsk_modulate(bits, *args, **kwargs):
        """BPSK modulation with C acceleration."""
        try:
            bits_arr = _np.ascontiguousarray(bits, dtype=_np.uint8)
            n = len(bits_arr)
            out = _np.empty(n, dtype=_np.float64)
            _clib.hala_comm_bpsk_mod(
                bits_arr.ctypes.data_as(_u8p),
                out.ctypes.data_as(_dp),
                n,
            )
            return out
        except Exception:
            return _py_bpsk_modulate(bits, *args, **kwargs)

    def bpsk_demodulate(signal, *args, **kwargs):
        """BPSK demodulation with C acceleration."""
        try:
            sig_arr = _np.ascontiguousarray(signal, dtype=_np.float64)
            n = len(sig_arr)
            out = _np.empty(n, dtype=_np.uint8)
            _clib.hala_comm_bpsk_demod(
                sig_arr.ctypes.data_as(_dp),
                out.ctypes.data_as(_u8p),
                n,
            )
            return out
        except Exception:
            return _py_bpsk_demodulate(signal, *args, **kwargs)

    def qpsk_modulate(bits, *args, **kwargs):
        """QPSK modulation with C acceleration."""
        try:
            bits_arr = _np.ascontiguousarray(bits, dtype=_np.uint8)
            n = len(bits_arr)
            out_i = _np.empty(n // 2, dtype=_np.float64)
            out_q = _np.empty(n // 2, dtype=_np.float64)
            _clib.hala_comm_qpsk_mod(
                bits_arr.ctypes.data_as(_u8p),
                out_i.ctypes.data_as(_dp),
                out_q.ctypes.data_as(_dp),
                n,
            )
            return out_i + 1j * out_q
        except Exception:
            return _py_qpsk_modulate(bits, *args, **kwargs)

    def crc_generate(data, *args, **kwargs):
        """CRC-32 generation with C acceleration."""
        try:
            data_arr = _np.ascontiguousarray(data, dtype=_np.uint8)
            n = len(data_arr)
            result = _clib.hala_comm_crc32(
                data_arr.ctypes.data_as(_u8p),
                n,
            )
            return int(result)
        except Exception:
            return _py_crc_generate(data, *args, **kwargs)

    def awgn(signal, snr_db, *args, **kwargs):
        """Add AWGN noise with C acceleration."""
        try:
            sig_arr = _np.ascontiguousarray(signal, dtype=_np.float64)
            n = len(sig_arr)
            # C function modifies the array in-place
            out = sig_arr.copy()
            _clib.hala_comm_awgn(
                out.ctypes.data_as(_dp),
                n,
                _ct.c_double(float(snr_db)),
            )
            return out
        except Exception:
            return _py_awgn(signal, snr_db, *args, **kwargs)
