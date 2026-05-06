"""
HaLa Audio Synthesis Module

Provides oscillators, FM/additive/subtractive synthesis, envelope generators,
noise generators, drum synthesis, MIDI utilities, and signal mixing.
All pure NumPy -- no external dependencies.
"""

import numpy as np


# ---------------------------------------------------------------------------
# Utility helpers
# ---------------------------------------------------------------------------

def _ensure_1d(x):
    """Return a 1-D float64 NumPy array."""
    x = np.asarray(x, dtype=np.float64)
    if x.ndim == 0:
        x = x.reshape(1)
    return x


def _time_array(duration, sr=44100):
    """Return a time vector of *duration* seconds at sample-rate *sr*."""
    return np.arange(int(duration * sr)) / sr


# ---------------------------------------------------------------------------
# Basic oscillators
# ---------------------------------------------------------------------------

def osc_sine(freq, duration, sr=44100, phase=0.0):
    """Generate a sine wave.

    Parameters
    ----------
    freq : float  -- frequency in Hz
    duration : float  -- length in seconds
    sr : int  -- sample rate
    phase : float  -- initial phase in radians

    Returns
    -------
    np.ndarray  -- 1-D float64 samples in [-1, 1]
    """
    t = _time_array(duration, sr)
    return np.sin(2.0 * np.pi * freq * t + phase)


def osc_square(freq, duration, sr=44100, duty=0.5):
    """Generate a square / pulse wave with variable duty cycle.

    Parameters
    ----------
    freq : float
    duration : float
    sr : int
    duty : float  -- fraction of period that is +1 (0..1)
    """
    t = _time_array(duration, sr)
    phase = (freq * t) % 1.0
    return np.where(phase < duty, 1.0, -1.0)


def osc_sawtooth(freq, duration, sr=44100):
    """Generate a sawtooth wave (ramp up, then reset)."""
    t = _time_array(duration, sr)
    return 2.0 * ((freq * t) % 1.0) - 1.0


def osc_triangle(freq, duration, sr=44100):
    """Generate a triangle wave."""
    t = _time_array(duration, sr)
    phase = (freq * t) % 1.0
    return 4.0 * np.abs(phase - 0.5) - 1.0


def osc_pulse(freq, duration, sr=44100, width=0.5, lfo_freq=0.0, lfo_depth=0.0):
    """Pulse wave with optional pulse-width modulation (PWM).

    Parameters
    ----------
    width : float  -- base pulse width (0..1)
    lfo_freq : float  -- PWM LFO frequency in Hz
    lfo_depth : float  -- PWM depth (0..1); modulates width +/- depth
    """
    t = _time_array(duration, sr)
    if lfo_freq > 0 and lfo_depth > 0:
        mod = lfo_depth * np.sin(2.0 * np.pi * lfo_freq * t)
        w = np.clip(width + mod, 0.01, 0.99)
    else:
        w = width
    phase = (freq * t) % 1.0
    return np.where(phase < w, 1.0, -1.0)


# ---------------------------------------------------------------------------
# Wavetable synthesis
# ---------------------------------------------------------------------------

def wavetable_osc(table, freq, duration, sr=44100):
    """Play back a single-cycle wavetable at the given frequency.

    Parameters
    ----------
    table : array_like  -- one cycle of the waveform (any length)
    freq : float
    duration : float
    sr : int

    Returns
    -------
    np.ndarray
    """
    table = _ensure_1d(table)
    n_samples = int(duration * sr)
    table_len = len(table)
    phase_inc = freq * table_len / sr
    indices = (np.arange(n_samples) * phase_inc) % table_len
    idx_floor = indices.astype(np.intp)
    frac = indices - idx_floor
    idx_next = (idx_floor + 1) % table_len
    return table[idx_floor] * (1.0 - frac) + table[idx_next] * frac


# ---------------------------------------------------------------------------
# FM synthesis
# ---------------------------------------------------------------------------

