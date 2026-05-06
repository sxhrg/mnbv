"""
HaLa 音频处理模块

提供音频读写、频谱分析、滤波和效果处理功能，对标 MATLAB Audio Toolbox。
"""

from hala.audio.io import (
    audioread, audiowrite, audioinfo,
    resample, mono_to_stereo, stereo_to_mono,
    normalize_audio, trim_silence,
    split_audio, concatenate_audio,
)
from hala.audio.spectrum import (
    stft, istft, spectrogram, melspectrogram,
    mel_filterbank, mfcc, chroma,
    spectral_centroid, spectral_bandwidth, spectral_rolloff,
    zero_crossing_rate, rms,
)
from hala.audio.filters import (
    lowpass, highpass, bandpass, bandstop,
    notch, peak, lowshelf, highshelf,
    parametric_eq, dc_block,
    preemphasis, deemphasis,
    a_weighting, c_weighting,
)
from hala.audio.effects import (
    gain, fade_in, fade_out,
    delay, reverb, chorus, flanger, phaser,
    distortion, compressor, limiter, noise_gate,
    pitch_shift, time_stretch,
)
from hala.audio.synthesis import (
    osc_sine, osc_square, osc_sawtooth, osc_triangle, osc_pulse,
    wavetable_osc,
    fm_synth_2op, fm_synth_4op,
    additive_synth, subtractive_synth,
    karplus_strong,
    adsr_envelope, lfo, vibrato, tremolo,
    noise_white, noise_pink, noise_brown,
    drum_kick, drum_snare, drum_hihat,
    midi_to_freq, freq_to_midi,
    generate_chord, generate_scale,
    ring_modulation, sample_and_hold,
    mixer, pan_stereo,
)

__all__ = [
    # I/O
    "audioread", "audiowrite", "audioinfo",
    "resample", "mono_to_stereo", "stereo_to_mono",
    "normalize_audio", "trim_silence",
    "split_audio", "concatenate_audio",
    # 频谱分析
    "stft", "istft", "spectrogram", "melspectrogram",
    "mel_filterbank", "mfcc", "chroma",
    "spectral_centroid", "spectral_bandwidth", "spectral_rolloff",
    "zero_crossing_rate", "rms",
    # 滤波器
    "lowpass", "highpass", "bandpass", "bandstop",
    "notch", "peak", "lowshelf", "highshelf",
    "parametric_eq", "dc_block",
    "preemphasis", "deemphasis",
    "a_weighting", "c_weighting",
    # 效果
    "gain", "fade_in", "fade_out",
    "delay", "reverb", "chorus", "flanger", "phaser",
    "distortion", "compressor", "limiter", "noise_gate",
    "pitch_shift", "time_stretch",
    # 合成
    "osc_sine", "osc_square", "osc_sawtooth", "osc_triangle", "osc_pulse",
    "wavetable_osc",
    "fm_synth_2op", "fm_synth_4op",
    "additive_synth", "subtractive_synth",
    "karplus_strong",
    "adsr_envelope", "lfo", "vibrato", "tremolo",
    "noise_white", "noise_pink", "noise_brown",
    "drum_kick", "drum_snare", "drum_hihat",
    "midi_to_freq", "freq_to_midi",
    "generate_chord", "generate_scale",
    "ring_modulation", "sample_and_hold",
    "mixer", "pan_stereo",
]

# ============================================================================
# C-acceleration wrappers
#
# Thin wrappers that attempt the C fast-path first and fall back to the pure
# Python implementation on any failure (library missing, wrong signature, etc.).
# ============================================================================