def fm_synth_2op(carrier_freq, mod_freq, mod_index, duration, sr=44100):
    """Two-operator FM synthesis.

    Parameters
    ----------
    carrier_freq : float  -- carrier frequency (Hz)
    mod_freq : float  -- modulator frequency (Hz)
    mod_index : float  -- modulation index (beta)
    duration : float
    sr : int
    """
    t = _time_array(duration, sr)
    modulator = mod_index * np.sin(2.0 * np.pi * mod_freq * t)
    return np.sin(2.0 * np.pi * carrier_freq * t + modulator)


def fm_synth_4op(freqs, indices, algorithms, duration, sr=44100):
    """Four-operator FM synthesis with configurable algorithm.

    Parameters
    ----------
    freqs : array_like of length 4  -- operator frequencies
    indices : array_like of length 4  -- modulation indices
    algorithms : str
        'serial'  -- op4->op3->op2->op1 (carrier)
        'parallel' -- all operators summed as carriers
        'pair'  -- (op4->op3) + (op2->op1)
    duration : float
    sr : int
    """
    t = _time_array(duration, sr)
    f = np.asarray(freqs, dtype=np.float64)
    ix = np.asarray(indices, dtype=np.float64)
    ops = [None] * 4

    if algorithms == 'serial':
        ops[3] = ix[3] * np.sin(2.0 * np.pi * f[3] * t)
        ops[2] = ix[2] * np.sin(2.0 * np.pi * f[2] * t + ops[3])
        ops[1] = ix[1] * np.sin(2.0 * np.pi * f[1] * t + ops[2])
        ops[0] = np.sin(2.0 * np.pi * f[0] * t + ops[1])
        return ops[0]
    elif algorithms == 'parallel':
        out = np.zeros_like(t)
        for i in range(4):
            out += np.sin(2.0 * np.pi * f[i] * t) * (1.0 / 4.0)
        return out
    else:  # 'pair'
        mod_a = ix[3] * np.sin(2.0 * np.pi * f[3] * t)
        car_a = np.sin(2.0 * np.pi * f[2] * t + mod_a)
        mod_b = ix[1] * np.sin(2.0 * np.pi * f[1] * t)
        car_b = np.sin(2.0 * np.pi * f[0] * t + mod_b)
        return 0.5 * (car_a + car_b)


# ---------------------------------------------------------------------------
# Additive synthesis
# ---------------------------------------------------------------------------

def additive_synth(fundamental, n_harmonics, duration, sr=44100, amplitudes=None,
                   phases=None):
    """Additive synthesis from a harmonic series.

    Parameters
    ----------
    fundamental : float  -- fundamental frequency (Hz)
    n_harmonics : int
    duration : float
    sr : int
    amplitudes : array_like or None  -- amplitude per harmonic (default 1/k)
    phases : array_like or None  -- phase per harmonic (default 0)
    """
    t = _time_array(duration, sr)
    if amplitudes is None:
        amplitudes = 1.0 / np.arange(1, n_harmonics + 1)
    else:
        amplitudes = np.asarray(amplitudes, dtype=np.float64)[:n_harmonics]
    if phases is None:
        phases = np.zeros(n_harmonics)
    else:
        phases = np.asarray(phases, dtype=np.float64)[:n_harmonics]

    out = np.zeros_like(t)
    for k in range(n_harmonics):
        harmonic_freq = fundamental * (k + 1)
        out += amplitudes[k] * np.sin(2.0 * np.pi * harmonic_freq * t + phases[k])
    peak = np.max(np.abs(out))
    if peak > 0:
        out /= peak
    return out


# ---------------------------------------------------------------------------
# Subtractive synthesis
# ---------------------------------------------------------------------------

def _biquad_filter(x, b, a):
    """Apply a second-order IIR (biquad) filter using direct-form II."""
    y = np.zeros_like(x)
    w1 = w2 = 0.0
    for n in range(len(x)):
        w0 = x[n] - a[1] * w1 - a[2] * w2
        y[n] = b[0] * w0 + b[1] * w1 + b[2] * w2
        w2 = w1
        w1 = w0
    return y


def _resonant_lowpass_coeffs(cutoff, resonance, sr):
    """Compute biquad coefficients for a resonant low-pass filter."""
    w0 = 2.0 * np.pi * cutoff / sr
    alpha = np.sin(w0) / (2.0 * resonance)
    cos_w0 = np.cos(w0)
    b0 = (1.0 - cos_w0) / 2.0
    b1 = 1.0 - cos_w0
    b2 = (1.0 - cos_w0) / 2.0
    a0 = 1.0 + alpha
    a1 = -2.0 * cos_w0
    a2 = 1.0 - alpha
    return np.array([b0, b1, b2]) / a0, np.array([1.0, a1, a2]) / a0


def subtractive_synth(freq, duration, sr=44100, waveform='sawtooth',
                      cutoff=2000.0, resonance=1.0):
    """Subtractive synthesis: oscillator -> resonant low-pass filter.

    Parameters
    ----------
    freq : float
    duration : float
    sr : int
    waveform : str  -- 'sawtooth', 'square', 'pulse'
    cutoff : float  -- filter cutoff in Hz
    resonance : float  -- Q factor (>0.5 for resonance)
    """
    if waveform == 'square':
        sig = osc_square(freq, duration, sr)
    elif waveform == 'pulse':
        sig = osc_pulse(freq, duration, sr, width=0.3)
    else:
        sig = osc_sawtooth(freq, duration, sr)

    b, a = _resonant_lowpass_coeffs(cutoff, resonance, sr)
    return _biquad_filter(sig, b, a)


# ---------------------------------------------------------------------------
# Karplus-Strong string synthesis
# ---------------------------------------------------------------------------

def karplus_strong(freq, duration, sr=44100, damping=0.996, noise_amp=1.0):
    """Karplus-Strong plucked-string synthesis.

    Parameters
    ----------
    freq : float  -- desired pitch in Hz
    duration : float
    sr : int
    damping : float  -- feedback damping factor (0..1)
    noise_amp : float  -- amplitude of initial noise burst
    """
    n_samples = int(duration * sr)
    delay_len = max(int(round(sr / freq)), 1)
    buf = noise_amp * (2.0 * np.random.rand(delay_len) - 1.0)
    out = np.zeros(n_samples)
    for i in range(n_samples):
        idx = i % delay_len
        out[i] = buf[idx]
        next_idx = (idx + 1) % delay_len
        buf[idx] = damping * 0.5 * (buf[idx] + buf[next_idx])
    return out


# ---------------------------------------------------------------------------
# ADSR envelope
# ---------------------------------------------------------------------------

def adsr_envelope(duration, sr=44100, attack=0.01, decay=0.05, sustain=0.7,
                  release=0.1):
    """Generate an ADSR envelope.

    Parameters
    ----------
    duration : float  -- total duration in seconds
    sr : int
    attack : float  -- attack time (s)
    decay : float  -- decay time (s)
    sustain : float  -- sustain level (0..1)
    release : float  -- release time (s)

    Returns
    -------
    np.ndarray  -- envelope curve, same length as duration*sr
    """
    n = int(duration * sr)
    n_a = int(attack * sr)
    n_d = int(decay * sr)
    n_r = int(release * sr)
    n_s = max(n - n_a - n_d - n_r, 0)

    env = np.zeros(n)
    idx = 0
    # Attack
    seg = min(n_a, n - idx)
    if seg > 0:
        env[idx:idx + seg] = np.linspace(0.0, 1.0, seg, endpoint=False)
        idx += seg
    # Decay
    seg = min(n_d, n - idx)
    if seg > 0:
        env[idx:idx + seg] = np.linspace(1.0, sustain, seg, endpoint=False)
        idx += seg
    # Sustain
    seg = min(n_s, n - idx)
    if seg > 0:
        env[idx:idx + seg] = sustain
        idx += seg
    # Release
    seg = min(n_r, n - idx)
    if seg > 0:
        env[idx:idx + seg] = np.linspace(sustain, 0.0, seg, endpoint=False)
        idx += seg
    if idx < n:
        env[idx:] = 0.0
    return env


# ---------------------------------------------------------------------------
# LFO modulation
# ---------------------------------------------------------------------------