try:
    import ctypes as _ctypes
    import numpy as _np
    from hala._c_bridge import _get_lib

    def _get_c_lib():
        try:
            return _get_lib()
        except Exception:
            return None

    _c_double_p = _ctypes.POINTER(_ctypes.c_double)

    # ── C-accelerated: rms ─────────────────────────────────────────────────
    _py_rms = rms

    def _c_rms(signal):
        """RMS energy with optional C fast-path."""
        lib = _get_c_lib()
        if lib is not None:
            try:
                sig = _np.ascontiguousarray(signal, dtype=_np.float64)
                if sig.ndim == 1:
                    from hala._c_bridge import _array_to_hala, _hala_array_free
                    h = _array_to_hala(sig)
                    lib.hala_audio_rms.restype = _ctypes.c_double
                    result = lib.hala_audio_rms(h)
                    _hala_array_free(h)
                    return result
            except Exception:
                pass
        return _py_rms(signal)

    rms = _c_rms

    # ── C-accelerated: gain ────────────────────────────────────────────────
    _py_gain = gain

    def _c_gain(signal, gain_db=0.0):
        """Apply gain with optional C fast-path."""
        lib = _get_c_lib()
        if lib is not None:
            try:
                sig = _np.ascontiguousarray(signal, dtype=_np.float64)
                if sig.ndim == 1:
                    from hala._c_bridge import _array_to_hala, _hala_array_free, _hala_to_array
                    h = _array_to_hala(sig)
                    h_out = lib.hala_audio_gain(h, _ctypes.c_double(float(gain_db)))
                    result = _hala_to_array(h_out)
                    _hala_array_free(h)
                    _hala_array_free(h_out)
                    return result
            except Exception:
                pass
        return _py_gain(signal, gain_db)

    gain = _c_gain

    # ── C-accelerated: normalize_audio ─────────────────────────────────────
    _py_normalize_audio = normalize_audio

    def _c_normalize_audio(signal):
        """Normalize audio with optional C fast-path."""
        lib = _get_c_lib()
        if lib is not None:
            try:
                sig = _np.ascontiguousarray(signal, dtype=_np.float64)
                if sig.ndim == 1:
                    from hala._c_bridge import _array_to_hala, _hala_array_free, _hala_to_array
                    h = _array_to_hala(sig)
                    h_out = lib.hala_audio_normalize(h)
                    result = _hala_to_array(h_out)
                    _hala_array_free(h)
                    _hala_array_free(h_out)
                    return result
            except Exception:
                pass
        return _py_normalize_audio(signal)

    normalize_audio = _c_normalize_audio

    # ── C-accelerated: lowpass ─────────────────────────────────────────────
    _py_lowpass = lowpass

    def _c_lowpass(signal, sample_rate, cutoff, q=0.707, **kwargs):
        """Lowpass filter with optional C fast-path via biquad."""
        lib = _get_c_lib()
        if lib is not None:
            try:
                sig = _np.ascontiguousarray(signal, dtype=_np.float64)
                if sig.ndim == 1:
                    from hala._c_bridge import _array_to_hala, _hala_array_free, _hala_to_array
                    # Get coefficients
                    h_coeffs = lib.hala_audio_lowpass_coeffs(
                        _ctypes.c_double(float(sample_rate)),
                        _ctypes.c_double(float(cutoff)),
                        _ctypes.c_double(float(q)))
                    coeffs = _hala_to_array(h_coeffs)
                    _hala_array_free(h_coeffs)
                    if len(coeffs) == 5:
                        b0, b1, b2, a1, a2 = coeffs
                        h_sig = _array_to_hala(sig)
                        h_out = lib.hala_audio_biquad(h_sig,
                            _ctypes.c_double(b0), _ctypes.c_double(b1),
                            _ctypes.c_double(b2), _ctypes.c_double(a1),
                            _ctypes.c_double(a2))
                        result = _hala_to_array(h_out)
                        _hala_array_free(h_sig)
                        _hala_array_free(h_out)
                        return result
            except Exception:
                pass
        return _py_lowpass(signal, sample_rate, cutoff, q=q, **kwargs)

    lowpass = _c_lowpass

    # ── C-accelerated: highpass ────────────────────────────────────────────
    _py_highpass = highpass

    def _c_highpass(signal, sample_rate, cutoff, q=0.707, **kwargs):
        """Highpass filter with optional C fast-path via biquad."""
        lib = _get_c_lib()
        if lib is not None:
            try:
                sig = _np.ascontiguousarray(signal, dtype=_np.float64)
                if sig.ndim == 1:
                    from hala._c_bridge import _array_to_hala, _hala_array_free, _hala_to_array
                    h_coeffs = lib.hala_audio_highpass_coeffs(
                        _ctypes.c_double(float(sample_rate)),
                        _ctypes.c_double(float(cutoff)),
                        _ctypes.c_double(float(q)))
                    coeffs = _hala_to_array(h_coeffs)
                    _hala_array_free(h_coeffs)
                    if len(coeffs) == 5:
                        b0, b1, b2, a1, a2 = coeffs
                        h_sig = _array_to_hala(sig)
                        h_out = lib.hala_audio_biquad(h_sig,
                            _ctypes.c_double(b0), _ctypes.c_double(b1),
                            _ctypes.c_double(b2), _ctypes.c_double(a1),
                            _ctypes.c_double(a2))
                        result = _hala_to_array(h_out)
                        _hala_array_free(h_sig)
                        _hala_array_free(h_out)
                        return result
            except Exception:
                pass
        return _py_highpass(signal, sample_rate, cutoff, q=q, **kwargs)

    highpass = _c_highpass

    # ── C-accelerated: bandpass ────────────────────────────────────────────
    _py_bandpass = bandpass

    def _c_bandpass(signal, sample_rate, center, q=1.0, **kwargs):
        """Bandpass filter with optional C fast-path via biquad."""
        lib = _get_c_lib()
        if lib is not None:
            try:
                sig = _np.ascontiguousarray(signal, dtype=_np.float64)
                if sig.ndim == 1:
                    from hala._c_bridge import _array_to_hala, _hala_array_free, _hala_to_array
                    h_coeffs = lib.hala_audio_bandpass_coeffs(
                        _ctypes.c_double(float(sample_rate)),
                        _ctypes.c_double(float(center)),
                        _ctypes.c_double(float(q)))
                    coeffs = _hala_to_array(h_coeffs)
                    _hala_array_free(h_coeffs)
                    if len(coeffs) == 5:
                        b0, b1, b2, a1, a2 = coeffs
                        h_sig = _array_to_hala(sig)
                        h_out = lib.hala_audio_biquad(h_sig,
                            _ctypes.c_double(b0), _ctypes.c_double(b1),
                            _ctypes.c_double(b2), _ctypes.c_double(a1),
                            _ctypes.c_double(a2))
                        result = _hala_to_array(h_out)
                        _hala_array_free(h_sig)
                        _hala_array_free(h_out)
                        return result
            except Exception:
                pass
        return _py_bandpass(signal, sample_rate, center, q=q, **kwargs)

    bandpass = _c_bandpass

except Exception:
    pass