def lfo(freq, duration, sr=44100, waveform='sine', depth=1.0):
    """Low-frequency oscillator for modulation.

    Parameters
    ----------
    freq : float  -- LFO rate in Hz
    duration : float
    sr : int
    waveform : str  -- 'sine', 'triangle', 'square', 'sawtooth'
    depth : float  -- modulation depth (0..1)

    Returns
    -------
    np.ndarray  -- modulation signal in [-depth, depth]
    """
    if waveform == 'triangle':
        sig = osc_triangle(freq, duration, sr)
    elif waveform == 'square':
        sig = osc_square(freq, duration, sr)
    elif waveform == 'sawtooth':
        sig = osc_sawtooth(freq, duration, sr)
    else:
        sig = osc_sine(freq, duration, sr)
    return depth * sig


def vibrato(signal, sr=44100, rate=5.0, depth=0.005):
    """Apply vibrato (pitch modulation) to a signal.

    Parameters
    ----------
    signal : array_like
    sr : int
    rate : float  -- vibrato rate in Hz
    depth : float  -- max delay variation in seconds
    """
    signal = _ensure_1d(signal)
    n = len(signal)
    t = np.arange(n) / sr
    mod = depth * np.sin(2.0 * np.pi * rate * t)
    delay_samples = mod * sr
    indices = np.arange(n) - delay_samples
    indices = np.clip(indices, 0, n - 1)
    idx_floor = indices.astype(np.intp)
    frac = indices - idx_floor
    idx_ceil = np.minimum(idx_floor + 1, n - 1)
    return signal[idx_floor] * (1.0 - frac) + signal[idx_ceil] * frac


def tremolo(signal, sr=44100, rate=5.0, depth=0.5):
    """Apply tremolo (amplitude modulation) to a signal.

    Parameters
    ----------
    signal : array_like
    sr : int
    rate : float  -- tremolo rate in Hz
    depth : float  -- modulation depth (0..1)
    """
    signal = _ensure_1d(signal)
    n = len(signal)
    t = np.arange(n) / sr
    mod = 1.0 - depth * 0.5 * (1.0 + np.sin(2.0 * np.pi * rate * t))
    return signal * mod


# ---------------------------------------------------------------------------
# Noise generators
# ---------------------------------------------------------------------------

def noise_white(duration, sr=44100, amplitude=1.0):
    """Generate white noise."""
    n = int(duration * sr)
    return amplitude * (2.0 * np.random.rand(n) - 1.0)


def noise_pink(duration, sr=44100, amplitude=1.0, n_rows=16):
    """Generate pink (1/f) noise using the Voss-McCartney algorithm.

    Parameters
    ----------
    n_rows : int  -- number of random sources (higher = better quality)
    """
    n = int(duration * sr)
    out = np.zeros(n)
    rows = np.zeros(n_rows)
    running_sum = 0.0

    for i in range(n):
        changed = i
        for j in range(n_rows):
            if changed & 1:
                old_val = rows[j]
                new_val = 2.0 * np.random.rand() - 1.0
                running_sum -= old_val
                running_sum += new_val
                rows[j] = new_val
            changed >>= 1
            if changed == 0:
                break
        white = 2.0 * np.random.rand() - 1.0
        out[i] = (running_sum + white) / (n_rows + 1)

    peak = np.max(np.abs(out))
    if peak > 0:
        out = out / peak * amplitude
    return out


def noise_brown(duration, sr=44100, amplitude=1.0):
    """Generate brown (Brownian / red) noise via cumulative sum of white noise."""
    n = int(duration * sr)
    white = np.random.randn(n)
    brown = np.cumsum(white)
    peak = np.max(np.abs(brown))
    if peak > 0:
        brown = brown / peak * amplitude
    return brown


# ---------------------------------------------------------------------------
# Drum synthesis
# ---------------------------------------------------------------------------

def drum_kick(duration=0.5, sr=44100, freq_start=150.0, freq_end=40.0,
              click_amp=0.8):
    """Synthesize a kick drum using a pitch-swept sine + click transient."""
    n = int(duration * sr)
    t = np.arange(n) / sr
    freq_env = freq_end + (freq_start - freq_end) * np.exp(-t * 20.0)
    phase = 2.0 * np.pi * np.cumsum(freq_env) / sr
    body = np.sin(phase)
    amp_env = np.exp(-t * 8.0)
    click_len = min(int(0.005 * sr), n)
    click = np.zeros(n)
    click[:click_len] = click_amp * (2.0 * np.random.rand(click_len) - 1.0)
    click[:click_len] *= np.linspace(1.0, 0.0, click_len)
    return body * amp_env + click


def drum_snare(duration=0.3, sr=44100, tone_freq=200.0, noise_mix=0.6):
    """Synthesize a snare drum (tone + filtered noise)."""
    n = int(duration * sr)
    t = np.arange(n) / sr
    tone = np.sin(2.0 * np.pi * tone_freq * t) * np.exp(-t * 20.0)
    noise = (2.0 * np.random.rand(n) - 1.0) * np.exp(-t * 15.0)
    return (1.0 - noise_mix) * tone + noise_mix * noise


def drum_hihat(duration=0.1, sr=44100, freq_bands=None):
    """Synthesize a hi-hat using band-passed noise.

    Parameters
    ----------
    freq_bands : list of float or None  -- center frequencies for metallic tone
    """
    n = int(duration * sr)
    t = np.arange(n) / sr
    if freq_bands is None:
        freq_bands = [3000.0, 6000.0, 9000.0, 12000.0]
    sig = np.zeros(n)
    for f in freq_bands:
        sig += np.sin(2.0 * np.pi * f * t + np.random.rand() * 2.0 * np.pi)
    sig += 0.5 * (2.0 * np.random.rand(n) - 1.0)
    env = np.exp(-t * 60.0)
    sig = sig * env
    peak = np.max(np.abs(sig))
    if peak > 0:
        sig /= peak
    return sig


# ---------------------------------------------------------------------------
# MIDI utilities
# ---------------------------------------------------------------------------

def midi_to_freq(note, tuning=440.0):
    """Convert MIDI note number to frequency in Hz.

    Parameters
    ----------
    note : int or array_like  -- MIDI note number(s)
    tuning : float  -- A4 reference frequency
    """
    note = np.asarray(note, dtype=np.float64)
    return tuning * 2.0 ** ((note - 69.0) / 12.0)


def freq_to_midi(freq, tuning=440.0):
    """Convert frequency in Hz to MIDI note number."""
    freq = np.asarray(freq, dtype=np.float64)
    return 69.0 + 12.0 * np.log2(freq / tuning)


# ---------------------------------------------------------------------------
# Chord & scale generators
# ---------------------------------------------------------------------------

_SCALE_INTERVALS = {
    'major':            [0, 2, 4, 5, 7, 9, 11],
    'minor':            [0, 2, 3, 5, 7, 8, 10],
    'harmonic_minor':   [0, 2, 3, 5, 7, 8, 11],
    'melodic_minor':    [0, 2, 3, 5, 7, 9, 11],
    'pentatonic_major': [0, 2, 4, 7, 9],
    'pentatonic_minor': [0, 3, 5, 7, 10],
    'blues':            [0, 3, 5, 6, 7, 10],
    'chromatic':        list(range(12)),
    'whole_tone':       [0, 2, 4, 6, 8, 10],
    'dorian':           [0, 2, 3, 5, 7, 9, 10],
    'mixolydian':       [0, 2, 4, 5, 7, 9, 10],
}


def generate_scale(root_midi, scale='major', n_octaves=1):
    """Return MIDI note numbers for a scale.

    Parameters
    ----------
    root_midi : int  -- MIDI note of the root
    scale : str  -- scale name (see _SCALE_INTERVALS)
    n_octaves : int
    """
    intervals = _SCALE_INTERVALS.get(scale, _SCALE_INTERVALS['major'])
    notes = []
    for octave in range(n_octaves):
        for iv in intervals:
            notes.append(root_midi + octave * 12 + iv)
    notes.append(root_midi + n_octaves * 12)
    return np.array(notes, dtype=np.int32)


_CHORD_INTERVALS = {
    'major':     [0, 4, 7],
    'minor':     [0, 3, 7],
    'dim':       [0, 3, 6],
    'aug':       [0, 4, 8],
    'maj7':      [0, 4, 7, 11],
    'min7':      [0, 3, 7, 10],
    'dom7':      [0, 4, 7, 10],
    'sus2':      [0, 2, 7],
    'sus4':      [0, 5, 7],
    'power':     [0, 7],
}


def generate_chord(root_midi, chord_type='major', duration=1.0, sr=44100,
                   tuning=440.0):
    """Generate a chord as a mixed audio signal.

    Parameters
    ----------
    root_midi : int  -- MIDI note of the root
    chord_type : str  -- chord name (see _CHORD_INTERVALS)
    duration : float
    sr : int
    tuning : float

    Returns
    -------
    np.ndarray  -- audio signal
    """
    intervals = _CHORD_INTERVALS.get(chord_type, _CHORD_INTERVALS['major'])
    notes = [root_midi + iv for iv in intervals]
    freqs = midi_to_freq(np.array(notes), tuning)
    out = np.zeros(int(duration * sr))
    for f in freqs:
        out += osc_sine(f, duration, sr)
    out /= len(freqs)
    return out


# ---------------------------------------------------------------------------
# Ring modulation
# ---------------------------------------------------------------------------

def ring_modulation(signal, mod_freq, sr=44100):
    """Apply ring modulation (multiply signal by a carrier sine).

    Parameters
    ----------
    signal : array_like
    mod_freq : float  -- modulator frequency in Hz
    sr : int
    """
    signal = _ensure_1d(signal)
    t = np.arange(len(signal)) / sr
    carrier = np.sin(2.0 * np.pi * mod_freq * t)
    return signal * carrier


# ---------------------------------------------------------------------------
# Sample-and-hold
# ---------------------------------------------------------------------------

def sample_and_hold(signal, hold_samples=100):
    """Apply sample-and-hold effect.

    Parameters
    ----------
    signal : array_like
    hold_samples : int  -- number of samples to hold each value
    """
    signal = _ensure_1d(signal)
    n = len(signal)
    out = np.zeros(n)
    held = signal[0]
    for i in range(n):
        if i % hold_samples == 0:
            held = signal[i]
        out[i] = held
    return out


# ---------------------------------------------------------------------------
# Mixer
# ---------------------------------------------------------------------------

def mixer(signals, gains=None):
    """Mix multiple signals together.

    Parameters
    ----------
    signals : list of array_like  -- signals to mix
    gains : list of float or None  -- per-signal gain (linear); default 1.0 each

    Returns
    -------
    np.ndarray  -- mixed signal (length = max input length)
    """
    if gains is None:
        gains = [1.0] * len(signals)
    max_len = max(len(np.asarray(s)) for s in signals)
    out = np.zeros(max_len)
    for sig, g in zip(signals, gains):
        s = _ensure_1d(sig)
        out[:len(s)] += g * s
    return out


# ---------------------------------------------------------------------------
# Stereo panning
# ---------------------------------------------------------------------------

def pan_stereo(signal, pan=0.0):
    """Apply constant-power stereo panning.

    Parameters
    ----------
    signal : array_like  -- mono input
    pan : float  -- -1.0 (full left) to +1.0 (full right); 0.0 = center

    Returns
    -------
    np.ndarray of shape (2, N)  -- row 0 = left, row 1 = right
    """
    signal = _ensure_1d(signal)
    pan = np.clip(pan, -1.0, 1.0)
    angle = (pan + 1.0) * np.pi / 4.0
    left = np.cos(angle) * signal
    right = np.sin(angle) * signal
    return np.stack([left, right])


# ---------------------------------------------------------------------------
# __all__
# ---------------------------------------------------------------------------

__all__ = [
    # Oscillators
    "osc_sine", "osc_square", "osc_sawtooth", "osc_triangle", "osc_pulse",
    # Wavetable
    "wavetable_osc",
    # FM synthesis
    "fm_synth_2op", "fm_synth_4op",
    # Additive / subtractive
    "additive_synth", "subtractive_synth",
    # Karplus-Strong
    "karplus_strong",
    # Envelope & LFO
    "adsr_envelope", "lfo", "vibrato", "tremolo",
    # Noise
    "noise_white", "noise_pink", "noise_brown",
    # Drums
    "drum_kick", "drum_snare", "drum_hihat",
    # MIDI
    "midi_to_freq", "freq_to_midi",
    # Chord & scale
    "generate_chord", "generate_scale",
    # Modulation & effects
    "ring_modulation", "sample_and_hold",
    # Mixing
    "mixer", "pan_stereo",
]
